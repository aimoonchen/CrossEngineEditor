// SPDX-License-Identifier: Apache-2.0 OR MIT
#include <Application/EditorPaths.h>
#include <AzCore/Settings/StandaloneUserRoot.h>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QTemporaryFile>

namespace CrossEngineEditor::EditorPaths
{
    namespace
    {
        constexpr const char* ProjectKey = "/CEE/Paths/WorkingProject";

        QString Identity(const QString& path)
        {
            if (path.isEmpty())
            {
                return {};
            }
            const QFileInfo info(path);
            const QString canonical = info.canonicalFilePath();
            return QDir::cleanPath(canonical.isEmpty() ? info.absoluteFilePath() : canonical).toCaseFolded();
        }

        QString Key(const QString& value)
        {
            return QString::fromLatin1(QCryptographicHash::hash(value.toUtf8(), QCryptographicHash::Sha256).toHex().left(32));
        }

        // A read-only installation may also have read-only legacy files. Copy
        // their data into a new writable file, leaving both existing files intact.
        bool CopyMissing(const QString& from, const QString& to)
        {
            if (QFileInfo::exists(to))
            {
                return true;
            }
            QFile input(from);
            QSaveFile output(to);
            if (!input.open(QFile::ReadOnly) || !output.open(QFile::WriteOnly))
            {
                return false;
            }
            const QByteArray bytes = input.readAll();
            return input.error() == QFile::NoError && output.write(bytes) == bytes.size() && output.commit();
        }
    }

    QString UserRoot()
    {
        return QDir::fromNativeSeparators(QString::fromUtf8(AZ::SettingsRegistryMergeUtils::StandaloneUserRoot().c_str()));
    }

    QString Preferences()
    {
        return QDir(UserRoot()).filePath("cee_preferences.setreg");
    }

    void SetWorkingProject(const QString& project, const QString& backend)
    {
        // Retain the backend's own VFS input. Publish a filesystem root only
        // when the explicitly supplied project resolves to a directory.
        const QFileInfo info(project);
        const QString path = !project.isEmpty() && info.isDir() ? info.canonicalFilePath() : QString{};
        AZ::SettingsRegistry::Get()->Set(ProjectKey, path.toUtf8().constData());
        const QString workspace = Key(backend + "/" + Identity(project));
        AZ::SettingsRegistry::Get()->Set("/O3DE/AssetBrowser/Favorites/Workspace", workspace.toUtf8().constData());
    }

    QString MaterialDirectory()
    {
        AZStd::string project;
        if (auto* registry = AZ::SettingsRegistry::Get(); registry && registry->Get(project, ProjectKey) && !project.empty())
        {
            return QString::fromUtf8(project.c_str());
        }
        return QDir(UserRoot()).filePath("Materials");
    }

    bool MigrateSettings(QSettings& legacy, QSettings& current, const QString& oldBin, const QString& root)
    {
        const QString marker = QStringLiteral("Migration/UserStorageVersion");
        if (current.value(marker).toInt() >= 1)
        {
            return current.status() == QSettings::NoError;
        }
        legacy.setFallbacksEnabled(false);
        const auto keys = legacy.allKeys();
        const QDir directory(root);
        const QString backup = directory.filePath("Legacy");
        if (legacy.status() != QSettings::NoError || current.status() != QSettings::NoError ||
            (!keys.isEmpty() && !directory.mkpath("Legacy")))
        {
            return false;
        }
        if (!keys.isEmpty())
        {
            QSettings snapshot(QDir(backup).filePath("settings.ini"), QSettings::IniFormat);
            for (const auto& key : keys)
            {
                if (!snapshot.contains(key))
                {
                    snapshot.setValue(key, legacy.value(key));
                }
            }
            snapshot.sync();
            if (snapshot.status() != QSettings::NoError)
            {
                return false;
            }
        }
        const QStringList files{ QStringLiteral("cee_preferences.setreg"), QStringLiteral("user/UserSettings.xml") };
        for (const QString& name : files)
        {
            const auto source = QDir(oldBin).filePath(name);
            const auto saved = QDir(backup).filePath(QFileInfo(name).fileName());
            if (QFileInfo::exists(source) && (!directory.mkpath("Legacy") || !CopyMissing(source, saved)))
            {
                return false;
            }
        }
        for (const QString& name : files)
        {
            const auto file = QFileInfo(name).fileName();
            const auto saved = QDir(backup).filePath(file);
            if (QFileInfo::exists(saved) && !CopyMissing(saved, directory.filePath(file)))
            {
                return false;
            }
        }
        for (const auto& key : keys)
        {
            if (!current.contains(key))
            {
                current.setValue(key, legacy.value(key));
            }
        }
        current.setValue(marker, 1);
        current.sync();
        return current.status() == QSettings::NoError;
    }

    QString PrepareUserStorage()
    {
        const QString root = UserRoot();
        if (root.isEmpty())
        {
            return QStringLiteral("Expected a valid absolute path in CEE_USER_ROOT or LOCALAPPDATA.");
        }
        const QDir user(root);
        for (const auto* child : { ".", "log", "Cache", "Recovery", "Materials", "CrossEngineEditor" })
        {
            const QString dir = user.filePath(QString::fromLatin1(child));
            QTemporaryFile probe(QDir(dir).filePath(".cee-write-XXXXXX"));
            if (!user.mkpath(QString::fromLatin1(child)) || !probe.open() || probe.write("ok") != 2 || !probe.flush())
            {
                return QStringLiteral("Cannot write editor data to %1.").arg(QDir::toNativeSeparators(dir));
            }
        }
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, root);
        // A test or portable override is a separate profile. Never seed it from the live user's registry.
        if (!qEnvironmentVariableIsSet("CEE_USER_ROOT"))
        {
            const QString name = QStringLiteral("CrossEngineEditor");
            QSettings legacy(QSettings::NativeFormat, QSettings::UserScope, name, name);
            QSettings current(QSettings::IniFormat, QSettings::UserScope, name, name);
            const QDir bin(QString::fromUtf8(AZ::Utils::GetExecutableDirectory().c_str()));
            if (!MigrateSettings(legacy, current, bin.path(), root))
            {
                return QStringLiteral("Could not back up or import editor settings in %1.").arg(root);
            }
        }
        return {};
    }

    QString RecoveryFile(const QString& backend, const QString& project, const QString& document,
        const QString& untitledId, const QString& defaultSuffix)
    {
        const QString projectKey = Identity(project);
        const QString relative = document.startsWith("res://") ? document.mid(6) : document;
        const QString documentKey = document.isEmpty() ? untitledId : Identity(QDir(projectKey).absoluteFilePath(relative));
        const QFileInfo file(document);
        const QString suffix = file.suffix().isEmpty() ? defaultSuffix : file.suffix();
        static const QRegularExpression safePart(QStringLiteral("^[A-Za-z0-9_-]{1,32}$"));
        if (documentKey.isEmpty() || !safePart.match(backend).hasMatch() || !safePart.match(suffix).hasMatch())
        {
            return {};
        }
        // Only backend IDs and extensions enter the filename. Paths can contain
        // reserved Windows characters and two folders can contain the same basename.
        return QDir(UserRoot()).filePath(QStringLiteral("Recovery/%1/%2/%3.%4")
            .arg(backend, Key(projectKey), Key(documentKey), suffix));
    }
}
