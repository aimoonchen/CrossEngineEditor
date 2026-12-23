// SPDX-License-Identifier: Apache-2.0 OR MIT
#include <Window/PaneLayout.h>
#include <Window/ViewPaneRegistry.h>

#include <DockAreaWidget.h>
#include <DockManager.h>
#include <DockSplitter.h>
#include <DockWidget.h>
#include <FloatingDockContainer.h>
#include <QDataStream>
#include <QGuiApplication>
#include <QScreen>
#include <QSettings>
#include <QStyle>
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

        // QWidget::restoreGeometry rejects an otherwise valid saved window if
        // the display's logical width has changed by more than a factor of 1.25.
        // Recover only the complete Qt 5.12 / Qt 6 v3 record in that case. Let
        // Qt check placement, title clearance and maximization again afterwards.
        bool PrepareGeometry(QByteArray& bytes)
        {
            QWidget probe;
            if (probe.restoreGeometry(bytes))
            {
                return true;
            }
            QDataStream input(bytes);
            input.setVersion(QDataStream::Qt_4_0);
            quint32 magic{};
            quint16 major{}, minor{};
            QRect frame, normal, client;
            qint32 index{}, width{};
            quint8 maximized{}, fullScreen{};
            input >> magic >> major >> minor >> frame >> normal >> index >> maximized >> fullScreen >> width >> client;
            if (input.status() != QDataStream::Ok || !input.atEnd() || magic != 0x1d9d0cb || major != 3 || minor ||
                index < 0 || width <= 0 || !frame.isValid() || !client.isValid() ||
                (maximized && maximized != Qt::WindowMaximized) || (fullScreen && fullScreen != Qt::WindowFullScreen))
            {
                return false;
            }
            auto* screen = QGuiApplication::screens().value(index, QGuiApplication::primaryScreen());
            if (!screen || screen->geometry().width() <= 0)
            {
                return false;
            }
            const int currentWidth = screen->geometry().width();
            const qreal ratio = qreal(width) / currentWidth;
            if (ratio >= 0.8 && ratio <= 1.25)
            {
                return false;
            }
            // Retain the logical size. Old origins can now belong to a
            // different monitor or to a gap between the two screen rectangles.
            const auto center = screen->availableGeometry().center();
            frame.moveCenter(center);
            client.moveCenter(center);
            if (normal.isValid())
            {
                normal.moveCenter(center);
            }
            QDataStream output(&bytes, QIODevice::WriteOnly);
            output.setVersion(QDataStream::Qt_4_0);
            output << magic << major << minor << frame << normal << qint32(QGuiApplication::screens().indexOf(screen))
                   << maximized << fullScreen << qint32(currentWidth) << client;
            qInfo("Recovering session on %s after logical width changed from %d to %d",
                qPrintable(screen->name()), width, currentWidth);
            return output.status() == QDataStream::Ok && probe.restoreGeometry(bytes);
        }

        // ADS deliberately skips unknown dock names. Check its uncompressed XML
        // before restoring anything, then compare with the resulting widgets.
        bool ReadPanes(const QByteArray& state, SavedPanes& panes, QByteArray* adjusted = nullptr)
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
                    const auto hex = xml.readElementText().toLatin1();
                    const auto original = QByteArray::fromHex(hex);
                    auto geometry = original;
                    if (!PrepareGeometry(geometry))
                    {
                        return false;
                    }
                    if (geometry != original)
                    {
                        // Different closed panes can have identical frames.
                        // Update just the corresponding Geometry element.
                        const auto element = "<Geometry>" + hex + "</Geometry>";
                        const auto position = adjusted ? adjusted->indexOf(element) : -1;
                        if (position < 0)
                        {
                            return false;
                        }
                        adjusted->replace(position, element.size(), "<Geometry>" + geometry.toHex(' ') + "</Geometry>");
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

        void MakeReachable(QWidget* window, const QList<QScreen*>& screens, bool tool)
        {
            const auto frame = window->frameGeometry();
            // A few caption buttons can intersect a work area even when the
            // entire draggable part and most of the tool are on a lost screen.
            QScreen* destination = screens.value(0);
            int bestWidth = 0;
            const int caption = window->style()->pixelMetric(QStyle::PM_TitleBarHeight, nullptr, window);
            const int grabWidth = qMin(frame.width(), 48 + 3 * caption);
            for (auto* screen : screens)
            {
                const auto visible = screen->availableGeometry().intersected(frame);
                if (visible.width() >= grabWidth && visible.top() == frame.top() &&
                    visible.height() >= 24 && screens.contains(window->screen()))
                {
                    return;
                }
                if (visible.width() > bestWidth && visible.height() > 0)
                {
                    destination = screen;
                    bestWidth = visible.width();
                }
            }
            if (destination)
            {
                const QRect bounds = destination->availableGeometry();
                // A move across screens can change both the native frame and
                // the logical client size. Fit the original size on arrival.
                const QSize client = window->size();
                window->move(bounds.center() - QRect(QPoint(), frame.size()).center());
                const QSize decoration = window->frameGeometry().size() - window->size();
                window->resize(client.boundedTo(bounds.size() - decoration));
                QRect placed = window->frameGeometry();
                placed.moveCenter(bounds.center());
                // Keep the manipulation target in the middle of the viewport
                // clear when a host and its floating tools recover together.
                if (tool)
                {
                    placed.moveRight(bounds.right());
                }
                window->move(placed.topLeft());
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
        // The work area can also shrink in place (taskbar, scale or resolution).
        // Wait for Qt to update the native frames before checking their positions.
        const auto watch = [&manager](QScreen* screen)
        {
            QObject::connect(screen, &QScreen::availableGeometryChanged, &manager, [&manager]
            {
                EnsureReachable(manager);
            }, Qt::QueuedConnection);
        };
        for (auto* screen : QGuiApplication::screens())
        {
            watch(screen);
        }
        QObject::connect(qGuiApp, &QGuiApplication::screenAdded, &manager, watch);
    }

    void PaneLayout::EnsureReachable(ads::CDockManager& manager, QScreen* removed)
    {
        auto screens = QGuiApplication::screens();
        screens.removeAll(removed);
        MakeReachable(manager.window(), screens, false);
        for (auto* window : manager.floatingWidgets())
        {
            MakeReachable(window, screens, true);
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
        auto state = next.state;
        if ((next.version != 0 && next.version != 1) || !ReadPanes(next.state, expected, &state) ||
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
            if (!m_manager.restoreState(state) || !Matches(m_manager, expected))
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
        if ((legacy || next.version == 1) && PrepareGeometry(next.geometry) && Apply(next))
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
        // QtViewPaneManager starts from screen proportions. Bound the requests
        // by available space so small windows keep a useful central viewport.
        const auto screen = m_manager.screen()->geometry().size();
        const int width = m_manager.width();
        const int height = m_manager.height();
        // Prefer compact Sandbox widths while keeping the factory tools
        // usable on wide displays. Bound both sides by the live dock area,
        // so restoring a maximized window leaves room for the viewport.
        const int left = qBound(width / 8, 323, width / 4);
        const int right = qBound(width / 6, qBound(320, screen.width() / 5, 421), width * 3 / 10);
        const int bottom = qMin(height * 55 / 100, qMin(screen.height() / 4, 441));
        for (auto* splitter : m_manager.findChildren<ads::CDockSplitter*>())
        {
            if (splitter->handleWidth() != 3)
            {
                splitter->setHandleWidth(3);
            }
        }
        // ADS rejects size lists that omit the closed tools sharing this splitter.
        auto* inspector = m_registry.Dock("InspectorDock")->dockAreaWidget();
        auto* split = inspector->parentSplitter();
        auto sizes = split->sizes();
        for (int index = 0; index < sizes.size(); ++index)
        {
            auto* child = split->widget(index);
            if (!child->isHidden())
            {
                sizes[index] = child == inspector ? right : width - right - split->handleWidth();
            }
        }
        m_manager.setSplitterSizes(inspector, sizes);
        m_manager.setSplitterSizes(m_manager.centralWidget()->dockAreaWidget(), {left, width - right - left - 2 * split->handleWidth()});
        m_manager.setSplitterSizes(m_registry.Dock("AssetBrowserDock")->dockAreaWidget(), {height - bottom - split->handleWidth(), bottom});
    }
}
