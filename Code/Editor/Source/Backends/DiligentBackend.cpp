/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <BackendAPI/BackendFactory.h>
#include <Backends/DiligentBackend.h>

namespace CrossEngineEditor
{
    AZStd::unique_ptr<IEngineBackend> CreateDiligentBackend()
    {
        return AZStd::make_unique<DiligentBackend>();
    }

    std::expected<void, BackendError> DiligentBackend::Initialize(const BackendInitParams& params)
    {
        // Device + swapchain are created lazily on first surface expose (Plan §B2); the entity /
        // asset delegates just need their own init.
        return m_null.Initialize(params);
    }

    void DiligentBackend::Shutdown()
    {
        m_null.Shutdown();
    }

    void DiligentBackend::Tick(float deltaSeconds)
    {
        m_null.Tick(deltaSeconds);
    }

} // namespace CrossEngineEditor
