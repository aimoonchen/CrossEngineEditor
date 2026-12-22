// SPDX-License-Identifier: Apache-2.0 OR MIT
#pragma once

#include <QString>

class QSettings;

namespace CrossEngineEditor::EditorPaths
{
    // Configure QSettings and check storage before the framework creates its FileIO aliases.
    QString PrepareUserStorage();
    bool MigrateSettings(QSettings& legacy, QSettings& current, const QString& oldBin, const QString& root);
    QString UserRoot();
    QString Preferences();
    void SetWorkingProject(const QString& project, const QString& backend);
    QString MaterialDirectory();
    QString RecoveryFile(const QString& backend, const QString& project, const QString& document,
        const QString& untitledId, const QString& defaultSuffix);
}
