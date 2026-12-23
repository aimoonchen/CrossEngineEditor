// SPDX-License-Identifier: Apache-2.0 OR MIT
#pragma once

#include <AzCore/std/smart_ptr/unique_ptr.h>

namespace CrossEngineEditor
{
    class IEngineBackend;

    // Each factory is defined in its own adapter. The application only sees IEngineBackend.
    AZStd::unique_ptr<IEngineBackend> CreateNullBackend();
    AZStd::unique_ptr<IEngineBackend> CreateLubanBackend();
    AZStd::unique_ptr<IEngineBackend> CreateGodotBackend();
    AZStd::unique_ptr<IEngineBackend> CreateFilamentBackend();
    AZStd::unique_ptr<IEngineBackend> CreateRbfxBackend();
    AZStd::unique_ptr<IEngineBackend> CreateDiligentBackend();
}
