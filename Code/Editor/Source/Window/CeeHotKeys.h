// SPDX-License-Identifier: Apache-2.0 OR MIT
#pragma once

#include <QKeySequence>
#include <QList>

class QAction;

namespace CrossEngineEditor::HotKeys
{
    void Migrate();
    void Restore(QList<QAction*> commands);
    bool IsEditable(const QAction* action);
    void RememberDefault(QAction* action, const QKeySequence& shortcut);
    QString Rebind(QAction* action, const QList<QAction*>& commands, const QKeySequence& shortcut, bool reset);
}
