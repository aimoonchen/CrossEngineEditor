// SPDX-License-Identifier: Apache-2.0 OR MIT
#pragma once

#include <AzCore/Utils/Utils.h>

namespace AZ::SettingsRegistryMergeUtils
{
    // Called before ComponentApplication exists and again for registry rebuilds.
    // Keep startup independent of Qt, the working directory and the O3DE manifest.
    inline AZ::IO::FixedMaxPath StandaloneUserRoot()
    {
        AZ::IO::FixedMaxPath root;
        const bool overridden = AZ::Utils::IsEnvSet("CEE_USER_ROOT");
        root.Native().resize_and_overwrite(root.Native().max_size(), [overridden](char* buffer, size_t size)
        {
            auto value = AZ::Utils::GetEnv(AZStd::span(buffer, size), overridden ? "CEE_USER_ROOT" : "LOCALAPPDATA");
            return value ? value.GetValue().size() : 0;
        });
        if (!root.IsAbsolute() || root.Native().size() + 128 > root.Native().max_size())
        {
            return {};
        }
        if (!overridden)
        {
            root /= "CrossEngineEditor";
        }
        return root.LexicallyNormal();
    }
}
