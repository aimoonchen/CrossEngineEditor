/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Application/CrossEngineEditorApplication.h>

#include <AzCore/Debug/Trace.h>
#include <AzQtComponents/Application/AzQtApplication.h>

int main(int argc, char** argv)
{
    const AZ::Debug::Trace tracer;
    AzQtComponents::AzQtApplication::InitializeDpiScaling();

    CrossEngineEditor::CrossEngineEditorApplication app(&argc, &argv);
    // The generated Tools specialization may list the entire project's runtime
    // (including Atom). Keep framework static modules, load engines only via CEE.
    AZ::ComponentApplication::StartupParameters startup;
    startup.m_loadDynamicModules = false;
    app.Start({}, startup);
    const int result = app.HasBackend() ? 0 : 2;
    app.RunMainLoop();
    app.Stop();

    return result;
}
