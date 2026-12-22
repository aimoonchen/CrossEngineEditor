// SPDX-License-Identifier: Apache-2.0 OR MIT
#include <Window/CeeHotKeys.h>
#include <Window/CeeActionIds.h>

#include <AzCore/Interface/Interface.h>
#include <AzCore/RTTI/RTTI.h>
#include <AzToolsFramework/ActionManager/Action/ActionManagerInternalInterface.h>
#include <AzToolsFramework/ActionManager/HotKey/HotKeyManagerInterface.h>
#include <QAction>
#include <QHash>
#include <QMap>
#include <QSettings>

namespace CrossEngineEditor::HotKeys
{
    namespace
    {
        struct Alias
        {
            const char* oldId;
            AZStd::string_view id;
        };
        constexpr Alias Aliases[] = {
            { "cee.action.file.newLevel", CeeActions::FileNew },
            { "cee.action.file.openLevel", CeeActions::FileOpen },
            { "cee.action.file.saveLevel", CeeActions::FileSave },
            { "cee.action.edit.undo", CeeActions::EditUndo },
            { "cee.action.edit.redo", CeeActions::EditRedo },
            { "cee.action.view.focusSelection", CeeActions::Center },
            { "cee.action.edit.preferences", CeeActions::Preferences },
            { "cee.action.help.documentation", CeeActions::Documentation },
        };
        constexpr auto DefaultProperty = "ceeDefaultShortcut";

        bool Apply(QAction* action, const QKeySequence& key)
        {
            auto* manager = AZ::Interface<AzToolsFramework::HotKeyManagerInterface>::Get();
            return manager && manager->SetActionHotKey(action->objectName().toUtf8().constData(),
                key.toString(QKeySequence::PortableText).toUtf8().constData()).IsSuccess();
        }
    }

    void Migrate()
    {
        QSettings settings;
        if (settings.value("HotKeysVersion").toInt() >= 2)
        {
            return;
        }

        for (const auto& [previous, id] : Aliases)
        {
            const auto oldKey = "HotKeys/" + QString::fromLatin1(previous);
            if (!settings.contains(oldKey))
            {
                continue;
            }
            const auto backup = "HotKeysBackup/v0/" + QString::fromLatin1(previous);
            const auto key = "HotKeys/" + QString::fromLatin1(id.data());
            if (!settings.contains(backup))
            {
                settings.setValue(backup, settings.value(oldKey));
            }
            if (!settings.contains(key)) // An explicit empty shortcut also wins.
            {
                settings.setValue(key, settings.value(oldKey));
            }
        }
        settings.sync();
        if (settings.status() != QSettings::NoError)
        {
            qWarning("Cannot back up shortcuts. Keeping legacy settings.");
            return;
        }

        for (const auto& alias : Aliases)
        {
            settings.remove("HotKeys/" + QString::fromLatin1(alias.oldId));
        }
        settings.setValue("HotKeysVersion", 2);
        settings.sync();
        if (settings.status() != QSettings::NoError)
        {
            qWarning("Could not persist the shortcut migration.");
        }
    }

    bool IsEditable(const QAction* action)
    {
        if (!action)
        {
            return false;
        }
        const QString id = action->objectName();
        return id.startsWith("cee.action.") || id.startsWith("o3de.action.");
    }

    void RememberDefault(QAction* action, const QKeySequence& shortcut)
    {
        action->setProperty(DefaultProperty, shortcut);
    }

    void Restore(QList<QAction*> commands)
    {
        auto* actions = AZ::Interface<AzToolsFramework::ActionManagerInternalInterface>::Get();
        QSettings settings;
        settings.beginGroup("HotKeys");
        // Collect every override before testing conflicts so swapping two keys is legal.
        QMap<QString, QAction*> overrides;
        for (const auto& id : settings.allKeys())
        {
            if (auto* action = actions->GetAction(id.toUtf8().constData()); IsEditable(action))
            {
                overrides.insert(id, action);
                if (!commands.contains(action))
                {
                    commands.append(action);
                }
            }
        }
        QHash<QKeySequence, QAction*> occupied;
        for (auto* action : commands)
        {
            if (!action->property(DefaultProperty).isValid())
            {
                RememberDefault(action, action->shortcut());
            }
            if (!overrides.contains(action->objectName()) && !action->shortcut().isEmpty())
            {
                occupied.insert(action->shortcut(), action);
            }
        }
        for (auto it = overrides.cbegin(); it != overrides.cend(); ++it)
        {
            const auto text = settings.value(it.key()).toString();
            auto key = QKeySequence::fromString(text, QKeySequence::PortableText);
            if (!text.isEmpty() && (key.isEmpty() || key[0].key() == Qt::Key_unknown))
            {
                qWarning("Invalid saved shortcut for %s", qPrintable(it.key()));
                key = it.value()->property(DefaultProperty).value<QKeySequence>();
            }
            if (auto* owner = occupied.value(key))
            {
                qWarning("Shortcut %s already assigned to %s. Leaving %s unbound.",
                    qPrintable(text), qPrintable(owner->objectName()), qPrintable(it.key()));
                key = {};
            }
            if (!Apply(it.value(), key))
            {
                qWarning("Could not apply shortcut for %s", qPrintable(it.key()));
            }
            else if (!key.isEmpty())
            {
                occupied.insert(key, it.value());
            }
        }
    }

    QString Rebind(QAction* action, const QList<QAction*>& commands, const QKeySequence& shortcut, bool reset)
    {
        if (!action->property(DefaultProperty).isValid())
        {
            RememberDefault(action, action->shortcut());
        }
        const auto key = reset ? action->property(DefaultProperty).value<QKeySequence>() : shortcut;
        for (const auto* other : commands)
        {
            if (other != action && !key.isEmpty() && other->shortcuts().contains(key))
            {
                return QObject::tr("%1 is assigned to %2.").arg(key.toString(QKeySequence::NativeText), other->text());
            }
        }
        if (!Apply(action, key))
        {
            return QObject::tr("The shortcut could not be applied.");
        }
        const auto path = "HotKeys/" + action->objectName();
        QSettings settings;
        if (reset)
        {
            settings.remove(path);
        }
        else
        {
            settings.setValue(path, key.toString(QKeySequence::PortableText));
        }
        settings.sync();
        return settings.status() == QSettings::NoError ? QString{} : QObject::tr("Could not save the shortcut.");
    }
}
