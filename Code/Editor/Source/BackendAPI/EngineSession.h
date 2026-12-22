/*
 * Copyright (c) Cross-Engine Editor Project.
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */
#pragma once

#include <cstdio>
#include <string_view>

namespace CrossEngineEditor
{
    // Process lifetime, on the Qt main thread. Surface changes may reattach a
    // renderer but must never start a second native runtime, even sequentially.
    class EngineSession final
    {
    public:
        static bool Select(std::string_view owner)
        {
            if (!s_owner.empty() || owner.empty())
            {
                return Violation("select");
            }
            s_owner = owner; // application backend name lives through Finish()
            return true;
        }

        static bool Start(std::string_view owner)
        {
            if (s_finished || owner != s_owner || s_starts)
            {
                return Violation("start");
            }
            ++s_starts;
            return true;
        }

        static void Stop(std::string_view owner)
        {
            if (owner != s_owner || s_stops == s_starts)
            {
                Violation("stop");
                return;
            }
            ++s_stops;
        }

        static void BeginFrame() { ++s_tick; }

        static bool NativeFrame(std::string_view owner)
        {
            if (owner != s_owner || s_starts == s_stops || s_lastTick == s_tick)
            {
                return Violation("frame");
            }
            s_lastTick = s_tick;
            ++s_frames;
            return true;
        }

        static void Finish()
        {
            if (s_starts != s_stops || s_finished)
            {
                Violation("finish");
            }
            s_finished = true;
            std::fprintf(stderr, "CEE session %.*s starts=%u stops=%u frames=%llu violations=%u\n",
                static_cast<int>(s_owner.size()), s_owner.data(), s_starts, s_stops, s_frames, s_violations);
            s_owner = "finished";
        }

    private:
        static bool Violation(const char* operation)
        {
            ++s_violations;
            std::fprintf(stderr, "CEE session violation at %s\n", operation);
            return false;
        }

        inline static std::string_view s_owner;
        inline static bool s_finished = false;
        inline static unsigned s_starts = 0, s_stops = 0, s_violations = 0;
        inline static unsigned long long s_tick = 0, s_lastTick = 0, s_frames = 0;
    };
}
