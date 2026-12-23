/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Backends/LubanRuntime.h>
#include <BackendAPI/ISceneRenderer.h>
#include <luban/Api.h>

#include <atomic>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <new>
#include <vector>

namespace CrossEngineEditor
{
    namespace
    {
        std::atomic_bool s_inUse{};

        bool SupportsEditor(const LubanApi* api)
        {
            constexpr size_t required = offsetof(LubanApi, present) + sizeof(LubanApi::present);
            return api && api->abi_major == 1 && api->struct_size >= required &&
                api->open_editor && api->destroy_scene && api->tick && api->reset &&
                api->read_scene && api->bake && api->nodes && api->insert && api->remove_node &&
                api->set_pose && api->set_properties && api->order_children && api->attach &&
                api->resize && api->detach && api->ready && api->begin_overlay &&
                api->draw && api->depth_test && api->present;
        }

        LubanEditPose ToSdk(const LubanPose& pose)
        {
            const auto& p = pose.m_position;
            const auto& q = pose.m_rotation;
            return { { p[0], p[1], p[2] }, { q[0], q[1], q[2], q[3] }, pose.m_scale };
        }

        class Runtime final : public LubanRuntime, public ISceneRenderer
        {
        public:
            Runtime(const LubanApi& api, LubanScene* scene)
                : m_api(api), m_scene(scene)
            {
            }

            ~Runtime() override
            {
                OnSurfaceAboutToBeDestroyed();
                m_api.destroy_scene(m_scene);
                s_inUse.store(false);
            }

            ISceneRenderer& Renderer() override { return *this; }
            void Tick(float dt) override { m_api.tick(m_scene, dt); }
            void Reset(uint64_t guid) override { m_api.reset(m_scene, guid); }
            bool Load(std::span<const char> bytes) override
            {
                return !bytes.empty() && m_api.read_scene(m_scene, bytes.data(), bytes.size(), 1) != 0;
            }
            bool CanLoad(std::span<const char> bytes) override
            {
                return !bytes.empty() && m_api.read_scene(m_scene, bytes.data(), bytes.size(), 0) != 0;
            }
            std::span<const char> Bake() override
            {
                uint64_t size = 0;
                const char* data = m_api.bake(m_scene, &size);
                return data ? std::span<const char>(data, size) : std::span<const char>{};
            }

            std::span<const LubanNode> Nodes() override
            {
                uint64_t count = 0;
                const LubanEditNode* data = m_api.nodes(m_scene, &count);
                m_nodes.clear();
                if (!data)
                {
                    return {};
                }
                m_nodes.reserve(count);
                for (const auto& node : std::span(data, count))
                {
                    const auto& p = node.pose.position;
                    const auto& q = node.pose.rotation;
                    m_nodes.push_back({ node.id, node.parent, node.name ? node.name : "", node.disabled != 0,
                        { { p[0], p[1], p[2] }, { q[0], q[1], q[2], q[3] }, node.pose.scale } });
                }
                return m_nodes;
            }

            uint64_t Create(uint64_t parent, const LubanPose& pose) override
            {
                const auto value = ToSdk(pose);
                return m_api.insert(m_scene, parent, &value);
            }
            void Destroy(uint64_t id) override { m_api.remove_node(m_scene, id); }
            void SetPose(uint64_t id, uint64_t parent, const LubanPose& pose) override
            {
                const auto value = ToSdk(pose);
                m_api.set_pose(m_scene, id, parent, &value);
            }
            void SetProperties(uint64_t id, const char* name, bool disabled) override
            {
                m_api.set_properties(m_scene, id, name, disabled);
            }
            bool SetChildOrder(uint64_t parent, std::span<const uint64_t> children) override
            {
                return m_api.order_children(m_scene, parent, children.data(), children.size()) != 0;
            }

            void OnSurfaceCreated(void* window, uint32_t width, uint32_t height) override
            {
                OnSurfaceAboutToBeDestroyed();
                m_attached = m_api.attach(m_scene, window, width, height) != 0;
                if (IsSurfaceReady())
                {
                    std::fprintf(stderr, "CEE Luban viewport ready\n");
                }
            }
            void OnSurfaceResized(uint32_t width, uint32_t height) override
            {
                if (m_attached)
                {
                    m_api.resize(m_scene, width, height);
                }
            }
            void OnSurfaceAboutToBeDestroyed() override
            {
                if (m_attached)
                {
                    m_api.detach(m_scene);
                    m_attached = false;
                    m_drawing = false;
                }
            }
            bool IsSurfaceReady() const override { return m_attached && m_api.ready(m_scene) != 0; }
            void BeginOverlayFrame(const AZ::Matrix4x4& worldToView, const AZ::Matrix4x4& viewToClip) override
            {
                m_drawing = IsSurfaceReady();
                if (m_drawing)
                {
                    float view[16], projection[16];
                    worldToView.StoreToRowMajorFloat16(view);
                    viewToClip.StoreToRowMajorFloat16(projection);
                    m_api.begin_overlay(m_scene, view, projection);
                }
            }
            void SubmitLines(AZStd::span<const DebugVertex> vertices) override { Draw(vertices, false); }
            void SubmitTriangles(AZStd::span<const DebugVertex> vertices) override { Draw(vertices, true); }
            void SetDepthTest(bool enabled) override
            {
                if (m_drawing)
                {
                    m_api.depth_test(m_scene, enabled);
                }
            }
            void EndOverlayFrame() override
            {
                if (m_drawing)
                {
                    m_drawing = false;
                    if (m_api.present(m_scene) && !m_presented)
                    {
                        m_presented = true;
                        std::fprintf(stderr, "CEE Luban first present completed.\n");
                    }
                }
            }

        private:
            void Draw(AZStd::span<const DebugVertex> vertices, bool triangles)
            {
                if (!m_drawing || vertices.empty())
                {
                    return;
                }
                m_vertices.clear();
                m_vertices.reserve(vertices.size());
                for (const auto& vertex : vertices)
                {
                    const auto& p = vertex.m_position;
                    const auto& c = vertex.m_color;
                    m_vertices.push_back({ { p.GetX(), p.GetY(), p.GetZ() },
                        { c.GetR(), c.GetG(), c.GetB(), c.GetA() } });
                }
                m_api.draw(m_scene, m_vertices.data(), m_vertices.size(), triangles);
            }

            const LubanApi& m_api;
            LubanScene* m_scene;
            std::vector<LubanNode> m_nodes;
            std::vector<LubanOverlayVertex> m_vertices;
            bool m_attached = false;
            bool m_drawing = false;
            bool m_presented = false;
        };
    }

    extern "C" __declspec(dllexport) LubanRuntime* CreateCeeLubanV5(const wchar_t* project, uint64_t guid)
    {
        const auto* api = LubanGetApi(1);
        if (!project || !SupportsEditor(api))
        {
            std::fprintf(stderr, "Luban SDK lacks the editor scene/viewport ABI v1.\n");
            return nullptr;
        }
        const auto path = std::filesystem::path(project).u8string();
        if (s_inUse.exchange(true))
        {
            return nullptr;
        }
        auto* scene = api->open_editor(reinterpret_cast<const char*>(path.c_str()), guid);
        if (scene)
        {
            if (auto* runtime = new (std::nothrow) Runtime(*api, scene))
            {
                return runtime;
            }
            api->destroy_scene(scene);
        }
        s_inUse.store(false);
        return nullptr;
    }
}
