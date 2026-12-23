/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Backends/LubanRuntime.h>
#include <luban/Version.h>
#include <luban/asset/AssetManager.h>
#include <luban/asset/Storage.h>
#include <luban/scene/Bake.h>
#include <luban/scene/ComponentTraits.h>
#include <luban/scene/Scene.h>
#include <luban/scene/SceneData.h>
#include <Viewport/DiligentSceneRenderer.h>

#include <Graphics/GraphicsEngineD3D12/interface/EngineFactoryD3D12.h>
#include <Windows.h>
#include <cmath>
#include <cstdio>
#include <exception>
#include <memory>
#include <vector>
#include <atomic>
#include <random>
#include <string_view>
#include <utility>
#include <unordered_map>
#include <unordered_set>

namespace luban::scene
{
    // EnTT handles can be renumbered on Instantiate. Persist the editor key with its entity.
    struct EditorNodeId { uint64_t value = 0; };

    template<> struct ComponentTraits<EditorNodeId>
    {
        static constexpr asset::TypeId Id = asset::Fnv1a64("cee.scene.node_id");
        static constexpr std::uint32_t Version = 1;
        static constexpr std::uint32_t Size = 8;
        static void Write(const EditorNodeId& key, WriteContext& out) { out.U64(key.value); }
        static void Read(EditorNodeId& key, ReadContext& in) { key.value = in.U64(); }
    };
}

namespace CrossEngineEditor
{
    namespace
    {
        using namespace luban;
        using Entity = scene::Entity;

        std::atomic_bool s_inUse{};
        struct RuntimeLease
        {
            ~RuntimeLease() { s_inUse.store(false); }
        };

        scene::Transform Transform(const LubanPose& pose)
        {
            const auto& p = pose.m_position;
            const auto& q = pose.m_rotation;
            return { math::Vector3(p[0], p[1], p[2]), math::Quaternion(q[0], q[1], q[2], q[3]),
                math::Vector3(pose.m_scale) };
        }

        class Runtime final : public LubanRuntime
        {
        public:
            Runtime(std::unique_ptr<RuntimeLease> lease, const wchar_t* project, uint64_t guid)
                : m_lease(std::move(lease))
                , m_storage(project)
                , m_assets(m_storage, { .io_threads = 1, .parse_threads = 1 })
                , m_id{ guid, 0 }
            {
                Assign(*m_scene, m_root, m_lookup);
            }

            ISceneRenderer& Renderer() override { return m_renderer; }
            void Tick(float dt) override { m_scene->Tick(dt); }

            void Reset(uint64_t guid) override
            {
                m_scene = std::make_unique<scene::Scene>();
                m_root = m_scene->Create("Scene");
                m_lookup.clear();
                Assign(*m_scene, m_root, m_lookup);
                m_id = { guid, 0 };
            }

            bool Load(std::span<const char> product) override { return ReadProduct(product, true); }
            bool CanLoad(std::span<const char> product) override { return ReadProduct(product, false); }

            bool ReadProduct(std::span<const char> product, bool publish)
            {
                const auto bytes = std::as_bytes(product);
                const auto meta = asset::ParseMeta(bytes);
                if (!meta || !meta->deps.empty() || !meta->bulks.empty())
                {
                    return false;
                }
                using Traits = asset::AssetTraits<scene::SceneData>;
                const auto& header = meta->header;
                if (!header.id.Valid() || header.type_id != Traits::Id || header.type_version != Traits::Version ||
                    header.body_offset > bytes.size() || header.body_size != bytes.size() - header.body_offset)
                {
                    return false;
                }
                const auto body = bytes.subspan(header.body_offset);
                if (!asset::VerifyBodyHash(header, body))
                {
                    return false;
                }

                // The engine tolerates unknown component types. An editor must never
                // silently strip them on a subsequent Bake.
                asset::ParseContext context{ .deps = {}, .assets = m_assets };
                auto data = scene::SceneLoader::Parse(body, context);
                if (!data || data->Types().empty() || data->Types().size() > 2)
                {
                    return false;
                }
                bool transforms = false;
                bool keys = false;
                for (const auto& type : data->Types())
                {
                    if (type.record_count != data->Entities().size())
                    {
                        return false;
                    }
                    transforms |= type.type_id == scene::ComponentTraits<scene::Transform>::Id;
                    keys |= type.type_id == scene::ComponentTraits<scene::EditorNodeId>::Id;
                }
                if (!transforms || (data->Types().size() == 2 && !keys))
                {
                    return false;
                }
                // The mirror exposes null-terminated UTF-8. Reject names that
                // would be truncated or converted to replacement characters.
                for (const auto& entity : data->Entities())
                {
                    if (entity.name != scene::NoString)
                    {
                        const auto name = data->StringAt(entity.name);
                        if (!std::in_range<int>(name.size()) || name.find('\0') != std::string_view::npos || (!name.empty() &&
                            !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name.data(), static_cast<int>(name.size()), nullptr, 0)))
                        {
                            return false;
                        }
                    }
                }
                auto next = std::make_unique<scene::Scene>();
                const Entity root = scene::Instantiate(*next, *data, m_assets);
                if (root == scene::NullEntity)
                {
                    return false;
                }
                if (!CanRepresent(*next))
                {
                    return false;
                }
                NodeMap lookup;
                for (const Entity e : next->Registry().view<scene::Transform>())
                {
                    if (!keys)
                    {
                        // Legacy products gain persistent keys on their next successful save.
                        if (publish)
                        {
                            Assign(*next, e, lookup);
                        }
                        continue;
                    }
                    const auto* key = next->Registry().try_get<scene::EditorNodeId>(e);
                    if (!key || !key->value || !lookup.emplace(key->value, e).second)
                    {
                        return false;
                    }
                }
                if (!publish)
                {
                    return true;
                }
                next->Tick(0);
                m_lookup.swap(lookup);
                m_scene = std::move(next);
                m_root = root;
                m_id = header.id;
                return true;
            }

            std::span<const char> Bake() override
            {
                if (!CanRepresent(*m_scene))
                {
                    return {};
                }
                auto bytes = scene::Bake(*m_scene, m_root, m_id);
                if (!bytes)
                {
                    return {};
                }
                m_product = std::move(*bytes);
                return { reinterpret_cast<const char*>(m_product.data()), m_product.size() };
            }

            std::span<const LubanNode> Nodes() override
            {
                m_nodes.clear();
                std::vector<Entity> order{ m_root };
                const auto& registry = m_scene->Registry();
                for (size_t i = 0; i < order.size(); ++i)
                {
                    const Entity e = order[i];
                    const auto* name = registry.try_get<scene::Name>(e);
                    const auto& tm = registry.get<scene::Transform>(e);
                    const auto& p = tm.position;
                    const auto& q = tm.rotation;
                    m_nodes.push_back({ Handle(e), Handle(m_scene->Parent(e)), name ? name->value.c_str() : "",
                        registry.all_of<scene::Disabled>(e),
                        { { p.GetX(), p.GetY(), p.GetZ() }, { q.GetX(), q.GetY(), q.GetZ(), q.GetW() }, tm.scale.GetX() } });
                    for (Entity child : m_scene->Children(e))
                    {
                        order.push_back(child);
                    }
                }
                return m_nodes;
            }

            uint64_t Create(uint64_t parent, const LubanPose& pose) override
            {
                const Entity p = parent ? Resolve(parent) : m_root;
                if (!m_scene->Alive(p))
                {
                    return 0;
                }
                const Entity e = m_scene->Create("Node", p);
                if (e == scene::NullEntity)
                {
                    return 0; // The SDK enforces hierarchy depth and entity limits.
                }
                m_scene->Registry().get<scene::Transform>(e) = Transform(pose);
                Assign(*m_scene, e, m_lookup);
                return Handle(e);
            }

            void Destroy(uint64_t id) override
            {
                const Entity e = Resolve(id);
                if (e != m_root && m_scene->Alive(e))
                {
                    m_scene->Destroy(e);
                    m_scene->Tick(0); // Flush deferred subtree destruction before the host re-mirrors.
                    std::erase_if(m_lookup, [this](const auto& pair) { return !m_scene->Alive(pair.second); });
                }
            }

            void SetPose(uint64_t id, uint64_t parent, const LubanPose& pose) override
            {
                const Entity e = Resolve(id);
                if (!m_scene->Alive(e))
                {
                    return;
                }
                const Entity p = parent ? Resolve(parent) : m_root;
                if ((e == m_root && parent) || (e != m_root && (!m_scene->Alive(p) || p == e || m_scene->IsAncestorOf(e, p))))
                {
                    return;
                }
                if (e != m_root && m_scene->Parent(e) != p)
                {
                    m_scene->SetParent(e, p);
                    m_scene->Tick(0);
                    if (m_scene->Parent(e) != p)
                    {
                        return;
                    }
                }
                m_scene->Registry().get<scene::Transform>(e) = Transform(pose);
            }

            bool SetChildOrder(uint64_t parent, std::span<const uint64_t> children) override
            {
                const Entity p = Resolve(parent);
                if (!m_scene->Alive(p))
                {
                    return false;
                }
                std::unordered_set<uint64_t> remaining;
                for (Entity child : m_scene->Children(p))
                {
                    remaining.insert(Handle(child));
                }
                if (remaining.size() != children.size())
                {
                    return false;
                }
                for (uint64_t key : children)
                {
                    if (!remaining.erase(key))
                    {
                        return false;
                    }
                }
                // SetParent(child, currentParent) is a no-op. Detach and append
                // in the same flush after validating the entire permutation.
                for (uint64_t key : children)
                {
                    const Entity child = Resolve(key);
                    m_scene->SetParent(child, scene::NullEntity);
                    m_scene->SetParent(child, p);
                }
                m_scene->Tick(0);
                size_t i = 0;
                for (Entity child : m_scene->Children(p))
                {
                    if (i >= children.size() || Handle(child) != children[i++])
                    {
                        return false;
                    }
                }
                return i == children.size();
            }

            void SetProperties(uint64_t id, const char* name, bool disabled) override
            {
                const Entity e = Resolve(id);
                if (!m_scene->Alive(e))
                {
                    return;
                }
                auto& registry = m_scene->Registry();
                if (*name || registry.all_of<scene::Name>(e))
                {
                    registry.get_or_emplace<scene::Name>(e).value = name;
                }
                if (disabled)
                {
                    registry.get_or_emplace<scene::Disabled>(e);
                }
                else
                {
                    registry.remove<scene::Disabled>(e);
                }
            }

        private:
            using NodeMap = std::unordered_map<uint64_t, Entity>;

            static void Assign(scene::Scene& target, Entity e, NodeMap& lookup)
            {
                static thread_local std::mt19937_64 generator{ std::random_device{}() };
                uint64_t id;
                do
                {
                    id = generator();
                } while (!id || !lookup.emplace(id, e).second);
                target.Registry().emplace<scene::EditorNodeId>(e, scene::EditorNodeId{ id });
            }

            uint64_t Handle(Entity e) const
            {
                return e == scene::NullEntity ? 0 : m_scene->Registry().get<scene::EditorNodeId>(e).value;
            }

            Entity Resolve(uint64_t id) const
            {
                const auto it = m_lookup.find(id);
                return it == m_lookup.end() ? scene::NullEntity : it->second;
            }

            static bool CanRepresent(scene::Scene& scene)
            {
                // The stock AZ transform editor represents positive uniform scale.
                for (auto [entity, tm] : scene.Registry().view<scene::Transform>().each())
                {
                    if (!tm.position.IsFinite() || !tm.rotation.IsFinite() || std::abs(tm.rotation.GetLengthSq() - 1.0f) > 0.0001f ||
                        !tm.scale.IsFinite() || tm.scale.GetX() <= 0 || tm.scale.GetX() != tm.scale.GetY() ||
                        tm.scale.GetY() != tm.scale.GetZ())
                    {
                        return false;
                    }
                }
                return true;
            }

            std::unique_ptr<RuntimeLease> m_lease; // released last, after renderer and worker teardown
            NodeMap m_lookup;
            asset::LooseStorage m_storage;
            asset::AssetManager m_assets;
            asset::AssetId m_id;
            std::unique_ptr<scene::Scene> m_scene = std::make_unique<scene::Scene>();
            Entity m_root = m_scene->Create("Scene");
            std::vector<LubanNode> m_nodes;
            asset::Bytes m_product;
            DiligentSceneRenderer m_renderer;
        };
    }

    extern "C" __declspec(dllexport) LubanRuntime* CreateCeeLubanV4(const wchar_t* project, uint64_t guid)
    {
        // Fail before publishing an apparently usable backend with a blank viewport.
        auto* factory = Diligent::GetEngineFactoryD3D12();
        if (!factory || factory->GetAPIInfo().APIVersion != DILIGENT_API_VERSION)
        {
            std::fprintf(stderr, "Luban Diligent SDK mismatch (headers %d, runtime %d). Check CEE_LUBAN_DILIGENT_ROOT.\n",
                DILIGENT_API_VERSION, factory ? factory->GetAPIInfo().APIVersion : 0);
            return nullptr;
        }
        try
        {
            if (s_inUse.exchange(true))
            {
                return nullptr;
            }
            auto lease = std::make_unique<RuntimeLease>();
            const auto version = luban::Version();
            std::fprintf(stderr, "CEE Luban SDK %.*s, Diligent API %d.\n",
                static_cast<int>(version.size()), version.data(), DILIGENT_API_VERSION);
            scene::RegisterComponent<scene::EditorNodeId>();
            return new Runtime(std::move(lease), project, guid);
        }
        catch (const std::exception& error)
        {
            std::fprintf(stderr, "Cannot create Luban runtime: %s\n", error.what());
            return nullptr;
        }
    }
}
