/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Application/EntityMirrorBridge.h>
#include <BackendAPI/IEngineBackend.h>
#include <BackendAPI/IEntityMirror.h>
#include <Framework/EngineNodeComponent.h>

#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzCore/Component/Entity.h>
#include <AzCore/Component/TransformBus.h>
#include <AzCore/IO/Path/Path.h>
#include <AzCore/Interface/Interface.h>
#include <AzCore/Math/Transform.h>

#include <AzToolsFramework/Entity/EditorEntityContextBus.h>
#include <AzToolsFramework/Entity/EditorEntitySortComponent.h>
#include <AzToolsFramework/Entity/PrefabEditorEntityOwnershipInterface.h>
#include <AzToolsFramework/Prefab/Instance/InstanceUpdateExecutorInterface.h>
#include <AzToolsFramework/ToolsComponents/TransformComponent.h>
#include <QElapsedTimer>

namespace CrossEngineEditor
{
    namespace
    {
        void ReleaseMirrorIds(const AZStd::unordered_map<AZ::u64, AZ::EntityId>& nodes)
        {
            for (const auto& [key, id] : nodes)
            {
                AzToolsFramework::ToolsApplicationRequestBus::Broadcast(
                    &AzToolsFramework::ToolsApplicationRequests::RemoveIgnoredEntity, id);
            }
        }
    }

    EntityMirrorBridge::EntityMirrorBridge()
    {
        AZ::EntitySystemBus::Handler::BusConnect();
        AzToolsFramework::EditorTransformChangeNotificationBus::Handler::BusConnect();
        AzToolsFramework::EditorEntityInfoNotificationBus::Handler::BusConnect();
        AzToolsFramework::ToolsApplicationNotificationBus::Handler::BusConnect();
    }

    EntityMirrorBridge::~EntityMirrorBridge()
    {
        ReleaseMirrorIds(m_entities);
        AzToolsFramework::PropertyEditorEntityChangeNotificationBus::MultiHandler::BusDisconnect();
        AzToolsFramework::ToolsApplicationNotificationBus::Handler::BusDisconnect();
        AzToolsFramework::EditorEntityInfoNotificationBus::Handler::BusDisconnect();
        AzToolsFramework::EditorTransformChangeNotificationBus::Handler::BusDisconnect();
        AZ::EntitySystemBus::Handler::BusDisconnect();
    }

    IEngineBackend* EntityMirrorBridge::GetBackend() const
    {
        return AZ::Interface<IEngineBackend>::Get();
    }

    void EntityMirrorBridge::SyncFromEngine()
    {
        // Engine -> editor (Plan §B4). The backend hands us fully-built mirror
        // entities (each already carrying an EngineNodeComponent and, for a real backend,
        // its parent EntityId on the TransformComponent so the Outliner tree forms). Here we
        // run the standard editor-entity intake so the Outliner / Inspector pick them up.
        auto* backend = GetBackend();
        if (!backend)
        {
            return;
        }

        // Guard the whole sync: intake + FinishSync fire the property bus per entity, and
        // echoing those writes back to the engine is pure feedback (plus SetDirty pollution).
        m_syncing = true;
        QElapsedTimer intake;
        intake.start();
        ReleaseMirrorIds(m_entities);
        m_entities.clear();
        AZStd::vector<AZ::Entity*> mirrored;
        backend->GetEntityMirror().SyncToEditor(mirrored);

        using AzToolsFramework::EditorEntityContextRequestBus;
        AzToolsFramework::EntityList entities;
        entities.reserve(mirrored.size());
        m_entities.reserve(mirrored.size());
        auto* ownership = AZ::Interface<AzToolsFramework::PrefabEditorEntityOwnershipInterface>::Get();
        auto root = ownership ? ownership->GetRootPrefabInstance() : AzToolsFramework::Prefab::InstanceOptionalReference{};
        const bool overlay = root && !backend->GetEntityMirror().UsesEditorPrefab();
        for (AZ::Entity* entity : mirrored)
        {
            if (!entity)
            {
                continue;
            }

            // SetupEditorEntities initializes after the context has taken
            // ownership. Early Init would send EntityRegistered before
            // EditorEntityModel can recognize this as an editor entity.
            EditorEntityContextRequestBus::Broadcast(
                &EditorEntityContextRequestBus::Events::AddRequiredComponents, *entity);
            if (overlay)
            {
                // Native mirrors belong to the editor context, but are not a
                // modification to the prefab template. Set the final parent
                // before activation instead of creating one enormous sibling
                // group and subsequently sorting it on every reparent.
                auto* transform = entity->FindComponent<AzToolsFramework::Components::TransformComponent>();
                if (transform && !transform->GetParentId().IsValid())
                {
                    transform->SetParentRelative(root->get().GetContainerEntityId());
                }
                if (!root->get().AddEntity(*entity))
                {
                    AZ_Error("CrossEngineEditor", false, "Could not register native mirror entity");
                    delete entity;
                    continue;
                }
            }
            entities.push_back(entity);
        }
        const auto prepare = intake.elapsed();
        if (!entities.empty())
        {
            // Use the same initialization/activation callback as
            // PrefabEditorEntityOwnershipService::AddEntities. Only real
            // prefab edits need its before/after DOM and undo batch.
            EditorEntityContextRequestBus::Broadcast(
                overlay ? &EditorEntityContextRequestBus::Events::HandleEntitiesAdded :
                    &EditorEntityContextRequestBus::Events::AddEditorEntities, entities);
        }
        const auto activate = intake.elapsed();
        if (overlay)
        {
            // EditorEntitySortComponent only listens to this global bus for
            // OnEntityStreamLoadSuccess (legacy editor stream deserialization).
            // A native overlay never loads an editor stream. Leave its per-ID
            // sort requests and prefab propagation handlers connected. Without
            // this step each created/deleted event walks every other mirror.
            using ContextHandler = AzToolsFramework::EditorEntityContextNotificationBus::Handler;
            for (auto* entity : entities)
            {
                if (auto* sort = entity->FindComponent<AzToolsFramework::Components::EditorEntitySortComponent>())
                {
                    static_cast<ContextHandler&>(*sort).BusDisconnect();
                }
            }
        }
        for (auto* entity : entities)
        {
            EditorEntityContextRequestBus::Broadcast(
                &EditorEntityContextRequestBus::Events::FinalizeEditorEntity, entity);
            if (const auto* component = entity->FindComponent<EngineNodeComponent>())
            {
                m_entities.emplace(component->GetNodeHandle(), entity->GetId());
                // BaseManipulator and the property editor add dirty AZ entities
                // inside the same root batch that drives native scene history.
                // A mirror is recreated on replay and must not own an AZ snapshot.
                if (!backend->GetEntityMirror().UsesEditorPrefab())
                {
                    AzToolsFramework::ToolsApplicationRequestBus::Broadcast(
                        &AzToolsFramework::ToolsApplicationRequests::AddIgnoredEntity, entity->GetId());
                }
            }
        }

        // All mirror entities are now added and activated; let the backend wire the
        // parent-child links (TransformBus::SetParent) so the Outliner tree forms.
        backend->GetEntityMirror().FinishSync();

        // A queued root propagation from level creation would replace the overlay.
        if (overlay && !entities.empty())
        {
            if (auto* updates = AZ::Interface<AzToolsFramework::Prefab::InstanceUpdateExecutorInterface>::Get())
            {
                updates->RemoveTemplateInstanceFromQueue(&root->get());
            }
        }
        if (entities.size() >= 1000)
        {
            qInfo("Mirror intake %zu nodes: prepare %lld ms, activate %lld ms, finish %lld ms",
                entities.size(), prepare, activate - prepare, intake.elapsed() - activate);
        }
        m_syncing = false;
    }

    void EntityMirrorBridge::RefreshFromEngine()
    {
        // Remove only the root-instance overlay, preserving other editor entities.
        m_syncing = true;
        using AzToolsFramework::EditorEntityContextRequestBus;
        AzToolsFramework::EntityList loose;
        EditorEntityContextRequestBus::Broadcast(
            &EditorEntityContextRequestBus::Events::GetLooseEditorEntities, loose);
        for (const AZ::Entity* entity : loose)
        {
            if (entity && entity->FindComponent<EngineNodeComponent>())
            {
                EditorEntityContextRequestBus::Broadcast(
                    &EditorEntityContextRequestBus::Events::DestroyEditorEntity, entity->GetId());
            }
        }

        m_syncing = false;
        SyncFromEngine();
    }

    AZ::EntityId EntityMirrorBridge::FirstSelectedMirrorId() const
    {
        AzToolsFramework::EntityIdList selection;
        AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
            selection, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
        for (const AZ::EntityId entityId : selection)
        {
            AZ::Entity* entity = nullptr;
            AZ::ComponentApplicationBus::BroadcastResult(
                entity, &AZ::ComponentApplicationBus::Events::FindEntity, entityId);
            if (entity && entity->FindComponent<EngineNodeComponent>())
            {
                return entityId;
            }
        }
        return AZ::EntityId();
    }

    bool EntityMirrorBridge::AssignAssetToSelection(const AZStd::string& assetPath)
    {
        // Extension -> assignment action (migration L1, §B9): the rbfx editor's
        // drop-onto-selection flow for materials and animations. Spawnable scene assets
        // (.mdl/.xml) need a world position, so the callers place those themselves.
        const AZStd::string extension = AZ::IO::PathView(assetPath).Extension().Native();

        auto* backend = GetBackend();
        const AZ::EntityId target = FirstSelectedMirrorId();
        if (!backend || m_pending || !target.IsValid())
        {
            return false;
        }

        // Engine-extension assignment commands go through the backend's InvokeCustom escape
        // hatch (E2 slimming); backends without the capability report "unsupported".
        AZStd::vector<AZStd::string> args;
        args.reserve(3);
        args.push_back(target.ToString());
        args.push_back(assetPath);
        AZStd::vector<AZ::u8> payload;
        bool assigned = false;
        if (azstricmp(extension.c_str(), ".mat") == 0
            || azstricmp(extension.c_str(), ".material") == 0)
        {
            args.push_back("0");
            assigned = backend->InvokeCustom("AssignMaterial", args, payload);
        }
        if (azstricmp(extension.c_str(), ".ani") == 0)
        {
            assigned = backend->InvokeCustom("AssignAnimation", args, payload);
        }
        if (assigned && m_dirtyCallback)
        {
            m_dirtyCallback();
        }
        return assigned;
    }

    AZ::EntityId EntityMirrorBridge::Resolve(AZ::u64 key) const
    {
        const auto it = m_entities.find(key);
        return it != m_entities.end() && Key(it->second) == key ? it->second : AZ::EntityId{};
    }

    AZStd::optional<AZ::u64> EntityMirrorBridge::Key(AZ::EntityId entity) const
    {
        AZ::Entity* current = nullptr;
        AZ::ComponentApplicationBus::BroadcastResult(current, &AZ::ComponentApplicationBus::Events::FindEntity, entity);
        if (const auto* node = current ? current->FindComponent<EngineNodeComponent>() : nullptr)
        {
            const auto it = m_entities.find(node->GetNodeHandle());
            if (it != m_entities.end() && it->second == entity)
            {
                return it->first;
            }
        }
        return {};
    }

    CreateResult EntityMirrorBridge::Create(ObjectSpec spec, AZ::EntityId parent)
    {
        if (m_syncing || m_pending || !GetBackend())
        {
            return CreateResult::Reject("Wait for the pending scene refresh.");
        }
        spec.m_parent.reset();
        if (parent.IsValid())
        {
            spec.m_parent = Key(parent);
            if (!spec.m_parent)
            {
                return CreateResult::Reject("The requested parent is not in the current scene.");
            }
        }
        BeforeEdit("Create");
        auto result = GetBackend()->GetEntityMirror().CreateObject(spec);
        if (result.m_status == CreateStatus::Rejected)
        {
            CommitEdit(false);
            return result;
        }
        m_pending = result.m_key;
        m_pendingParent = spec.m_parent;
        if (!RetryPendingCreate())
        {
            CommitEdit(true);
            result.m_entity = AZ::EntityId{};
            result.m_status = CreateStatus::CreatedPendingMirror;
            result.m_error = "Native object created. Retry scene synchronization before editing.";
            return result;
        }
        CommitEdit(true);
        result.m_entity = Resolve(result.m_key);
        result.m_status = CreateStatus::Created;
        return result;
    }

    bool EntityMirrorBridge::RetryPendingCreate()
    {
        if (!m_pending || m_syncing)
        {
            return false;
        }
        if (m_refresh)
        {
            m_refresh();
        }
        else
        {
            RefreshFromEngine();
        }
        const auto id = Resolve(*m_pending);
        if (!id.IsValid())
        {
            return false;
        }
        if (m_pendingParent)
        {
            AZ::EntityId parent;
            AZ::TransformBus::EventResult(parent, id, &AZ::TransformBus::Events::GetParentId);
            if (!parent.IsValid() || Key(parent) != m_pendingParent)
            {
                return false;
            }
        }
        m_pending.reset();
        AzToolsFramework::ToolsApplicationRequestBus::Broadcast(
            &AzToolsFramework::ToolsApplicationRequests::SetSelectedEntities, AzToolsFramework::EntityIdList{ id });
        return true;
    }

    bool EntityMirrorBridge::PasteNodes(AZ::EntityId parent, AZStd::vector<AZ::u8>& bytes, const char* label)
    {
        if (!GetBackend() || m_syncing || m_pending || bytes.empty() || (parent.IsValid() && !Key(parent)))
        {
            return false;
        }
        BeforeEdit(label);
        const bool pasted = GetBackend()->InvokeCustom("PasteNodes",
            AZStd::vector<AZStd::string>{ parent.IsValid() ? parent.ToString() : AZStd::string() }, bytes);
        if (pasted)
        {
            const auto previous = m_entities;
            if (m_refresh)
            {
                m_refresh();
            }
            else
            {
                RefreshFromEngine();
            }
            AzToolsFramework::EntityIdList roots;
            for (const auto& [key, id] : m_entities)
            {
                if (!previous.contains(key))
                {
                    AZ::EntityId owner;
                    AZ::TransformBus::EventResult(owner, id, &AZ::TransformBus::Events::GetParentId);
                    const auto ownerKey = Key(owner);
                    if (!ownerKey || previous.contains(*ownerKey))
                    {
                        roots.push_back(id);
                    }
                }
            }
            AzToolsFramework::ToolsApplicationRequestBus::Broadcast(
                &AzToolsFramework::ToolsApplicationRequests::SetSelectedEntities, roots);
        }
        CommitEdit(pasted);
        return pasted;
    }

    void EntityMirrorBridge::SpawnAssetAtOrigin(const AZStd::string& assetPath)
    {
        ObjectSpec spec;
        spec.m_assetPath = assetPath;
        const auto result = Create(AZStd::move(spec));
        AZ_Warning("CrossEngineEditor", result.m_status == CreateStatus::Created, "%s", result.m_error.c_str());
    }

    void EntityMirrorBridge::EntityParentChanged(AZ::EntityId id, AZ::EntityId parent, AZ::EntityId)
    {
        // Outliner drags do not select the dragged rows until after SetParent.
        // The inspector property bus only observes the previous selection.
        if (m_syncing || m_replaying || m_pending || !Key(id))
        {
            return;
        }
        if (m_batch && Key(parent))
        {
            m_reorderedParents.insert(parent);
        }
        if (!AzToolsFramework::PropertyEditorEntityChangeNotificationBus::MultiHandler::BusIsConnectedId(id))
        {
            OnEntityTransformChanged({ id });
        }
    }

    void EntityMirrorBridge::OnEntityInfoUpdatedOrderEnd(AZ::EntityId parent, AZ::EntityId, AZ::u64)
    {
        if (m_batch && !m_syncing && !m_replaying && !m_pending && Key(parent))
        {
            // A same-parent drop can reorder siblings without any transform event.
            BeforeEdit("Reorder");
            m_reorderedParents.insert(parent);
        }
    }

    void EntityMirrorBridge::OnEntityTransformChanged(const AzToolsFramework::EntityIdList& entityIds)
    {
        auto* backend = GetBackend();
        if (!backend)
        {
            return;
        }

        if (m_syncing || m_pending)
        {
            return;
        }
        IEntityMirror& mirror = backend->GetEntityMirror();
        BeforeEdit("Transform");
        bool editedMirror = false;
        for (const AZ::EntityId entityId : entityIds)
        {
            AZ::Entity* entity = nullptr;
            AZ::ComponentApplicationBus::BroadcastResult(entity, &AZ::ComponentApplicationBus::Events::FindEntity, entityId);
            if (!entity || !entity->FindComponent<EngineNodeComponent>())
            {
                continue;
            }
            m_syncing = true;
            AZ::Transform worldTm = AZ::Transform::CreateIdentity();
            AZ::TransformBus::EventResult(worldTm, entityId, &AZ::TransformBus::Events::GetWorldTM);
            const auto result = mirror.OnEditorTransformChanged(entityId, worldTm);
            m_syncing = false;
            AZ_Warning("CrossEngineEditor", result != EditResult::Rejected, "Native transform rejected.");
            editedMirror |= result == EditResult::Changed;
        }

        CommitEdit(editedMirror);
    }

    void EntityMirrorBridge::OnEntityComponentPropertyChanged(AZ::ComponentId componentId)
    {
        if (m_syncing || m_pending)
        {
            return;
        }

        auto* backend = GetBackend();
        if (!backend)
        {
            return;
        }

        const AZ::EntityId entityId = *AzToolsFramework::PropertyEditorEntityChangeNotificationBus::GetCurrentBusId();

        // TransformComponent fires this bus once per gizmo-drag frame (OnTransformChanged
        // broadcasts without delta filtering). Re-pushing the whole PropertyBag per frame is
        // wasted echo - route transform changes through the transform-only path instead.
        AZ::Entity* entity = nullptr;
        AZ::ComponentApplicationBus::BroadcastResult(entity, &AZ::ComponentApplicationBus::Events::FindEntity, entityId);
        const AZ::Component* component = entity ? entity->FindComponent(componentId) : nullptr;
        if (component
            && component->RTTI_GetType() == azrtti_typeid<AzToolsFramework::Components::TransformComponent>())
        {
            OnEntityTransformChanged({ entityId });
            return;
        }

        if (!component || component->RTTI_GetType() != azrtti_typeid<EngineNodeComponent>())
        {
            return;
        }
        BeforeEdit("Property");
        m_syncing = true;
        const auto result = backend->GetEntityMirror().OnEditorPropertyChanged(entityId);
        m_syncing = false;
        AZ_Warning("CrossEngineEditor", result != EditResult::Rejected, "Native property edit rejected.");
        CommitEdit(result == EditResult::Changed);
    }

    void EntityMirrorBridge::AfterEntitySelectionChanged(
        const AzToolsFramework::EntityIdList& newlySelectedEntities,
        const AzToolsFramework::EntityIdList& newlyDeselectedEntities)
    {
        // Only listen for property changes on the current selection: the property editor
        // fires this bus addressed by entity id, so we mirror connect/disconnect to it.
        for (const AZ::EntityId entityId : newlyDeselectedEntities)
        {
            AzToolsFramework::PropertyEditorEntityChangeNotificationBus::MultiHandler::BusDisconnect(entityId);
        }
        for (const AZ::EntityId entityId : newlySelectedEntities)
        {
            AzToolsFramework::PropertyEditorEntityChangeNotificationBus::MultiHandler::BusConnect(entityId);
        }
    }
} // namespace CrossEngineEditor
