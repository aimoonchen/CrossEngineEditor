/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <BackendAPI/EngineSession.h>
#include <Backends/LubanBackend.h>
#include <Backends/LubanRuntime.h>
#include <Framework/EngineNodeComponent.h>
#include <Framework/EngineTransformConverter.h>
#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzCore/Component/Entity.h>
#include <AzCore/Component/TransformBus.h>
#include <AzCore/std/containers/unordered_map.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QLibrary>
#include <QRandomGenerator>
#include <QSaveFile>

namespace CrossEngineEditor
{
    namespace
    {
        constexpr EngineSpace Space = EngineSpace::Luban;

        uint64_t NewGuid()
        {
            // Reserve the high nibble for Luban's in-memory asset namespace.
            return (QRandomGenerator::system()->generate64() & 0x0FFF'FFFF'FFFF'FFFFull) | 1;
        }

        LubanPose ToPose(const AZ::Transform& tm)
        {
            AZ::Vector3 p;
            AZ::Quaternion q;
            EngineTransformConverter::TransformToEngine(Space, tm, p, q);
            return { { p.GetX(), p.GetY(), p.GetZ() }, { q.GetX(), q.GetY(), q.GetZ(), q.GetW() }, tm.GetUniformScale() };
        }

        AZ::Transform FromPose(const LubanPose& pose)
        {
            const auto& p = pose.m_position;
            const auto& q = pose.m_rotation;
            auto tm = EngineTransformConverter::TransformFromEngine(
                Space, AZ::Vector3(p[0], p[1], p[2]), AZ::Quaternion(q[0], q[1], q[2], q[3]));
            tm.SetUniformScale(pose.m_scale);
            return tm;
        }

        void EnumerateFolder(const QDir& dir, AZStd::vector<AssetEntryInfo>& out)
        {
            const auto entries = dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
            for (const auto& entry : entries)
            {
                out.push_back({ entry.absoluteFilePath().toUtf8().constData(), entry.fileName().toUtf8().constData(), entry.isDir() });
            }
        }
    }

    struct LubanBackend::State
    {
        QLibrary m_library;
        AZStd::unique_ptr<LubanRuntime> m_runtime; // destroyed before QLibrary
        QDir m_project;
        bool m_browseProject = false;
        QString m_scene;
        AZStd::unordered_map<AZ::EntityId, uint64_t> m_handles;
        AZStd::unordered_map<uint64_t, AZ::EntityId> m_entities;

        uint64_t Handle(AZ::EntityId id) const
        {
            const auto it = m_handles.find(id);
            return it != m_handles.end() ? it->second : 0;
        }
    };

    LubanBackend::LubanBackend() = default;
    LubanBackend::~LubanBackend() = default;

    std::expected<void, BackendError> LubanBackend::Initialize(const BackendInitParams& params)
    {
        m_state = AZStd::make_unique<State>();
        auto& state = *m_state;
        state.m_browseProject = !params.m_projectPath.empty();
        state.m_project = QDir(QString::fromUtf8(params.m_projectPath.c_str()));
        if (!state.m_project.exists())
        {
            return std::unexpected(BackendError::InvalidProject);
        }
        state.m_library.setFileName(QCoreApplication::applicationDirPath() + QStringLiteral("/CeeLubanRuntime.dll"));
        auto create = reinterpret_cast<CreateLubanRuntime>(state.m_library.resolve("CreateCeeLubanV2"));
        if (!create)
        {
            qCritical("Luban runtime unavailable: %s", qPrintable(state.m_library.errorString()));
            return std::unexpected(BackendError::NotInitialized);
        }
        if (!EngineSession::Start("luban"))
        {
            return std::unexpected(BackendError::NotInitialized);
        }
        state.m_runtime.reset(create(state.m_project.absolutePath().toStdWString().c_str(), NewGuid()));
        if (!state.m_runtime)
        {
            EngineSession::Stop("luban");
            return std::unexpected(BackendError::NotInitialized);
        }
        if (!params.m_scenePath.empty() && !OpenScene(params.m_scenePath))
        {
            return std::unexpected(BackendError::InvalidProject);
        }
        return {};
    }

    void LubanBackend::Shutdown()
    {
        if (m_state && m_state->m_runtime)
        {
            m_state->m_runtime.reset();
            EngineSession::Stop("luban");
        }
        m_state.reset();
    }

    void LubanBackend::Tick(float dt)
    {
        if (EngineSession::NativeFrame("luban"))
        {
            m_state->m_runtime->Tick(dt);
        }
    }
    ISceneRenderer& LubanBackend::GetSceneRenderer() { return m_state->m_runtime->Renderer(); }

    bool LubanBackend::OpenScene(const AZStd::string& path)
    {
        if (path.empty())
        {
            m_state->m_runtime->Reset(NewGuid());
            m_state->m_scene.clear();
            return true;
        }
        const QString target = m_state->m_project.absoluteFilePath(QString::fromUtf8(path.c_str()));
        QFile file(target);
        if (!file.open(QIODevice::ReadOnly))
        {
            qCritical("Cannot open Luban scene %s", qPrintable(target));
            return false;
        }
        const QByteArray bytes = file.readAll();
        if (file.error() != QFileDevice::NoError ||
            !m_state->m_runtime->Load({ bytes.constData(), static_cast<size_t>(bytes.size()) }))
        {
            qCritical("Invalid or unsupported Luban scene %s. Expected a transform-only scene product with uniform scale.", qPrintable(target));
            return false;
        }
        m_state->m_scene = target;
        return true;
    }

    IEntityMirror::Snapshot LubanBackend::CaptureScene()
    {
        const auto bytes = m_state->m_runtime->Bake();
        return { bytes.begin(), bytes.end() };
    }

    bool LubanBackend::RestoreScene(const Snapshot& snapshot)
    {
        return m_state->m_runtime->Load({ snapshot.data(), snapshot.size() });
    }

    bool LubanBackend::SaveScene(const AZStd::string& path)
    {
        // A non-empty path may be an autosave. It must not retarget a manual save.
        const QString target = path.empty() ? m_state->m_scene : QString::fromUtf8(path.c_str());
        if (target.isEmpty())
        {
            return false;
        }
        const auto bytes = m_state->m_runtime->Bake();
        QSaveFile output(target);
        const auto size = static_cast<qint64>(bytes.size());
        return size > 0 && output.open(QIODevice::WriteOnly) &&
            output.write(bytes.data(), size) == size && output.commit();
    }

    void LubanBackend::SyncToEditor(AZStd::vector<AZ::Entity*>& out)
    {
        auto& state = *m_state;
        state.m_handles.clear();
        state.m_entities.clear();
        for (const auto& node : state.m_runtime->Nodes())
        {
            auto* entity = aznew AZ::Entity(*node.m_name ? node.m_name : "Node");
            auto* component = entity->CreateComponent<EngineNodeComponent>();
            PropertyBag bag;
            auto* name = aznew EnginePropertyString;
            name->m_name = "Name";
            name->m_value = node.m_name;
            bag.m_items.push_back(name);
            auto* disabled = aznew EnginePropertyBool;
            disabled->m_name = "Disabled";
            disabled->m_value = node.m_disabled;
            bag.m_items.push_back(disabled);
            component->SetMirrorData("Node", AZStd::move(bag));
            component->SetNodeHandle(node.m_id);
            state.m_handles.emplace(entity->GetId(), node.m_id);
            state.m_entities.emplace(node.m_id, entity->GetId());
            out.push_back(entity);
        }
    }

    void LubanBackend::FinishSync()
    {
        for (const auto& node : m_state->m_runtime->Nodes())
        {
            const auto id = m_state->m_entities.at(node.m_id);
            if (node.m_parent)
            {
                AZ::TransformBus::Event(id, &AZ::TransformBus::Events::SetParent, m_state->m_entities.at(node.m_parent));
            }
            AZ::TransformBus::Event(id, &AZ::TransformBus::Events::SetLocalTM, FromPose(node.m_local));
        }
        qInfo("Luban mirrored %zu nodes.", m_state->m_handles.size());
    }

    EditResult LubanBackend::OnEditorTransformChanged(AZ::EntityId id, const AZ::Transform& world)
    {
        const auto handle = m_state->Handle(id);
        AZ::EntityId parent;
        AZ::TransformBus::EventResult(parent, id, &AZ::TransformBus::Events::GetParentId);
        const auto parentKey = m_state->Handle(parent);
        AZ::Transform local = world;
        AZ::TransformBus::EventResult(local, id, &AZ::TransformBus::Events::GetLocalTM);
        for (const auto& node : m_state->m_runtime->Nodes())
        {
            if (node.m_id != handle)
            {
                continue;
            }
            const auto previous = FromPose(node.m_local);
            const auto previousParent = node.m_parent;
            const bool same = previous.IsClose(local) && previousParent == parentKey;
            if (same)
            {
                return EditResult::Unchanged;
            }
            if (local.IsFinite() && local.GetUniformScale() > 0 && AZ::IsClose(local.GetRotation().GetLengthSq(), 1.0f, 0.0001f) &&
                ((previousParent && parentKey) || (!previousParent && !parentKey)))
            {
                m_state->m_runtime->SetPose(handle, parentKey, ToPose(local));
                for (const auto& current : m_state->m_runtime->Nodes())
                {
                    if (current.m_id == handle && current.m_parent == parentKey && FromPose(current.m_local).IsClose(local))
                    {
                        return EditResult::Changed;
                    }
                }
                m_state->m_runtime->SetPose(handle, previousParent, ToPose(previous));
            }
            if (previousParent && previousParent != parentKey)
            {
                AZ::TransformBus::Event(id, &AZ::TransformBus::Events::SetParent, m_state->m_entities.at(previousParent));
            }
            AZ::TransformBus::Event(id, &AZ::TransformBus::Events::SetLocalTM, previous);
            return EditResult::Rejected;
        }
        return EditResult::Rejected;
    }

    EditResult LubanBackend::OnEditorPropertyChanged(AZ::EntityId id)
    {
        AZ::Entity* entity = nullptr;
        AZ::ComponentApplicationBus::BroadcastResult(entity, &AZ::ComponentApplicationBus::Events::FindEntity, id);
        auto* component = entity ? entity->FindComponent<EngineNodeComponent>() : nullptr;
        const auto key = m_state->Handle(id);
        if (!component || !key)
        {
            return EditResult::Rejected;
        }
        auto* name = azrtti_cast<EnginePropertyString*>(component->FindProperty("Name"));
        auto* disabled = azrtti_cast<EnginePropertyBool*>(component->FindProperty("Disabled"));
        if (!name || !disabled)
        {
            return EditResult::Rejected;
        }
        for (const auto& node : m_state->m_runtime->Nodes())
        {
            if (node.m_id != key)
            {
                continue;
            }
            const AZStd::string oldName(node.m_name);
            const bool oldDisabled = node.m_disabled;
            if (oldName == name->m_value && oldDisabled == disabled->m_value)
            {
                return EditResult::Unchanged;
            }
            m_state->m_runtime->SetProperties(key, name->m_value.c_str(), disabled->m_value);
            for (const auto& after : m_state->m_runtime->Nodes())
            {
                if (after.m_id == key && after.m_name == name->m_value && after.m_disabled == disabled->m_value)
                {
                    entity->SetName(name->m_value);
                    return EditResult::Changed;
                }
            }
            m_state->m_runtime->SetProperties(key, oldName.c_str(), oldDisabled);
            name->m_value = oldName;
            disabled->m_value = oldDisabled;
            return EditResult::Rejected;
        }
        return EditResult::Rejected;
    }

    void LubanBackend::EnumerateObjectTypes(AZStd::vector<ObjectTypeInfo>& out)
    {
        out.push_back({ "Luban", "Node", "Node" });
    }

    CreateResult LubanBackend::CreateObject(const ObjectSpec& spec)
    {
        if (!spec.m_assetPath.empty() || (!spec.m_typeId.empty() && spec.m_typeId != "Node") ||
            (spec.m_parent && !*spec.m_parent) || !spec.m_transform.IsFinite() || spec.m_transform.GetUniformScale() <= 0)
        {
            return CreateResult::Reject("Luban requires a transform node with positive uniform scale.");
        }
        const auto key = m_state->m_runtime->Create(spec.m_parent.value_or(0), ToPose(spec.m_transform));
        if (!key)
        {
            return CreateResult::Reject("Luban could not resolve the requested parent.");
        }
        for (const auto& node : m_state->m_runtime->Nodes())
        {
            if (node.m_id == key && (!spec.m_parent || node.m_parent == *spec.m_parent))
            {
                return CreateResult::Pending(key);
            }
        }
        // The runtime allocated a key. Never report an unchanged scene or retry creation.
        return { CreateStatus::CreatedPendingMirror, key, AZ::EntityId{}, "Luban did not confirm the created hierarchy." };
    }

    EditResult LubanBackend::DestroyObject(AZ::EntityId id)
    {
        const auto key = m_state->Handle(id);
        if (!key)
        {
            return EditResult::Rejected;
        }
        const auto nodes = m_state->m_runtime->Nodes();
        for (const auto& node : nodes)
        {
            if (node.m_id == key && node.m_parent)
            {
                m_state->m_runtime->Destroy(key);
                for (const auto& remaining : m_state->m_runtime->Nodes())
                {
                    if (remaining.m_id == key)
                    {
                        return EditResult::Rejected;
                    }
                }
                return EditResult::Changed;
            }
        }
        return EditResult::Rejected;
    }

    void LubanBackend::EnumerateRoot(AZStd::vector<AssetEntryInfo>& out)
    {
        // A bare --engine=luban must not recursively index the caller's working tree.
        if (m_state->m_browseProject)
        {
            EnumerateFolder(m_state->m_project, out);
        }
    }

    void LubanBackend::EnumerateChildren(const AssetEntryInfo& parent, AZStd::vector<AssetEntryInfo>& out)
    {
        if (parent.m_isFolder)
        {
            EnumerateFolder(QDir(QString::fromUtf8(parent.m_path.c_str())), out);
        }
    }
}
