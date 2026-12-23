/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#pragma once

//! (Plan §B4): forwards editor-side edits to the engine backend's
//! IEntityMirror, and pulls the engine's objects into the editor entity context.
//!
//! The editor's canonical object model is AZ::Entity + reflection, so all edits are
//! observed on the standard AzToolsFramework buses (transform + property changes) and
//! written back through IEntityMirror. This keeps the shell engine-agnostic: it never
//! talks to a concrete engine, only to the mirror contract.

#include <AzCore/Component/EntityId.h>
#include <AzCore/std/functional.h>
#include <Framework/EngineProperty.h>

#include <BackendAPI/IEntityMirror.h>
#include <AzCore/Component/EntityBus.h>
#include <AzToolsFramework/Undo/UndoSystem.h>
#include <AzCore/std/containers/unordered_map.h>
#include <AzToolsFramework/API/ToolsApplicationAPI.h>
#include <AzToolsFramework/Entity/EditorEntityTransformBus.h>
#include <AzToolsFramework/Entity/EditorEntityInfoBus.h>
#include <AzToolsFramework/UI/PropertyEditor/PropertyEditorAPI.h>

namespace CrossEngineEditor
{
    class IEngineBackend;

    class EntityMirrorBridge final
        : private AZ::EntitySystemBus::Handler
        , private AzToolsFramework::EditorTransformChangeNotificationBus::Handler
        , private AzToolsFramework::EditorEntityInfoNotificationBus::Handler
        , private AzToolsFramework::PropertyEditorEntityChangeNotificationBus::MultiHandler
        , private AzToolsFramework::ToolsApplicationNotificationBus::Handler
    {
    public:
        EntityMirrorBridge();
        ~EntityMirrorBridge();

        //! Engine -> editor: ask the backend for its objects (currently a no-op for
        //! NullBackend; real backends populate the editor entity context).
        void SyncFromEngine();

        //! Full engine -> editor re-sync: destroys every mirror entity currently in the
        //! editor context (loose entities carrying an EngineNodeComponent), then calls
        //! SyncFromEngine again. Used after engine-side create/delete/paste, because the
        //! sync path always creates fresh mirror entities instead of reusing existing ones.
        void RefreshFromEngine();

        //! Route an asset to the first selected mirror entity by extension (rbfx_migration.md
        //! §3.4): .mat -> AssignMaterial(slot 0), .ani -> AssignAnimation. Spawnable scene
        //! assets (.mdl/.xml) are NOT handled here - the caller places those itself (drop =
        //! raycast hit point, AssetBrowser double-click = origin). Returns false when the
        //! extension is not assignable or no mirror entity is selected.
        bool AssignAssetToSelection(const AZStd::string& assetPath);

        //! Spawn a scene asset (.mdl/.xml) at the origin through the backend, then re-sync
        //! (rbfx_migration.md §3.4: AssetBrowser double-click). Mirrors the viewport drop path
        //! minus the raycast placement.
        // Creation is synchronous when the native key resolves after a single refresh.
        CreateResult Create(ObjectSpec spec, AZ::EntityId parent = AZ::EntityId{});
        AZ::EntityId Resolve(AZ::u64 key) const;
        AZStd::optional<AZ::u64> Key(AZ::EntityId entity) const;
        bool HasPendingCreate() const { return m_pending.has_value(); }
        bool RetryPendingCreate();
        void ResetDocument(bool unsaved = false);
        void MarkSaved();
        bool CanReplay(bool redo) const;
        const char* ReplayName(bool redo) const { return redo ? m_history.GetRedoName() : m_history.GetUndoName(); }
        bool Replay(bool redo);
        void BeforeEdit(const char* label);
        void CommitEdit(bool changed);
        void RestoreDragSnapshot();
        bool PasteNodes(AZ::EntityId parent, AZStd::vector<AZ::u8>& bytes, const char* label);
        void SetHistoryCallback(AZStd::function<void(bool)> callback) { m_historyCallback = AZStd::move(callback); }
        void SetRefreshCallback(AZStd::function<void()> callback) { m_refresh = AZStd::move(callback); }
        void SpawnAssetAtOrigin(const AZStd::string& assetPath);

        //! First selected entity carrying an EngineNodeComponent (the assign / paste-parent
        //! target), or invalid when the selection has none.
        AZ::EntityId FirstSelectedMirrorId() const;

        //! Scene-dirty notification (editor_polish.md P2): invoked for every editor->engine
        //! write that is NOT part of a sync (property edit, gizmo transform drag). The main
        //! window uses it to drive the title-bar dirty marker and the close/autosave flows.
        void SetDirtyCallback(AZStd::function<void()> callback)
        {
            m_dirtyCallback = AZStd::move(callback);
        }

    private:
        struct State
        {
            IEntityMirror::Snapshot m_scene;
            AZStd::vector<AZ::u64> m_selection;
        };
        class SceneCommand;
        State Capture() const;
        bool Restore(const State& target);
        void OnBeginUndo(const char* label) override;
        void OnEndUndo(const char*, bool) override;
        void OnEntityNameChanged(const AZ::EntityId& id, const AZStd::string& value) override;
        void FinishEdit();
        AzToolsFramework::UndoSystem::UndoStack m_history{ nullptr };
        AZStd::function<void(bool)> m_historyCallback;
        AZStd::optional<State> m_before;
        AZStd::string m_label;
        bool m_batch = false;
        bool m_changed = false;
        bool m_unsaved = false;
        bool m_replaying = false;
        enum class ReplayResult { Failed, RolledBack, Applied };
        ReplayResult m_replayResult = ReplayResult::Failed;
        AZ::u64 m_generation = 0;

        // EditorTransformChangeNotificationBus::Handler...
        void OnEntityTransformChanged(const AzToolsFramework::EntityIdList& entityIds) override;
        void EntityParentChanged(AZ::EntityId id, AZ::EntityId parent, AZ::EntityId oldParent) override;
        void OnEntityInfoUpdatedOrderEnd(AZ::EntityId parent, AZ::EntityId child, AZ::u64 index) override;
        AzToolsFramework::EntityIdSet m_reorderedParents;

        // PropertyEditorEntityChangeNotificationBus::MultiHandler...
        //! Transform-component events (one per gizmo-drag frame) are routed to the transform-only
        //! push; everything else re-pushes the whole PropertyBag. Suppressed while syncing.
        void OnEntityComponentPropertyChanged(AZ::ComponentId componentId) override;

        // ToolsApplicationNotificationBus::Handler...
        void AfterEntitySelectionChanged(
            const AzToolsFramework::EntityIdList& newlySelectedEntities,
            const AzToolsFramework::EntityIdList& newlyDeselectedEntities) override;

        //! The registered backend's mirror, or nullptr when no backend is active.
        IEngineBackend* GetBackend() const;

        //! True while SyncFromEngine runs: sync writes (SetParent etc.) must not echo back
        //! to the engine through the property bus.
        bool m_syncing = false;
        AZStd::unordered_map<AZ::u64, AZ::EntityId> m_entities;
        AZStd::optional<AZ::u64> m_pending;
        AZStd::optional<AZ::u64> m_pendingParent;
        AZStd::function<void()> m_refresh;

        //! Scene-dirty callback (see SetDirtyCallback); empty until the main window installs it.
        AZStd::function<void()> m_dirtyCallback;
    };
} // namespace CrossEngineEditor
