/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <BackendAPI/BackendFactory.h>
#include <BackendAPI/EngineSession.h>
#include <Backends/LubanBackend.h>
#include <Backends/LubanRuntime.h>
#include <Framework/EngineNodeComponent.h>
#include <Framework/EngineTransformConverter.h>
#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzCore/Component/Entity.h>
#include <AzCore/Component/TransformBus.h>
#include <AzCore/std/containers/unordered_map.h>
#include <AzToolsFramework/ToolsComponents/TransformComponent.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibrary>
#include <QRandomGenerator>
#include <QSaveFile>
#ifdef CEE_ENABLE_DOCUMENT_TESTS
#include "../../Tests/LubanFaults.h"
#endif

namespace CrossEngineEditor
{
    AZStd::unique_ptr<IEngineBackend> CreateLubanBackend()
    {
        return AZStd::make_unique<LubanBackend>();
    }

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
        QLibrary m_engine;
        QLibrary m_library;
        AZStd::unique_ptr<LubanRuntime> m_runtime; // destroyed before QLibrary
        QDir m_project;
        bool m_browseProject = false;
        QString m_scene;
        AZStd::unordered_map<AZ::EntityId, uint64_t> m_handles;
        AZStd::unordered_map<uint64_t, AZ::EntityId> m_entities;
        AZStd::vector<uint64_t> m_order;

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
        const QDir bin(QCoreApplication::applicationDirPath());
        state.m_engine.setFileName(bin.filePath(QStringLiteral("Luban.dll")));
        if (!state.m_engine.load())
        {
            qCritical("Luban runtime unavailable: %s", qPrintable(state.m_engine.errorString()));
            return std::unexpected(BackendError::NotInitialized);
        }
        state.m_library.setFileName(bin.filePath(QStringLiteral("CeeLubanRuntime.dll")));
        auto create = reinterpret_cast<CreateLubanRuntime>(state.m_library.resolve(LubanRuntimeEntry));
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
            qCritical("Invalid or unsupported Luban scene %s. Expected a transform-only product with positive uniform scale and UTF-8 names.", qPrintable(target));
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
#ifdef CEE_ENABLE_DOCUMENT_TESTS
        if (LubanFaults::rejectRestoreOnCall && --LubanFaults::rejectRestoreOnCall == 0)
        {
            return false;
        }
#endif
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
        // .lbp is shared by every Luban asset type. Save As, recovery and
        // files replaced externally must have the same protection as Open.
        QFile existing(target);
        if (existing.exists())
        {
            if (!existing.open(QIODevice::ReadOnly))
            {
                return false;
            }
            const auto product = existing.readAll();
            if (existing.error() != QFileDevice::NoError ||
                !m_state->m_runtime->CanLoad({ product.constData(), static_cast<size_t>(product.size()) }))
            {
                qWarning("Refusing to overwrite invalid or unsupported Luban product %s", qPrintable(target));
                return false;
            }
            existing.close();
        }
        const auto bytes = m_state->m_runtime->Bake();
        QSaveFile output(target);
        const auto size = static_cast<qint64>(bytes.size());
        if (size <= 0 || !output.open(QIODevice::WriteOnly))
        {
            return false;
        }
        auto requested = size;
#ifdef CEE_ENABLE_DOCUMENT_TESTS
        const auto fault = LubanFaults::nextSave;
        LubanFaults::nextSave = LubanFaults::Save::Normal;
        if (fault == LubanFaults::Save::ShortWrite)
        {
            requested /= 2; // Simulate a volume accepting only a prefix of the product.
        }
#endif
        if (output.write(bytes.data(), requested) != size || !output.flush())
        {
            return false;
        }
#ifdef CEE_ENABLE_DOCUMENT_TESTS
        if (fault == LubanFaults::Save::InterruptCommit)
        {
            output.cancelWriting();
        }
#endif
        return output.commit();
    }

    void LubanBackend::SyncToEditor(AZStd::vector<AZ::Entity*>& out)
    {
        auto& state = *m_state;
        state.m_handles.clear();
        state.m_entities.clear();
        state.m_order.clear();
        const auto nodes = state.m_runtime->Nodes();
        state.m_order.reserve(nodes.size());
        state.m_handles.reserve(nodes.size());
        state.m_entities.reserve(nodes.size());
        out.reserve(nodes.size());
        for (const auto& node : nodes)
        {
            auto* entity = aznew AZ::Entity(*node.m_name ? node.m_name : "Node");
            // LubanRuntime::Nodes enumerates parents before their children.
            if (node.m_parent)
            {
                entity->CreateComponent<AzToolsFramework::Components::TransformComponent>()->SetParentRelative(
                    state.m_entities.at(node.m_parent));
            }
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
            state.m_order.push_back(node.m_id);
            out.push_back(entity);
        }
    }

    void LubanBackend::FinishSync()
    {
        for (const auto& node : m_state->m_runtime->Nodes())
        {
            const auto id = m_state->m_entities.at(node.m_id);
            AZ::TransformBus::Event(id, &AZ::TransformBus::Events::SetLocalTM, FromPose(node.m_local));
        }
        qInfo("Luban mirrored %zu nodes.", m_state->m_handles.size());
    }

    bool LubanBackend::TryRefreshTransforms()
    {
        const auto nodes = m_state->m_runtime->Nodes();
        if (nodes.size() != m_state->m_order.size())
        {
            return false;
        }
        auto* application = AZ::Interface<AZ::ComponentApplicationRequests>::Get();
        if (!application)
        {
            return false;
        }
        // Validate the entire overlay before writing to it. A reparent,
        // reordered sibling, rename, or edited property needs a full refresh.
        AZStd::vector<AZStd::pair<AZ::EntityId, AZ::Transform>> changes;
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const auto& node = nodes[i];
            if (m_state->m_order[i] != node.m_id)
            {
                return false;
            }
            const auto id = m_state->m_entities.at(node.m_id);
            auto* entity = application->FindEntity(id);
            auto* transform = entity ? entity->GetTransform() : nullptr;
            auto* component = entity ? entity->FindComponent<EngineNodeComponent>() : nullptr;
            if (!transform || !component || component->GetNodeHandle() != node.m_id ||
                m_state->Handle(transform->GetParentId()) != node.m_parent ||
                entity->GetName() != (*node.m_name ? node.m_name : "Node"))
            {
                return false;
            }
            auto* name = azrtti_cast<EnginePropertyString*>(component->FindProperty("Name"));
            auto* disabled = azrtti_cast<EnginePropertyBool*>(component->FindProperty("Disabled"));
            if (!name || name->m_value != node.m_name || !disabled || disabled->m_value != node.m_disabled)
            {
                return false;
            }
            const auto local = FromPose(node.m_local);
            if (transform->GetLocalTM() != local)
            {
                changes.emplace_back(id, local);
            }
        }
        for (const auto& [id, local] : changes)
        {
            AZ::TransformBus::Event(id, &AZ::TransformBus::Events::SetLocalTM, local);
            AZ::Transform observed = AZ::Transform::CreateIdentity();
            AZ::TransformBus::EventResult(observed, id, &AZ::TransformBus::Events::GetLocalTM);
            if (!observed.IsClose(local))
            {
                return false;
            }
        }
        return true;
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

    EditResult LubanBackend::OnEditorChildOrderChanged(AZ::EntityId parent, const AZStd::vector<AZ::EntityId>& children)
    {
        const auto key = m_state->Handle(parent);
        if (!key)
        {
            return EditResult::Rejected;
        }
        AZStd::vector<uint64_t> current;
        for (const auto& node : m_state->m_runtime->Nodes())
        {
            if (node.m_parent == key)
            {
                current.push_back(node.m_id);
            }
        }
        AZStd::vector<uint64_t> requested;
        for (const auto id : children)
        {
            requested.push_back(m_state->Handle(id));
        }
        if (current == requested)
        {
            return EditResult::Unchanged;
        }
        if (!m_state->m_runtime->SetChildOrder(key, { requested.data(), requested.size() }))
        {
            return EditResult::Rejected;
        }
        // The cached intake order can no longer validate transform-only replay.
        m_state->m_order.clear();
        qInfo("Luban child order parent=%llu count=%zu", key, requested.size());
        return EditResult::Changed;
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

    bool LubanBackend::InvokeCustom(const AZStd::string& command, const AZStd::vector<AZStd::string>& args,
        AZStd::vector<AZ::u8>& payload)
    {
        if (args.size() != 1 || (command != "SerializeNodes" && command != "PasteNodes"))
        {
            return false;
        }
        uint64_t target = 0;
        if (!args.front().empty())
        {
            for (const auto& [id, key] : m_state->m_handles)
            {
                if (id.ToString() == args.front())
                {
                    target = key;
                    break;
                }
            }
            if (!target)
            {
                return false;
            }
        }

        // This runtime accepts transform-only products. Do not copy the source
        // EditorNodeIds. Local parent indices keep identical siblings distinct.
        auto& runtime = *m_state->m_runtime;
        if (command == "SerializeNodes")
        {
            QJsonArray rows;
            AZStd::unordered_map<uint64_t, int> indices;
            for (const auto& node : runtime.Nodes())
            {
                const auto parent = indices.find(node.m_parent);
                if (node.m_id != target && parent == indices.end())
                {
                    continue;
                }
                int index = node.m_id == target ? -1 : parent->second;
                indices.emplace(node.m_id, static_cast<int>(rows.size()));
                const auto& p = node.m_local.m_position;
                const auto& r = node.m_local.m_rotation;
                rows.append(QJsonArray{ index, QString::fromUtf8(node.m_name), node.m_disabled,
                    p[0], p[1], p[2], r[0], r[1], r[2], r[3], node.m_local.m_scale });
            }
            if (rows.isEmpty())
            {
                return false;
            }
            const auto bytes = QJsonDocument(QJsonObject{ { "LubanSubtreeV1", rows } }).toJson(QJsonDocument::Compact);
            payload.assign(bytes.cbegin(), bytes.cend());
            return true;
        }

        const auto bytes = QByteArray::fromRawData(reinterpret_cast<const char*>(payload.data()), payload.size());
        const auto rows = QJsonDocument::fromJson(bytes).object().value("LubanSubtreeV1").toArray();
        if (rows.isEmpty())
        {
            return false;
        }
        struct Entry
        {
            int m_parent;
            QByteArray m_name;
            bool m_disabled;
            LubanPose m_pose;
            uint64_t m_key{};
        };
        AZStd::vector<Entry> entries;
        for (auto value : rows)
        {
            const auto row = value.toArray();
            const int parent = row.at(0).toInt(-2);
            if (row.size() != 11 || !row.at(1).isString() || !row.at(2).isBool() ||
                (entries.empty() ? parent != -1 : parent < 0 || parent >= static_cast<int>(entries.size())))
            {
                return false;
            }
            Entry entry{ parent, row.at(1).toString().toUtf8(), row.at(2).toBool(), {} };
            if (entry.m_name.contains('\0'))
            {
                return false;
            }
            auto read = [&](int i) { return static_cast<float>(row.at(i).toDouble(qQNaN())); };
            entry.m_pose = { { read(3), read(4), read(5) }, { read(6), read(7), read(8), read(9) }, read(10) };
            const AZ::Quaternion rotation(read(6), read(7), read(8), read(9));
            if (!AZ::Vector3(read(3), read(4), read(5)).IsFinite() ||
                !AZ::IsClose(rotation.GetLengthSq(), 1.0f, 0.0001f) || !qIsFinite(read(10)) || read(10) <= 0)
            {
                return false;
            }
            entries.push_back(AZStd::move(entry));
        }

        // Validate the whole clipboard first. The previously serialized source is
        // independent of any objects allocated in this scene.
        for (auto& entry : entries)
        {
            entry.m_key = runtime.Create(entry.m_parent < 0 ? target : entries[entry.m_parent].m_key, entry.m_pose);
            if (!entry.m_key)
            {
                if (entries.front().m_key)
                {
                    runtime.Destroy(entries.front().m_key);
                }
                return false;
            }
            runtime.SetProperties(entry.m_key, entry.m_name.constData(), entry.m_disabled);
        }
        return true;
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
