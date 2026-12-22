/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Window/ViewPaneRegistry.h>

#include <AzToolsFramework/API/ToolsApplicationAPI.h>
#include <DockAreaWidget.h>
#include <DockManager.h>
#include <DockWidget.h>
#include <FloatingDockContainer.h>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QPointer>
#include <AzCore/std/algorithm.h>

namespace CrossEngineEditor
{
    namespace
    {
        constexpr auto InstanceSeparator = "::instance::";

        ads::DockWidgetArea DockArea(Qt::DockWidgetArea area)
        {
            switch (area)
            {
            case Qt::LeftDockWidgetArea:   return ads::LeftDockWidgetArea;
            case Qt::RightDockWidgetArea:  return ads::RightDockWidgetArea;
            case Qt::TopDockWidgetArea:    return ads::TopDockWidgetArea;
            case Qt::BottomDockWidgetArea: return ads::BottomDockWidgetArea;
            default:                       return ads::RightDockWidgetArea;
            }
        }

        // A close event asks the content for permission without hiding it, which
        // also lets us check all instances before committing an unregister.
        bool AcceptsClose(ads::CDockWidget* dock)
        {
            if (!dock->isClosed() && dock->widget())
            {
                QCloseEvent event;
                QCoreApplication::sendEvent(dock->widget(), &event);
                return event.isAccepted();
            }
            return true;
        }
    }

    QString ViewPaneEntry::DockName(const QString& instance) const
    {
        const QString& key = m_options.saveKeyName.isEmpty() ? m_name : m_options.saveKeyName;
        return instance.isEmpty() ? key : key + InstanceSeparator + instance;
    }

    void ViewPaneRegistry::SetManager(ads::CDockManager* manager)
    {
        m_manager = manager;
    }

    const ViewPaneEntry* ViewPaneRegistry::Find(const QString& name) const
    {
        for (const auto& entry : m_entries)
        {
            if (entry.m_name == name)
            {
                return &entry;
            }
        }
        return nullptr;
    }

    bool ViewPaneRegistry::RegisterPane(ViewPaneEntry entry)
    {
        const QString key = entry.DockName();
        if (entry.m_name.trimmed().isEmpty() || !entry.m_factory || Find(entry.m_name) ||
            key == "ViewportDock" || key.contains(InstanceSeparator) ||
            AZStd::any_of(m_entries.begin(), m_entries.end(), [&key](const auto& other) { return other.DockName() == key; }))
        {
            qWarning("Invalid or duplicate view pane '%s' (ADS key '%s')", qPrintable(entry.m_name), qPrintable(key));
            return false;
        }
        m_entries.push_back(AZStd::move(entry));
        if (m_initialized)
        {
            CreateDock(m_entries.back(), {});
            if (m_onRegistrationChanged)
            {
                m_onRegistrationChanged(m_entries.back().m_name);
            }
        }
        return true;
    }

    bool ViewPaneRegistry::RegisterExtension(const QString& name, const QString& category,
        const AzToolsFramework::ViewPaneOptions& options, const AZStd::function<QWidget*(QWidget*)>& factory)
    {
        return RegisterPane({ name, name, category, options.preferedDockingArea, 1000,
            [factory] { return factory(nullptr); }, false, {}, true, options });
    }

    ads::CDockWidget* ViewPaneRegistry::Dock(const QString& name, const QString& instance) const
    {
        const auto* entry = Find(name);
        return entry && m_manager ? m_manager->findDockWidget(entry->DockName(instance)) : nullptr;
    }

    ads::CDockWidget* ViewPaneRegistry::CreateDock(const ViewPaneEntry& entry, const QString& instance)
    {
        const QString key = entry.DockName(instance);
        if (auto* existing = m_manager->findDockWidget(key))
        {
            return existing;
        }

        const bool additional = !entry.m_extension && !instance.isEmpty() && !entry.m_requiresBinding;
        const auto title = additional ? QStringLiteral("%1 (%2)").arg(entry.m_title, instance) : entry.m_title;
        auto* dock = new ads::CDockWidget(m_manager, title, m_manager);
        dock->setObjectName(key);
        dock->setProperty("ceePane", entry.m_name);
        dock->setProperty("ceeInstance", instance);
        if (entry.UsesFactoryOnOpen(instance))
        {
            dock->setFeature(ads::CDockWidget::CustomCloseHandling, true);
            connect(dock, &ads::CDockWidget::closeRequested, this, [this, name = entry.m_name, instance]
            {
                Close(name, instance);
            });
        }

        if (!entry.m_options.isDockable || entry.m_area == Qt::NoDockWidgetArea)
        {
            if (!entry.m_options.isDockable)
            {
                dock->setFeature(ads::CDockWidget::DockWidgetMovable, false);
                dock->setFeature(ads::CDockWidget::DockWidgetPinnable, false);
            }
            auto* floating = m_manager->addDockWidgetFloating(dock);
            floating->setGeometry(entry.m_options.paneRect);
        }
        else if (auto* primary = Dock(entry.m_name); additional && primary && primary->dockAreaWidget())
        {
            m_manager->addDockWidget(ads::RightDockWidgetArea, dock, primary->dockAreaWidget());
        }
        else if (auto* sibling = m_manager->findDockWidget(entry.m_tabWith); sibling && sibling->dockAreaWidget())
        {
            // A hidden tool may be grouped with an inactive sibling (for
            // example Console). Keep the current tab of the whole group.
            auto* area = sibling->dockAreaWidget();
            auto* current = area->currentDockWidget();
            m_manager->addDockWidgetTabToArea(dock, area);
            (current ? current : sibling)->setAsCurrentTab();
        }
        else
        {
            m_manager->addDockWidget(DockArea(entry.m_area), dock);
        }
        if (!entry.m_openByDefault || !instance.isEmpty())
        {
            dock->toggleView(false);
        }
        return dock;
    }

    void ViewPaneRegistry::CreateDefaultDocks()
    {
        // ADS requires the central widget to be the first registration. Leave
        // optional contents unconstructed until opened or restored.
        m_initialized = true;
        QStringList visible;
        for (const auto& entry : m_entries)
        {
            CreateDock(entry, {});
            if (entry.m_openByDefault)
            {
                visible.append(entry.m_name);
            }
        }
        for (const auto& name : visible)
        {
            EnsureContent(name);
        }
    }

    ads::CDockWidget* ViewPaneRegistry::EnsureDock(const QString& name, const QString& instance)
    {
        const auto* entry = Find(name);
        if (!m_initialized || !entry || (!instance.isEmpty() && !entry->m_options.canHaveMultipleInstances))
        {
            return nullptr;
        }
        return CreateDock(*entry, instance);
    }

    QWidget* ViewPaneRegistry::EnsureContent(const QString& name, const QString& instance)
    {
        QPointer<ads::CDockWidget> dock = EnsureDock(name, instance);
        if (!dock)
        {
            return nullptr;
        }
        if (!dock->widget() && !dock->property("ceeCreating").toBool())
        {
            if (!instance.isEmpty() && Find(name)->m_requiresBinding)
            {
                return nullptr;
            }
            // A plugin can register another pane while constructing its widget.
            const auto factory = Find(name)->m_factory;
            dock->setProperty("ceeCreating", true);
            QWidget* content = factory();
            if (!dock || dock != Dock(name, instance))
            {
                delete content;
                return nullptr;
            }
            dock->setProperty("ceeCreating", false);
            if (!content)
            {
                qWarning("No widget returned by view pane '%s'", qPrintable(name));
                return nullptr;
            }
            dock->setWidget(content);
        }
        return dock->widget();
    }

    QWidget* ViewPaneRegistry::Open(const QString& name, const QString& instance)
    {
        QPointer<QWidget> content = EnsureContent(name, instance);
        if (content)
        {
            auto* dock = Dock(name, instance);
            const bool wasClosed = dock->isClosed();
            dock->toggleView(true);
            dock->raise();
            content->setFocus(Qt::OtherFocusReason);
            if (wasClosed)
            {
                AzToolsFramework::EditorEventsBus::Broadcast(&AzToolsFramework::EditorEvents::OnViewPaneOpened, name.toUtf8().constData());
            }
        }
        return content;
    }

    bool ViewPaneRegistry::Close(const QString& name, const QString& instance)
    {
        auto* dock = Dock(name, instance);
        if (!dock || dock->isClosed())
        {
            return true;
        }
        if (!AcceptsClose(dock))
        {
            return false;
        }
        const auto* entry = Find(name);
        const bool remove = entry->UsesFactoryOnOpen(instance) && entry->m_options.isDeletable;
        dock->toggleView(false);
        if (remove && dock->widget())
        {
            dock->takeWidget()->deleteLater();
        }
        AzToolsFramework::EditorEventsBus::Broadcast(&AzToolsFramework::EditorEvents::OnViewPaneClosed, name.toUtf8().constData());
        return true;
    }

    void ViewPaneRegistry::ReleaseClosedContents()
    {
        for (auto* dock : m_manager->dockWidgetsMap())
        {
            const auto* entry = Find(dock->property("ceePane").toString());
            // Context reset closes pinned editors via EditorRequests. After a
            // restart no live binding exists, so discard only the empty shell.
            if (entry && entry->m_requiresBinding && !dock->property("ceeInstance").toString().isEmpty() && !dock->widget())
            {
                dock->deleteDockWidget();
            }
            else if (entry && entry->UsesFactoryOnOpen(dock->property("ceeInstance").toString())
                && entry->m_options.isDeletable && dock->isClosed() && dock->widget())
            {
                dock->takeWidget()->deleteLater();
            }
        }
    }

    bool ViewPaneRegistry::CanCloseAll(const QSet<QString>& keepOpen) const
    {
        for (auto* dock : m_manager->dockWidgetsMap())
        {
            const auto* entry = Find(dock->property("ceePane").toString());
            if (entry && entry->m_extension && !keepOpen.contains(dock->objectName()) && !AcceptsClose(dock))
            {
                return false;
            }
        }
        return true;
    }

    bool ViewPaneRegistry::Unregister(const QString& name)
    {
        const auto* entry = Find(name);
        if (!entry || !entry->m_extension)
        {
            return false;
        }
        QList<ads::CDockWidget*> docks;
        for (auto* dock : m_manager->dockWidgetsMap())
        {
            if (dock->property("ceePane").toString() == name)
            {
                if (!AcceptsClose(dock))
                {
                    return false;
                }
                docks.append(dock);
            }
        }
        AZStd::erase_if(m_entries, [&name](const ViewPaneEntry& pane) { return pane.m_name == name; });
        for (auto* dock : docks)
        {
            dock->toggleView(false);
            dock->deleteDockWidget();
        }
        if (m_onRegistrationChanged)
        {
            m_onRegistrationChanged(name);
        }
        return true;
    }
} // namespace CrossEngineEditor
