/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#pragma once

//! Diligent/D3D12 engine backend (Plan §B1).
//!
//! Owns a single Diligent IRenderDevice + immediate IDeviceContext and one ISwapChain bound to
//! the editor viewport's native window surface (HWND on Windows). Each editor frame it clears the
//! back buffer to the Blender-grey viewport color and draws the overlay geometry (gizmos / grid /
//! selection) produced by GenericDebugDisplay through DiligentDebugRenderer, then presents.
//!
//! Threading (see Plan §B8 B1 + O3DE AuxGeom double-buffer precedent):
//!   This first iteration presents on the Qt main thread (the idle-tick that also generates the
//!   overlay), so there is no cross-thread synchronization to get wrong while D3D12-direct-present
//!   is brought up. The ISceneRenderer surface contract (OnSurfaceCreated/Resized/AboutToBeDestroyed
//!   + PackViewportSize) and the BeginOverlayFrame/EndOverlayFrame snapshot bracket are already
//!   shaped so a dedicated render thread + lock-free input queue can be dropped in later without
//!   touching the viewport controller. The pending-resize is stored as a uint64 (w<<32|h) so that
//!   move is trivial.
//!
//! Entity-mirror and asset-source are delegated to an embedded NullBackend (no engine scene yet);
//! only the scene renderer is Diligent-specific here.

#include <BackendAPI/IEngineBackend.h>
#include <BackendAPI/IMaterialSource.h>
#include <BackendAPI/ISceneRenderer.h>

#include <Backends/NullBackend.h>
#include <Viewport/DiligentSceneRenderer.h>

namespace CrossEngineEditor
{
    class DiligentBackend final : public IEngineBackend
    {
    public:
        AZ_RTTI(DiligentBackend, "{6C4E1A22-3F7D-4B90-9E1C-2A8F0D5B6E30}", IEngineBackend);

        DiligentBackend() = default;
        ~DiligentBackend() override = default;

        std::expected<void, BackendError> Initialize(const BackendInitParams& params) override;
        void Shutdown() override;
        void Tick(float deltaSeconds) override;

        ISceneRenderer& GetSceneRenderer() override { return m_sceneRenderer; }
        IEntityMirror& GetEntityMirror() override { return m_null.GetEntityMirror(); }
        IAssetSource& GetAssetSource() override { return m_null.GetAssetSource(); }
        IMaterialSource& GetMaterialSource() override { return m_null.GetMaterialSource(); }

    private:
        DiligentSceneRenderer m_sceneRenderer;
        // Diligent backend: entity-mirror + asset-source + material-source are all delegated
        // to the NullBackend until a real engine scene exists. Only the scene renderer is
        // Diligent-specific.
        NullBackend m_null;
    };
} // namespace CrossEngineEditor
