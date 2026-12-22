// SPDX-License-Identifier: Apache-2.0 OR MIT
#include <Window/PaneLayout.h>
#include <Window/ViewPaneRegistry.h>

#include <DockAreaWidget.h>
#include <DockManager.h>
#include <DockSplitter.h>
#include <DockWidget.h>
#include <FloatingDockContainer.h>
#include <QGuiApplication>
#include <QScreen>
#include <QSettings>
#include <QTimer>
#include <QWindow>
#include <QXmlStreamReader>

namespace CrossEngineEditor
{
    namespace
    {
        // The Windows custom frame can change the client area *after* show.
        // Reapply Qt's validated geometry once the first native expose has
        // completed. Never keep a resize handler active during user edits.
        class InitialFrame final : public QObject
        {
        public:
            InitialFrame(ads::CDockManager& manager, const QByteArray& geometry)
                : QObject(&manager), m_manager(manager), m_geometry(geometry)
            {
                auto* handle = manager.window()->windowHandle();
                if (handle && !handle->isExposed())
                {
                    handle->installEventFilter(this);
                }
                else
                {
                    ScheduleRestore();
                }
            }

        private:
            bool eventFilter(QObject* watched, QEvent* event) override
            {
                if (event->type() == QEvent::Expose && static_cast<QWindow*>(watched)->isExposed())
                {
                    watched->removeEventFilter(this);
                    ScheduleRestore();
                }
                return false;
            }

            void ScheduleRestore()
            {
                QTimer::singleShot(0, this, [this]
                {
                    auto* host = m_manager.window();
                    if (!host->isMaximized() && !host->isFullScreen() && !host->isMinimized())
                    {
                        const auto before = host->size();
                        if (!host->restoreGeometry(m_geometry))
                        {
                            qWarning("Could not restore the session frame after initial exposure");
                        }
                        PaneLayout::EnsureReachable(m_manager);
                        qInfo("Session geometry after exposure %dx%d -> %dx%d", before.width(), before.height(),
                            host->width(), host->height());
                    }
                    deleteLater();
                });
            }

            ads::CDockManager& m_manager;
            QByteArray m_geometry;
        };

        struct SavedPane
        {
            bool closed;
            bool floating;
            bool autoHide;
            QString current;
            int tab;
        };
        using SavedPanes = QMap<QString, SavedPane>;

        // ADS deliberately skips unknown dock names. Check its uncompressed XML
        // before restoring anything, then compare with the resulting widgets.
        bool ReadPanes(const QByteArray& state, SavedPanes& panes)
        {
            QXmlStreamReader xml(state);
            if (!xml.readNextStartElement() || xml.name() != u"QtAdvancedDockingSystem" ||
                xml.attributes().value("CentralWidget") != u"ViewportDock")
            {
                return false;
            }
            bool floating = false;
            bool autoHide = false;
            QString current;
            int tabs = 0;
            int index = 0;
            while (!xml.atEnd())
            {
                xml.readNext();
                if (xml.isEndElement() && (xml.name() == u"Area" || xml.name() == u"SideBar") && index != tabs)
                {
                    return false;
                }
                if (!xml.isStartElement())
                {
                    continue;
                }
                const auto attributes = xml.attributes();
                if (xml.name() == u"Container")
                {
                    floating = attributes.value("Floating") == u"1";
                }
                else if (xml.name() == u"Geometry")
                {
                    // ADS ignores the bool returned by restoreGeometry for floats.
                    QWidget probe;
                    if (!probe.restoreGeometry(QByteArray::fromHex(xml.readElementText().toLatin1())))
                    {
                        return false;
                    }
                }
                else if (xml.name() == u"Area" || xml.name() == u"SideBar")
                {
                    current = attributes.value("Current").toString();
                    autoHide = xml.name() == u"SideBar";
                    tabs = attributes.value("Tabs").toInt();
                    index = 0;
                }
                else if (xml.name() == u"Widget")
                {
                    const auto key = attributes.value("Name").toString();
                    const auto closed = attributes.value("Closed");
                    if (key.isEmpty() || panes.contains(key) || (closed != u"0" && closed != u"1"))
                    {
                        return false;
                    }
                    panes.insert(key, {closed == u"1", floating, autoHide, current, index++});
                }
            }
            const auto viewport = panes.constFind("ViewportDock");
            return !xml.hasError() && viewport != panes.cend() && !viewport->closed && !viewport->floating && !viewport->autoHide;
        }

        void MakeReachable(QWidget* window, const QList<QScreen*>& screens)
        {
            const auto frame = window->frameGeometry();
            for (auto* screen : screens)
            {
                const auto visible = screen->availableGeometry().intersected(frame);
                if (visible.width() >= 48 && visible.top() == frame.top() && visible.height() >= 24)
                {
                    return;
                }
            }
            if (auto* screen = screens.value(0))
            {
                const QRect bounds = screen->availableGeometry();
                window->resize(window->size().boundedTo(bounds.size()));
                window->move(bounds.center() - window->rect().center());
            }
        }

        bool Matches(ads::CDockManager& manager, const SavedPanes& expected)
        {
            for (auto it = expected.cbegin(); it != expected.cend(); ++it)
            {
                auto* dock = manager.findDockWidget(it.key());
                auto* area = dock ? dock->dockAreaWidget() : nullptr;
                if (!area || dock->isClosed() != it->closed || dock->isInFloatingContainer() != it->floating ||
                    dock->isAutoHide() != it->autoHide)
                {
                    return false;
                }
                if (!it->autoHide && (area->dockWidget(it->tab) != dock ||
                    (!it->closed && area->currentDockWidget() != manager.findDockWidget(it->current))))
                {
                    return false;
                }
            }
            return true;
        }
    }

    PaneLayout::PaneLayout(ads::CDockManager& manager, ViewPaneRegistry& registry)
        : m_manager(manager)
        , m_registry(registry)
        , m_factory(Capture())
    {
        QObject::connect(qGuiApp, &QGuiApplication::screenRemoved, &manager, [&manager](QScreen* screen)
        {
            EnsureReachable(manager, screen);
        });
    }

    void PaneLayout::EnsureReachable(ads::CDockManager& manager, QScreen* removed)
    {
        auto screens = QGuiApplication::screens();
        screens.removeAll(removed);
        MakeReachable(manager.window(), screens);
        for (auto* window : manager.floatingWidgets())
        {
            MakeReachable(window, screens);
        }
    }

    PaneLayout::Snapshot PaneLayout::Capture() const
    {
        Snapshot snapshot;
        snapshot.geometry = m_manager.window()->saveGeometry();
        snapshot.state = m_manager.saveState();
        for (auto* dock : m_manager.dockWidgetsMap())
        {
            if (dock != m_manager.centralWidget() && dock->dockAreaWidget())
            {
                snapshot.instances.insert(dock->objectName(),
                    QStringList{ dock->property("ceePane").toString(), dock->property("ceeInstance").toString() });
            }
        }
        return snapshot;
    }

    void PaneLayout::Save(const QString& group) const
    {
        if (group == "Session" && m_protectSession)
        {
            qWarning("Preserving the original rejected Session layout.");
            return;
        }
        const auto snapshot = Capture();
        SavedPanes panes;
        if (!ReadPanes(snapshot.state, panes) || !Matches(m_manager, panes) || snapshot.instances.size() + 1 != panes.size())
        {
            qWarning("Refusing to save an incomplete layout to %s", qPrintable(group));
            return;
        }
        QSettings settings;
        settings.beginGroup(group);
        settings.setValue("version", snapshot.version);
        settings.setValue("geometry", snapshot.geometry);
        settings.setValue("state", snapshot.state);
        settings.setValue("instances", snapshot.instances);
        settings.sync();
        if (settings.status() != QSettings::NoError)
        {
            qWarning("Cannot save layout %s", qPrintable(group));
        }
    }

    bool PaneLayout::Apply(const Snapshot& next, bool rollback)
    {
        SavedPanes expected;
        if ((next.version != 0 && next.version != 1) || !ReadPanes(next.state, expected) ||
            (next.version == 1 && next.instances.size() + 1 != expected.size()))
        {
            return false;
        }
        for (const auto& entry : m_registry.Entries())
        {
            if (!entry.m_extension && !expected.contains(entry.DockName()))
            {
                return false;
            }
        }

        QSet<QString> keepOpen;
        for (auto it = expected.cbegin(); it != expected.cend(); ++it)
        {
            if (it.key() == "ViewportDock")
            {
                continue;
            }
            if (!it->closed)
            {
                keepOpen.insert(it.key());
            }
            if (next.version == 0)
            {
                if (!m_manager.findDockWidget(it.key()))
                {
                    return false;
                }
                continue;
            }
            const auto parts = next.instances.value(it.key()).toStringList();
            const auto* entry = m_registry.Find(parts.value(0));
            if (!entry || parts.size() != 2 || entry->DockName(parts[1]) != it.key() ||
                (!parts[1].isEmpty() && !entry->m_options.canHaveMultipleInstances) || (!entry->m_options.isDockable && !it->floating))
            {
                qWarning("Unavailable or invalid saved pane %s", qPrintable(it.key()));
                return false;
            }
        }
        if (!rollback && !m_registry.CanCloseAll(keepOpen))
        {
            return false;
        }

        const Snapshot previous = rollback ? Snapshot{} : Capture();
        const auto restore = [&]
        {
            if (!m_manager.window()->restoreGeometry(next.geometry))
            {
                return false;
            }
            for (const auto& value : next.instances)
            {
                const auto pair = value.toStringList();
                if (!m_registry.EnsureDock(pair[0], pair[1]))
                {
                    return false;
                }
            }
            for (const auto& key : keepOpen)
            {
                auto* dock = m_manager.findDockWidget(key);
                const auto name = dock->property("ceePane").toString();
                const auto* entry = m_registry.Find(name);
                // Built-in material docks are filled after their service starts.
                const auto instance = dock->property("ceeInstance").toString();
                if (!entry || (entry->UsesFactoryOnOpen(instance) && !m_registry.EnsureContent(name, instance)))
                {
                    return false;
                }
            }
            if (!m_manager.restoreState(next.state) || !Matches(m_manager, expected))
            {
                return false;
            }
            EnsureReachable(m_manager);
            m_registry.ReleaseClosedContents();
            return true;
        };

        if (restore())
        {
            return true;
        }
        if (!rollback && !Apply(previous, true))
        {
            qWarning("Could not roll back layout, restoring factory docks.");
            Apply(m_factory, true);
        }
        return false;
    }

    bool PaneLayout::Restore(const QString& group)
    {
        QSettings settings;
        settings.beginGroup(group);
        if (settings.childKeys().isEmpty())
        {
            return false;
        }
        Snapshot next;
        next.geometry = settings.value("geometry").toByteArray();
        next.state = settings.value("state").toByteArray();
        next.instances = settings.value("instances").toMap();
        const bool legacy = !settings.contains("version") && !settings.contains("instances");
        next.version = legacy ? 0 : settings.value("version").toInt();
        if ((legacy || next.version == 1) && Apply(next))
        {
            if (group == "Session" && !m_manager.window()->isMaximized() && !m_manager.window()->isFullScreen())
            {
                QTimer::singleShot(0, &m_manager, [manager = &m_manager, geometry = next.geometry]
                {
                    new InitialFrame(*manager, geometry);
                });
            }
            return true;
        }
        qWarning("Rejected layout %s (version %d). Keeping the previous layout.", qPrintable(group), next.version);
        if (group == "Session")
        {
            m_protectSession = true;
        }
        return false;
    }

    bool PaneLayout::RestoreFactory()
    {
        if (!Apply(m_factory))
        {
            return false;
        }
        SizeDefaultDocks();
        return true;
    }

    void PaneLayout::SizeDefaultDocks()
    {
        // Sandbox uses 15% for Outliner, 20% for Inspector and 25% for
        // the bottom tab group. Scale to the actual available editor area.
        const int width = m_manager.width();
        const int height = m_manager.height();
        // ADS rejects size lists that omit the closed tools sharing this splitter.
        auto* inspector = m_registry.Dock("InspectorDock")->dockAreaWidget();
        auto* split = inspector->parentSplitter();
        auto sizes = split->sizes();
        for (int index = 0; index < sizes.size(); ++index)
        {
            auto* child = split->widget(index);
            if (!child->isHidden())
            {
                sizes[index] = child == inspector ? width / 5 : width * 4 / 5;
            }
        }
        m_manager.setSplitterSizes(inspector, sizes);
        m_manager.setSplitterSizes(m_manager.centralWidget()->dockAreaWidget(), {width * 15 / 100, width * 65 / 100});
        m_manager.setSplitterSizes(m_registry.Dock("AssetBrowserDock")->dockAreaWidget(), {height * 3 / 4, height / 4});
    }
}
