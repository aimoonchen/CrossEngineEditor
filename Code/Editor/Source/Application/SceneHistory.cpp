// SPDX-License-Identifier: Apache-2.0 OR MIT
#include <Application/EntityMirrorBridge.h>
#include <BackendAPI/IEngineBackend.h>
#include <Framework/EngineNodeComponent.h>
#include <AzToolsFramework/Entity/EditorEntityHelpers.h>
#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzCore/Component/Entity.h>
#include <AzCore/Debug/Trace.h>
#include <AzCore/std/smart_ptr/make_shared.h>
#include <QDebug>

namespace CrossEngineEditor
{
    // Native products include the complete hierarchy, persistent keys, local
    // transforms and property values. Never replay an editor entity snapshot.
    class EntityMirrorBridge::SceneCommand final : public AzToolsFramework::UndoSystem::URSequencePoint
    {
    public:
        AZ_CLASS_ALLOCATOR(SceneCommand, AZ::SystemAllocator);

        SceneCommand(EntityMirrorBridge& bridge, State before, State after)
            : URSequencePoint(bridge.m_label)
            , m_bridge(bridge)
            , m_generation(bridge.m_generation)
            , m_after(AZStd::make_shared<State>(AZStd::move(after)))
        {
            // The private native stack only posts SceneCommand. GetTop is the
            // cursor, even on a new branch. Selection may change between edits.
            const auto* previous = static_cast<const SceneCommand*>(bridge.m_history.GetTop());
            if (previous && previous->m_generation == m_generation &&
                previous->m_after->m_selection == before.m_selection && previous->m_after->m_scene == before.m_scene)
            {
                m_before = previous->m_after;
            }
            else
            {
                m_before = AZStd::make_shared<State>(AZStd::move(before));
            }
        }

        bool Changed() const override { return m_before->m_scene != m_after->m_scene; }
        void Undo() override { Apply(*m_after, *m_before); }
        void Redo() override { Apply(*m_before, *m_after); }

    private:
        void Apply(const State& expected, const State& target)
        {
            if (m_generation != m_bridge.m_generation)
            {
                return;
            }
            const auto current = m_bridge.Capture();
            if (current.m_scene != expected.m_scene)
            {
                return;
            }
            if (m_bridge.Restore(target))
            {
                m_bridge.m_replayResult = ReplayResult::Applied;
            }
            else if (m_bridge.Restore(current))
            {
                // Selection can change without a new history entry.
                m_bridge.m_replayResult = ReplayResult::RolledBack;
            }
            else
            {
                AZ_Warning("CrossEngineEditor", false, "Native undo rollback failed. Inspect the scene before saving.");
            }
        }

        EntityMirrorBridge& m_bridge;
        AZ::u64 m_generation;
        AZStd::shared_ptr<const State> m_before;
        AZStd::shared_ptr<const State> m_after;
    };

    static AZStd::vector<AZ::u64> SelectedKeys(const EntityMirrorBridge& bridge)
    {
        AzToolsFramework::EntityIdList selected;
        AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
            selected, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
        AZStd::vector<AZ::u64> keys;
        for (auto id : selected)
        {
            if (auto key = bridge.Key(id))
            {
                keys.push_back(*key);
            }
        }
        return keys;
    }

    EntityMirrorBridge::State EntityMirrorBridge::Capture() const
    {
        State state;
        state.m_scene = GetBackend()->GetEntityMirror().CaptureScene();
        if (!state.m_scene.empty())
        {
            state.m_selection = SelectedKeys(*this);
        }
        return state;
    }

    bool EntityMirrorBridge::Restore(const State& target)
    {
        auto& mirror = GetBackend()->GetEntityMirror();
        if (!mirror.RestoreScene(target.m_scene) || mirror.CaptureScene() != target.m_scene)
        {
            return false;
        }
        m_syncing = true;
        const bool refreshed = mirror.TryRefreshTransforms();
        m_syncing = false;
        if (!refreshed)
        {
            RefreshFromEngine();
        }
        AzToolsFramework::EntityIdList selection;
        for (auto key : target.m_selection)
        {
            auto id = Resolve(key);
            if (!id.IsValid())
            {
                return false;
            }
            selection.push_back(id);
        }
        AzToolsFramework::ToolsApplicationRequestBus::Broadcast(
            &AzToolsFramework::ToolsApplicationRequests::SetSelectedEntities, selection);
        return true;
    }

    void EntityMirrorBridge::ResetDocument(bool unsaved)
    {
        ++m_generation;
        m_pending.reset();
        m_reorderedParents.clear();
        m_history.Reset();
        m_before.reset();
        m_changed = false;
        m_unsaved = unsaved;
        if (m_historyCallback)
        {
            m_historyCallback(unsaved);
        }
    }

    void EntityMirrorBridge::MarkSaved()
    {
        m_history.SetClean();
        m_unsaved = false;
    }

    bool EntityMirrorBridge::CanReplay(bool redo) const
    {
        return !m_syncing && !m_pending && !m_batch && !m_replaying && GetBackend() &&
            (redo ? m_history.CanRedo() : m_history.CanUndo());
    }

    bool EntityMirrorBridge::Replay(bool redo)
    {
        if (!CanReplay(redo))
        {
            return false;
        }
        const auto keys = SelectedKeys(*this);
        const bool wasDirty = m_unsaved || !m_history.IsClean();
        m_replaying = true;
        m_replayResult = ReplayResult::Failed;
        redo ? m_history.Redo() : m_history.Undo();
        m_replaying = false;
        // UndoStack moves its cursor even if the void callback failed. Only
        // invalidate after returning from it, when the command is no longer live.
        if (m_replayResult != ReplayResult::Applied)
        {
            // A verified rollback has already rebuilt and reselected the
            // mirrors. Refreshing again would destroy that selection.
            const bool rolledBack = m_replayResult == ReplayResult::RolledBack;
            if (!rolledBack)
            {
                RefreshFromEngine();
                AzToolsFramework::EntityIdList selected;
                for (auto key : keys)
                {
                    if (const auto id = Resolve(key); id.IsValid())
                    {
                        selected.push_back(id);
                    }
                }
                AzToolsFramework::ToolsApplicationRequestBus::Broadcast(
                    &AzToolsFramework::ToolsApplicationRequests::SetSelectedEntities, selected);
            }
            ResetDocument(!rolledBack || wasDirty);
            return false;
        }
        if (m_historyCallback)
        {
            m_historyCallback(m_unsaved || !m_history.IsClean());
        }
        return true;
    }

    void EntityMirrorBridge::OnBeginUndo(const char* label)
    {
        if (!m_syncing && !m_replaying && !m_batch)
        {
            m_batch = true;
            m_label = label ? label : "Edit";
        }
    }

    void EntityMirrorBridge::OnEndUndo(const char*, bool)
    {
        if (!m_syncing && !m_replaying && m_batch)
        {
            // SetParent appends in some engines. The Outliner sets the final
            // insertion point later in this batch, before posting the command.
            for (auto parent : m_reorderedParents)
            {
                if (GetBackend() && Key(parent))
                {
                    BeforeEdit("Reorder");
                    auto& mirror = GetBackend()->GetEntityMirror();
                    const auto result = mirror.OnEditorChildOrderChanged(parent, AzToolsFramework::GetEntityChildOrder(parent));
                    AZ_Warning("CrossEngineEditor", result != EditResult::Rejected, "Native child order rejected.");
                    m_changed |= result == EditResult::Changed;
                }
            }
            m_reorderedParents.clear();
            m_batch = false;
            FinishEdit();
        }
    }

    void EntityMirrorBridge::BeforeEdit(const char* label)
    {
        if (!m_before && !m_replaying && !m_syncing)
        {
            if (!m_batch)
            {
                m_label = label;
            }
            m_before = Capture();
        }
    }

    void EntityMirrorBridge::RestoreDragSnapshot()
    {
        if (!m_batch || m_replaying || m_syncing || !m_changed || !m_before || m_before->m_scene.empty() || !GetBackend())
        {
            return;
        }
        // Returning the gizmo to its start can round a native transform during
        // the editor-space conversion. Keep the exact saved representation.
        // The live manipulator still owns the mirror IDs until mouse release.
        auto& mirror = GetBackend()->GetEntityMirror();
        const auto& scene = m_before->m_scene;
        if (mirror.CaptureScene() != scene && (!mirror.RestoreScene(scene) || mirror.CaptureScene() != scene))
        {
            AZ_Warning("CrossEngineEditor", false, "Could not restore the native drag snapshot.");
        }
        // FinishEdit compares the actual result and records any remaining change.
    }

    void EntityMirrorBridge::CommitEdit(bool changed)
    {
        m_changed |= changed;
        if (!m_batch)
        {
            FinishEdit();
        }
    }

    void EntityMirrorBridge::FinishEdit()
    {
        if (!m_changed)
        {
            m_before.reset();
            return;
        }
        m_changed = false;
        auto before = AZStd::move(m_before);
        m_before.reset();
        auto after = Capture();
        if (!m_pending && before && !before->m_scene.empty() && !after.m_scene.empty())
        {
            if (before->m_scene == after.m_scene)
            {
                return;
            }
            m_history.Post(aznew SceneCommand(*this, AZStd::move(*before), AZStd::move(after)));
            qInfo("Scene command [%s] mirrors=%zu dirty=%d", m_label.c_str(), m_entities.size(), m_unsaved || !m_history.IsClean());
        }
        else
        {
            m_history.Reset();
            m_unsaved = true;
        }
        if (m_dirtyCallback)
        {
            m_dirtyCallback();
        }
    }

    void EntityMirrorBridge::OnEntityNameChanged(const AZ::EntityId& id, const AZStd::string& value)
    {
        if (m_syncing || m_replaying || m_pending || !GetBackend() || !GetBackend()->GetEntityMirror().CanRenameObject() || !Key(id))
        {
            return;
        }
        AZ::Entity* entity = nullptr;
        AZ::ComponentApplicationBus::BroadcastResult(entity, &AZ::ComponentApplicationBus::Events::FindEntity, id);
        auto* node = entity ? entity->FindComponent<EngineNodeComponent>() : nullptr;
        auto* name = node ? azrtti_cast<EnginePropertyString*>(node->FindProperty("Name")) : nullptr;
        if (!name || name->m_value == value)
        {
            return;
        }
        BeforeEdit("Rename");
        m_syncing = true;
        name->m_value = value;
        const auto result = GetBackend()->GetEntityMirror().OnEditorPropertyChanged(id);
        m_syncing = false;
        CommitEdit(result == EditResult::Changed);
    }
}
