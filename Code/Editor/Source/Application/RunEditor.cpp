/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Application/CrossEngineEditorApplication.h>
#include <Application/EditorPaths.h>
#include <QMessageBox>

#include <AzCore/Debug/Trace.h>
#include <AzQtComponents/Application/AzQtApplication.h>

#if defined(CEE_ENABLE_DOCUMENT_TESTS)
#include <QTimer>
#include <functional>
namespace CrossEngineEditor
{
    std::function<void()> PrepareEditorTests();
}
#endif

int CrossEngineEditor::RunEditor(int argc, char** argv, BackendFactory factory)
{
    const AZ::Debug::Trace tracer;
    AzQtComponents::AzQtApplication::InitializeDpiScaling();

    if (const QString error = CrossEngineEditor::EditorPaths::PrepareUserStorage(); !error.isEmpty())
    {
        qCritical("CrossEngineEditor: %s", qPrintable(error));
        if (!qEnvironmentVariableIsSet("CEE_TEST_OUTPUT"))
        {
            QApplication errorApp(argc, argv);
            QMessageBox::critical(nullptr, QStringLiteral("CrossEngineEditor"), error);
        }
        return 2;
    }

    CrossEngineEditor::CrossEngineEditorApplication app(&argc, &argv, factory);
#if defined(CEE_ENABLE_DOCUMENT_TESTS)
    // Connect observers after AZ construction but before StartCommon builds the UI.
    auto tests = CrossEngineEditor::PrepareEditorTests();
#endif
    // The generated Tools specialization may list the entire project's runtime
    // (including Atom). Keep framework static modules, load engines only via CEE.
    AZ::ComponentApplication::StartupParameters startup;
    startup.m_loadDynamicModules = false;
    app.Start({}, startup);
#if defined(CEE_ENABLE_DOCUMENT_TESTS)
    // Never count framework startup time against the first layout/paint turn.
    if (tests && app.HasBackend())
    {
        QTimer::singleShot(1000, &app, std::move(tests));
    }
#endif
    const int result = app.HasBackend() ? 0 : 2;
    app.RunMainLoop();
    app.Stop();

    return result;
}
