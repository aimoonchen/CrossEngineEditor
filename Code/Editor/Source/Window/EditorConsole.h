// SPDX-License-Identifier: Apache-2.0 OR MIT
#pragma once
class QWidget;

namespace CrossEngineEditor
{
    QWidget* CreateEditorConsole();
    QWidget* CreateConsoleVariables();
    QWidget* CreateErrorReport(QWidget* console);
}
