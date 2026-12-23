/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#pragma once

#include <cstdint>
#include <span>

namespace CrossEngineEditor
{
    class ISceneRenderer;

    // Private same-build DLL boundary. No EnTT, Diligent or owning containers cross it.
    // Nodes are returned parent first. All borrowed data expires on the next mutation.
    struct LubanPose
    {
        float m_position[3]{};
        float m_rotation[4]{ 0, 0, 0, 1 };
        float m_scale = 1;
    };

    struct LubanNode
    {
        uint64_t m_id;
        uint64_t m_parent;
        const char* m_name;
        bool m_disabled;
        LubanPose m_local;
    };

    class LubanRuntime
    {
    public:
        virtual ~LubanRuntime() = default;
        virtual ISceneRenderer& Renderer() = 0;
        virtual void Tick(float dt) = 0;
        virtual void Reset(uint64_t guid) = 0;
        virtual bool Load(std::span<const char> product) = 0;
        // Validate an existing save destination without replacing the live scene.
        virtual bool CanLoad(std::span<const char> product) = 0;
        virtual std::span<const char> Bake() = 0;
        virtual std::span<const LubanNode> Nodes() = 0;
        virtual uint64_t Create(uint64_t parent, const LubanPose& pose) = 0;
        virtual void Destroy(uint64_t id) = 0;
        virtual void SetPose(uint64_t id, uint64_t parent, const LubanPose& local) = 0;
        virtual void SetProperties(uint64_t id, const char* name, bool disabled) = 0;
        virtual bool SetChildOrder(uint64_t parent, std::span<const uint64_t> children) = 0;
    };
    using CreateLubanRuntime = LubanRuntime* (*)(const wchar_t* project, uint64_t guid);
    inline constexpr char LubanRuntimeEntry[] = "CreateCeeLubanV5";
}
