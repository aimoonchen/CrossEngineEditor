/*
 * Copyright (c) Cross-Engine Editor Project.
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

// Run in its own process. These seven rejected calls are intentional.
#include <BackendAPI/EngineSession.h>

int main()
{
    using Session = CrossEngineEditor::EngineSession;
    if (!Session::Select("rbfx") || Session::Select("godot") || Session::Start("godot") ||
        !Session::Start("rbfx") || Session::Start("rbfx"))
    {
        return 1;
    }
    Session::BeginFrame();
    if (Session::NativeFrame("luban") || !Session::NativeFrame("rbfx") || Session::NativeFrame("rbfx"))
    {
        return 2;
    }
    Session::BeginFrame();
    if (!Session::NativeFrame("rbfx"))
    {
        return 3;
    }
    Session::Stop("rbfx");
    if (Session::Start("rbfx") || Session::NativeFrame("rbfx"))
    {
        return 4;
    }
    Session::Finish();
    return 0;
}
