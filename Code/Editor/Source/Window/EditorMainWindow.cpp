/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Window/EditorMainWindow.h>
#include <Window/CeeActionIds.h>
#include <Window/CeeHotKeys.h>
#include <Application/CeeAssetBrowserService.h>
#include <AzAssetBrowser/AzAssetBrowserWindow.h>
#include <Window/CeePreferences.h>
#include <Window/CeePreferencesDialog.h>
#include <Window/CommandPalette.h>
#include <Window/ViewPaneRegistry.h>
#include <Window/PaneLayout.h>
#include <Viewport/GizmoManager.h>
#include <AzCore/Component/TransformBus.h>
#include <Viewport/EditorViewportWidget.h>
#include <Application/CrossEngineEditorApplication.h>
#include <Application/PrefabLevelIO.h>
#include <Application/EditorPaths.h>
#include <QUuid>
#include <QFile>
#include <Application/EntityMirrorBridge.h>
#include <BackendAPI/IEngineBackend.h>
#include <BackendAPI/IEntityMirror.h>
#include <BackendAPI/IMaterialSource.h>
#include <Framework/EngineNodeComponent.h>
#include <MaterialEditor/CeeMaterialDocument.h>
#include <MaterialEditor/CeeMaterialDocumentInspector.h>
#include <MaterialEditor/CeeMaterialPreviewPanel.h>
#include <MaterialEditor/CeeMaterialToolbar.h>
#include <MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentInspector.h>

// Vendor: AtomToolsFramework Document system request bus
#include "MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentSystemRequestBus.h"
#include "MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentRequestBus.h"

#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzCore/Component/Entity.h>
#include <AzCore/Interface/Interface.h>
#include <AzCore/IO/FileIO.h>
#include <AzCore/IO/GenericStreams.h>
#include <AzCore/Math/Crc.h>
#include <AzCore/Math/Vector3.h>
#include <AzCore/std/algorithm.h>
#include <AzCore/std/functional.h>

#include <AzToolsFramework/ActionManager/Action/ActionManagerInternalInterface.h>
#include <AzToolsFramework/ActionManager/Action/ActionManagerInterface.h>
#include <AzToolsFramework/ActionManager/Menu/MenuManagerInterface.h>
#include <AzToolsFramework/ActionManager/Menu/MenuManagerInternalInterface.h>
#include <AzToolsFramework/API/ToolsApplicationAPI.h>
#include <AzToolsFramework/Editor/ActionManagerIdentifiers/EditorContextIdentifiers.h>
#include <AzToolsFramework/Editor/ActionManagerIdentifiers/EditorMenuIdentifiers.h>
#include <AzToolsFramework/Entity/PrefabEditorEntityOwnershipInterface.h>
#include <AzToolsFramework/UI/UICore/QTreeViewStateSaver.hxx>
#include <Window/EditorConsole.h>
#include <AssetEditor/AssetEditorWindow.h>
#include <AzToolsFramework/API/EditorPythonRunnerRequestsBus.h>
#include <AzToolsFramework/PythonTerminal/ScriptTermDialog.h>
#include <AzToolsFramework/PaintBrush/GlobalPaintBrushSettingsRequestBus.h>
#include <AzToolsFramework/PaintBrush/GlobalPaintBrushSettingsWindow.h>
#include <AzToolsFramework/UI/Notifications/ToastBus.h>
#include <AzToolsFramework/UI/Notifications/ToastNotificationsView.h>
#include <AzToolsFramework/UI/Outliner/EntityOutlinerWidget.hxx>
#include <AzToolsFramework/UI/PropertyEditor/EntityPropertyEditor.hxx>
#include <AzToolsFramework/Viewport/ViewportSettings.h>

#include <AzQtComponents/Components/ToastNotificationConfiguration.h>
#include <AzQtComponents/Components/Widgets/FileDialog.h>
#include <AzQtComponents/Components/Widgets/ElidingLabel.h>
#include <AzQtComponents/Components/Widgets/SegmentBar.h>

AZ_PUSH_DISABLE_WARNING(4251 4800, "-Wunknown-warning-option")
#include <DockManager.h>
#include <DockWidget.h>
#include <DockWidgetTab.h>
#include <QSplitter>
#include <DockAreaWidget.h>
#include <FloatingDockContainer.h>
AZ_POP_DISABLE_WARNING

AZ_PUSH_DISABLE_WARNING(4251 4800, "-Wunknown-warning-option")
#include <QAction>
#include <QActionGroup>
#include <QClipboard>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif
#include <QCloseEvent>
#include <QScreen>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QInputDialog>
#include <QFormLayout>
#include <QDoubleSpinBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QDesktopServices>
#include <QFileInfo>
#include <QUrl>
#include <QGuiApplication>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QResizeEvent>
#include <QSet>
#include <QSettings>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QTextDocument>
#include <QShowEvent>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>
AZ_POP_DISABLE_WARNING

namespace
{
    // Node-clipboard mime (migration P0, §B9). Deliberately NOT an O3DE slice/prefab mime:
    // the payload is the engine's own serialization (rbfx Node::SaveXML bytes), and other O3DE
    // tooling must not mistake it for an entity prefab.
    const QString k_nodeClipboardMimeType = QStringLiteral("application/x-crossengineditor-nodes");

    // qwindows retries OleGetClipboard/OleSetClipboard on the UI thread and
    // setMimeData has no error return. Check access before handing off to OLE.
    // Do not keep the clipboard open across the handoff or clear its contents.
    bool CanAccessClipboard(QStatusBar* status)
    {
#ifdef Q_OS_WIN
        if (!OpenClipboard(nullptr))
        {
            const auto error = GetLastError();
            status->showMessage(QObject::tr("Cannot open the Windows clipboard (error %1). Try again.").arg(error), 5000);
            return false;
        }
        CloseClipboard();
#else
        Q_UNUSED(status);
#endif
        return true;
    }

    // Toast bus id for this window's notification host (editor_polish.md P2).
    constexpr AZ::u32 k_toastBusId = AZ_CRC_CE("CEE::ToastNotifications");

    constexpr int k_maxRecentFiles = 10;

    static QString RecentGroup()
    {
        auto& mirror = AZ::Interface<CrossEngineEditor::IEngineBackend>::Get()->GetEntityMirror();
        return mirror.UsesEditorPrefab() ? QStringLiteral("Recent") :
            QStringLiteral("Recent/") + QString::fromUtf8(mirror.GetSceneFileFilter() ? mirror.GetSceneFileFilter() : "LaunchOnly");
    }

    //! Stable dock names (the ADS lookup keys; the ViewPane registry entries reuse them).
    constexpr const char* k_dockOutliner = "OutlinerDock";
    constexpr const char* k_dockInspector = "InspectorDock";
    constexpr const char* k_dockAssetBrowser = "AssetBrowserDock";
    constexpr const char* k_dockConsole = "ConsoleDock";
    constexpr const char* k_dockMaterialInspector = "MaterialInspectorDock";
    constexpr const char* k_dockMaterialPreview = "MaterialPreviewDock";

    void CreateMaterialFile(QWidget* parent, const QString& directory = {})
    {
        const auto type = CrossEngineEditor::CeeMaterialDocument::BuildDocumentTypeInfo();
        const auto ext = QString::fromUtf8(type.GetDefaultExtensionToSave().c_str());
        const auto title = QObject::tr("New material");
        if (ext.isEmpty())
        {
            QMessageBox::warning(parent, title, QObject::tr("This backend has no material type."));
            return;
        }
        const auto name = QStringLiteral("Material.%1").arg(ext);
        const auto path = QFileDialog::getSaveFileName(parent, title,
            directory.isEmpty() ? name : QDir(directory).filePath(name), QObject::tr("Material (*.%1)").arg(ext));
        if (path.isEmpty())
        {
            return;
        }
        if (QFileInfo::exists(path) || !path.endsWith(QStringLiteral(".") + ext))
        {
            QMessageBox::warning(parent, title, QObject::tr("Choose an unused file name ending in .%1.").arg(ext));
            return;
        }
        AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Broadcast(
            &AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Events::CreateDocumentFromFilePath,
            AZStd::string{}, AZStd::string(path.toUtf8().constData()));
    }
} // namespace

namespace CrossEngineEditor
{
    // Material document type id for the document system (material_migration.md §6.3).
    // NOTE: The canonical definition lives in CrossEngineEditorApplication.h as k_ceeMaterialToolId.

    EditorMainWindow::EditorMainWindow(EntityMirrorBridge* mirrorBridge, QWidget* parent)
        : AzQtComponents::DockMainWindow(parent)
        , m_mirrorBridge(mirrorBridge)
    {
        setWindowTitle(QStringLiteral("Cross-Engine Editor"));
        setObjectName(QStringLiteral("MainWindow"));
        auto editorFont = font();
        editorFont.setStyleStrategy(QFont::NoSubpixelAntialias);
        setFont(editorFont);
        resize(1600, 900);

        // Qt-Advanced-Docking-System. The manager registers itself as the central widget of
        // this QMainWindow, so it must be created before any dock panels are added. It owns
        // all CDockWidgets and provides saveState/restoreState for workspaces.
        ads::CDockManager::setConfigFlag(ads::CDockManager::OpaqueSplitterResize, true);
        ads::CDockManager::setConfigFlag(ads::CDockManager::XmlCompressionEnabled, false);
        ads::CDockManager::setConfigFlag(ads::CDockManager::FocusHighlighting, true);
        ads::CDockManager::setConfigFlag(ads::CDockManager::ActiveTabHasCloseButton, false);
        ads::CDockManager::setAutoHideConfigFlags(ads::CDockManager::DefaultAutoHideConfig);
        m_dockManager = new ads::CDockManager(this);
        m_dockManager->setColorSchemeMode(ads::CDockManager::ColorSchemeMode::Dark);
        QFile dockingStyle(QStringLiteral(":/CrossEngineEditor/CeeDocking.qss"));
        if (dockingStyle.open(QFile::ReadOnly))
        {
            m_dockManager->setStyleSheet(m_dockManager->styleSheet() + QString::fromUtf8(dockingStyle.readAll()));
        }

        // Preferences first: the autosave timer / helper visibility / default gizmo style all
        // read from it during panel construction (P2 / D9: persistence before UI).
        m_preferences = AZStd::make_unique<CeePreferences>();
        m_preferences->Load();
        AzToolsFramework::SetHelpersVisible(m_preferences->m_showViewportHelpers);

        // ADS saves geometry on the floating container itself. Keep it a
        // top-level window instead of reparenting it into a second frame.
        connect(m_dockManager, &ads::CDockManager::floatingWidgetCreated, this, [](ads::CFloatingDockContainer* window)
        {
            window->setProperty("HasNoWindowDecorations", true);
        });
        m_paneRegistry.SetManager(m_dockManager);
    }

    void EditorMainWindow::InitializePanels()
    {
        m_paneRegistry.CreateDefaultDocks();
        m_layout = AZStd::make_unique<PaneLayout>(*m_dockManager, m_paneRegistry);
        RestoreSessionLayout();

        // Connect to document notifications so the inspector knows which document is active.
        AtomToolsFramework::AtomToolsDocumentNotificationBus::Handler::BusConnect(
            CrossEngineEditor::k_ceeMaterialToolId);
        BuildStatusBar();

        // Toast host (P2): floats over this window; repositioned on show/resize.
        m_toastView = new AzToolsFramework::ToastNotificationsView(this, k_toastBusId);
        m_toastView->setObjectName(QStringLiteral("CeeToastView"));

        // Autosave (P2): periodic save of the engine scene while dirty.
        m_autosaveTimer = new QTimer(this);
        m_autosaveTimer->setObjectName(QStringLiteral("SceneAutosave"));
        connect(m_autosaveTimer, &QTimer::timeout, this, &EditorMainWindow::OnAutosaveTimeout);
        ApplyAutosaveSettings();

        // Engine edits (property writes, gizmo drags) arrive through the mirror bridge; let it
        // mark the scene dirty here (P2 dirty tracking).
        if (m_mirrorBridge)
        {
            m_mirrorBridge->SetHistoryCallback([this](bool changed)
            {
                changed ? MarkSceneDirty() : ClearSceneDirty();
                RefreshHistoryActions();
            });
            m_mirrorBridge->SetRefreshCallback([this] { RefreshFromEngineKeepingState(); });
            m_mirrorBridge->SetDirtyCallback([this]
            {
                MarkSceneDirty();
                RefreshHistoryActions();
            });
        }
    }

    EditorMainWindow::~EditorMainWindow()
    {
        m_historyReady = false;
        disconnect(m_textChanged);
        disconnect(m_textDestroyed);
        AtomToolsFramework::AtomToolsDocumentNotificationBus::Handler::BusDisconnect();

        // The mirror bridge (application-owned) OUTLIVES this window; drop the dirty callback
        // it holds into us before the window memory goes away (teardown-time mirror events
        // would otherwise call a dead window - review round 1, R3).
        if (m_mirrorBridge)
        {
            m_mirrorBridge->SetHistoryCallback({});
            m_mirrorBridge->SetRefreshCallback({});
            m_mirrorBridge->SetDirtyCallback({});
        }
    }

    // ------------------------------------------------------------------ panels

    void EditorMainWindow::RegisterBuiltInPanes(CeeAssetBrowserService& assets)
    {
        // ViewPane registry (editor_polish.md P1-14 / D6): every tool panel registers name (the
        // ADS restore key), category and factory here; Tools-menu actions and View toggles
        // enumerate from it. The viewport stays the central dock, so it is not a pane.
        m_paneRegistry.RegisterPane({ QString::fromLatin1(k_dockOutliner), QStringLiteral("Entity Outliner"),
                                      QStringLiteral("Core"), Qt::LeftDockWidgetArea, 100,
                                      [this]
                                      {
                                          return new AzToolsFramework::EntityOutlinerWidget(this);
                                      } });
        AzToolsFramework::AssetBrowser::SourceFileCreatorDetails materialCreator;
        if (!CeeMaterialDocument::BuildDocumentTypeInfo().GetDefaultExtensionToSave().empty())
        {
            materialCreator = { "cee.material", "Material", QIcon(":/stylesheet/img/UI20/add-16.svg"),
                [host = QPointer<EditorMainWindow>(this)](const AZStd::string& path, const AZ::Uuid&)
                {
                    const QFileInfo selected(QString::fromUtf8(path.c_str()));
                    if (host && selected.exists())
                    {
                        CreateMaterialFile(host, selected.isDir() ? selected.absoluteFilePath() : selected.absolutePath());
                    }
                } };
        }
        AzAssetBrowserWindow::createListenerForShowAssetEditorEvent(this, &materialCreator);
        AzToolsFramework::ViewPaneOptions browserOptions;
        browserOptions.canHaveMultipleInstances = true;
        m_paneRegistry.RegisterPane({ QString::fromLatin1(k_dockAssetBrowser), QStringLiteral("Asset Browser"),
            QStringLiteral("Core"), Qt::BottomDockWidgetArea, 400,
            [this, &assets]
            {
                auto* browser = new AzAssetBrowserWindow(this);
                connect(browser, &AzAssetBrowserWindow::RefreshAssets, browser, [&assets] { assets.Refresh(); });
                connect(browser, &AzAssetBrowserWindow::OpenAnotherBrowser, this, [this]
                {
                    // Match AzAssetBrowserMultiWindow's slots 1..9, reusing closed instances first.
                    const auto name = QString::fromLatin1(k_dockAssetBrowser);
                    for (int id = 1; id < 10; ++id)
                    {
                        const QString instance = id == 1 ? QString{} : QString::number(id);
                        const auto* dock = m_paneRegistry.Dock(name, instance);
                        if (!dock || dock->isClosed())
                        {
                            m_paneRegistry.Open(name, instance);
                            break;
                        }
                    }
                });
                connect(browser, &AzAssetBrowserWindow::OpenFile, this, [this](const QString& path)
                {
                    const QFileInfo file(path);
                    const auto extension = file.suffix().toLower();
                    if (extension == "mdl" || extension == "xml")
                    {
                        if (m_mirrorBridge)
                        {
                            m_mirrorBridge->SpawnAssetAtOrigin(path.toUtf8().constData());
                        }
                    }
                    else if (extension == "mat" || extension == "material" ||
                        ((extension == "tres" || extension == "res") &&
                            CeeMaterialDocument::BuildDocumentTypeInfo().IsSupportedExtensionToOpen(path.toUtf8().constData())))
                    {
                        AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Broadcast(
                            &AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Events::OpenDocument,
                            AZStd::string(path.toUtf8().constData()));
                    }
                    else if (extension != "ani" && file.isFile())
                    {
                        QDesktopServices::openUrl(QUrl::fromLocalFile(file.absoluteFilePath()));
                    }
                });
                return browser;
            }, true, {}, false, browserOptions });
        m_paneRegistry.RegisterPane({ QString::fromLatin1(k_dockConsole), QStringLiteral("Console"),
                                      QStringLiteral("Core"), Qt::BottomDockWidgetArea, 500,
                                      CreateEditorConsole, true, QString::fromLatin1(k_dockAssetBrowser) });
        // Match Sandbox's absolute right corner. ADS appends the outer split
        // last, so Inspector spans both the viewport and the bottom tabs.
        AzToolsFramework::ViewPaneOptions inspectorOptions;
        inspectorOptions.canHaveMultipleInstances = true;
        m_paneRegistry.RegisterPane({ QString::fromLatin1(k_dockInspector), QStringLiteral("Inspector"),
                                      QStringLiteral("Core"), Qt::RightDockWidgetArea, 200,
                                      [this]
                                      {
                                          return new AzToolsFramework::EntityPropertyEditor(this);
                                      }, true, {}, false, inspectorOptions, true });
        m_paneRegistry.RegisterPane({ "ConsoleVariablesDock", tr("Console Variables"), "Core", Qt::BottomDockWidgetArea,
            505, CreateConsoleVariables, false, QString::fromLatin1(k_dockConsole) });
        m_paneRegistry.RegisterPane({ "ErrorReportDock", tr("Error Report"), "Core", Qt::BottomDockWidgetArea, 510,
            [this] { return CreateErrorReport(DockContent(k_dockConsole)); }, false, QString::fromLatin1(k_dockConsole) });

        m_paneRegistry.RegisterPane({ "SettingsManagerDock", tr("Editor Settings Manager"), "Core",
            Qt::RightDockWidgetArea, 520, [this]() -> QWidget*
            {
                auto* host = new QWidget;
                auto* layout = new QVBoxLayout(host);
                auto* info = new QLabel(tr("Transfer the editor autosave interval, autosave switch, viewport helpers and gizmo style. "
                                          "Project settings and shortcut bindings are excluded."), host);
                info->setWordWrap(true);
                layout->addWidget(info);
                auto* importButton = new QPushButton(tr("Import settings…"), host);
                auto* exportButton = new QPushButton(tr("Export settings…"), host);
                layout->addWidget(importButton);
                layout->addWidget(exportButton);
                auto* message = new QLabel(host);
                message->setWordWrap(true);
                message->setTextFormat(Qt::PlainText);
                layout->addWidget(message);
                layout->addStretch();
                const QString filter = tr("Editor preferences (*.setreg *.json)");
                connect(exportButton, &QPushButton::clicked, host, [this, host, message, filter]
                {
                    const auto file = QFileDialog::getSaveFileName(host, tr("Export preferences"), "cee_preferences.setreg", filter);
                    if (!file.isEmpty())
                    {
                        message->setText(m_preferences->Export(file) ? tr("Saved %1").arg(file) : tr("Could not write %1").arg(file));
                    }
                });
                connect(importButton, &QPushButton::clicked, host, [this, host, message, filter]
                {
                    const auto file = QFileDialog::getOpenFileName(host, tr("Import preferences"), {}, filter);
                    if (file.isEmpty())
                    {
                        return;
                    }
                    auto draft = *m_preferences;
                    if (!draft.Import(file) || !draft.Save())
                    {
                        message->setText(tr("Could not read or save these settings. Current settings were kept."));
                        return;
                    }
                    *m_preferences = draft;
                    ApplyAutosaveSettings();
                    AzToolsFramework::SetHelpersVisible(draft.m_showViewportHelpers);
                    message->setText(tr("Imported %1. The default gizmo style applies on the next launch.").arg(file));
                });
                return host;
            }, false, QString::fromLatin1(k_dockInspector) });

        // Material Inspector dock (material_migration.md §6.5).
        auto materialInspectorFactory = [this] -> QWidget*
        {
            auto* host = new QWidget();
            auto* layout = new QVBoxLayout(host);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(0);

            // Toolbar with Save/Close/DocumentSelected signals (material_migration.md §6.5).
            auto* toolbar = new CeeMaterialToolbar(host);
            layout->addWidget(toolbar);

            // Instantiate the real property inspector (material_migration.md §6.5).
            // Use CRC of the tool id string to match the document system's registration.
            auto* inspector = new CeeMaterialDocumentInspector(
                CrossEngineEditor::k_ceeMaterialToolId, host);
            m_materialInspector = inspector;
            layout->addWidget(inspector);

            // Connect toolbar Save/Close/DocumentSelected to the document system.
            connect(toolbar, &CeeMaterialToolbar::SaveRequested, this, [this]()
            {
                if (m_materialInspector)
                {
                    AZ::Uuid docId = m_materialInspector->GetDocumentId();
                    AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Broadcast(
                        &AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Events::SaveDocument, docId);
                }
            });

            connect(toolbar, &CeeMaterialToolbar::CloseRequested, this, [this]()
            {
                if (m_materialInspector)
                {
                    AZ::Uuid docId = m_materialInspector->GetDocumentId();
                    AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Broadcast(
                        &AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Events::CloseDocument, docId);
                }
            });

            connect(toolbar, &CeeMaterialToolbar::DocumentSelected, this, [](const AZStd::string& path)
            {
                if (!path.empty())
                {
                    AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Broadcast(
                        &AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Events::OpenDocument, path);
                }
            });

            auto editHistory = [this, host](bool redo)
            {
                SetEditTarget(host);
                EditHistory(redo);
            };
            connect(toolbar, &CeeMaterialToolbar::UndoRequested, this, [editHistory] { editHistory(false); });
            connect(toolbar, &CeeMaterialToolbar::RedoRequested, this, [editHistory] { editHistory(true); });

            // Store toolbar pointer so OnDocumentOpened/OnDocumentCleared can refresh it.
            m_materialToolbar = toolbar;

            connect(toolbar, &CeeMaterialToolbar::OpenDocumentRequested, this, [this]()
            {
                const auto type = CeeMaterialDocument::BuildDocumentTypeInfo();
                QStringList patterns;
                for (const auto& extension : type.m_supportedExtensionsToOpen)
                {
                    patterns.push_back(QStringLiteral("*.") + QString::fromUtf8(extension.second.c_str()));
                }
                if (patterns.isEmpty())
                {
                    QMessageBox::warning(this, tr("Open material"), tr("This backend has no material type."));
                    return;
                }
                const QString path = QFileDialog::getOpenFileName(this, tr("Open material"), {},
                    tr("Material (%1)").arg(patterns.join(' ')));
                if (!path.isEmpty())
                {
                    AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Broadcast(
                        &AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Events::OpenDocument,
                        AZStd::string(path.toUtf8().constData()));
                }
            });

            connect(toolbar, &CeeMaterialToolbar::NewDocumentRequested, this, [this]()
            {
                CreateMaterialFile(this);
            });

            return host;
        };

        // Material Preview dock (material_migration.md §6.4).
        auto materialPreviewFactory = [this] -> QWidget*
        {
            m_materialPreviewPanel = new CeeMaterialPreviewPanel(this);
            return m_materialPreviewPanel;
        };

        m_paneRegistry.RegisterPane({ QString::fromLatin1(k_dockMaterialInspector),
                                      QStringLiteral("Material Inspector"),
                                      QStringLiteral("Material"), Qt::RightDockWidgetArea, 600,
                                      materialInspectorFactory, false, QString::fromLatin1(k_dockInspector) });
        m_paneRegistry.RegisterPane({ QString::fromLatin1(k_dockMaterialPreview),
                                      QStringLiteral("Material Preview"),
                                      QStringLiteral("Material"), Qt::LeftDockWidgetArea, 610,
                                      materialPreviewFactory, false, QStringLiteral("ViewportDock") });
    }

    void EditorMainWindow::InitializeViewport(CeeAssetBrowserService& assets)
    {
        m_assets = &assets;
        RegisterBuiltInPanes(assets);
        RegisterAssetEditor(m_paneRegistry);
        // The stock window dereferences the settings on construction. Check the
        // provider before publishing its factory. Its original showInMenu is false.
        AzToolsFramework::GlobalPaintBrushSettings* brush = nullptr;
        AzToolsFramework::GlobalPaintBrushSettingsRequestBus::BroadcastResult(brush,
            &AzToolsFramework::GlobalPaintBrushSettingsRequests::GetSettingsPointerForPropertyEditor);
        if (brush)
        {
            AzToolsFramework::RegisterPaintBrushSettingsWindow();
        }
        AzToolsFramework::ViewPaneOptions python;
        python.canHaveMultipleInstances = true;
        m_paneRegistry.RegisterExtension(SCRIPT_TERM_WINDOW_NAME, "Other", python, [](QWidget* parent)
        {
            auto* terminal = new AzToolsFramework::CScriptTermDialog(parent);
            if (!AzToolsFramework::EditorPythonRunnerRequestBus::HasHandlers())
            {
                if (auto* input = terminal->findChild<QLineEdit*>("SCRIPT_INPUT"))
                {
                    input->setEnabled(false);
                    input->setPlaceholderText(tr("Python execution requires an editor script runner."));
                    input->setToolTip(input->placeholderText());
                }
            }
            return terminal;
        });
        AzToolsFramework::EditorEventsBus::Broadcast(&AzToolsFramework::EditorEvents::NotifyRegisterViews);

        // Engine-agnostic viewport surface (Plan §B2). Since P1-18 the gizmo controls live in a
        // header bar strip attached to the viewport instead of a main-window toolbar.
        auto* viewport = new EditorViewportWidget(k_viewportId, m_mirrorBridge, this);
        m_viewport = viewport;
        // Shortcut upstream bridge (editor_polish.md P0-2): the viewport is a bare QWindow, so
        // while it has focus no registered shortcut fires; key presses are re-dispatched here.
        viewport->SetShortcutBridgeTarget(this);
        IEngineBackend* backend = AZ::Interface<IEngineBackend>::Get();
        if (backend)
        {
            viewport->SetSceneRenderer(&backend->GetSceneRenderer());
        }

        // Viewport header bar + surface stacked vertically in the central dock.
        auto* viewportColumn = new QWidget(this);
        auto* viewportLayout = new QVBoxLayout(viewportColumn);
        viewportLayout->setContentsMargins(0, 0, 0, 0);
        viewportLayout->setSpacing(0);
        viewportLayout->addWidget(BuildViewportHeaderBar());
        viewportLayout->addWidget(viewport);

        // The viewport is the non-closable central anchor dock; tool panels dock around it.
        auto* viewportDock = new ads::CDockWidget(m_dockManager, QStringLiteral("Viewport"), this);
        viewportDock->setObjectName(QStringLiteral("ViewportDock"));
        viewportDock->setWidget(viewportColumn);
        m_dockManager->setCentralWidget(viewportDock);
        AzToolsFramework::EditorEventsBus::Broadcast(&AzToolsFramework::EditorEvents::NotifyCentralWidgetInitialized);
    }

    QWidget* EditorMainWindow::BuildViewportHeaderBar()
    {
        // Gizmo control cluster (editor_polish.md P1-18 / S1, replacing the main-window
        // Transform toolbar): a toolbar strip that is a SIBLING of the render surface (never an
        // overlay on it), so the native-surface constraints of Plan §B8 B3 cannot bite and the
        // engine input never competes with a transparent widget. Hot-keys follow the industry
        // standard Q/W/E/R (Move/Rotate/Scale) + Q=Select and T=Combined; 1/2/3/4 alternates.
        auto* bar = new QToolBar(QStringLiteral("Viewport Header"), this);
        bar->setObjectName(QStringLiteral("ViewportHeaderBar"));
        bar->setMovable(false);
        bar->setFloatable(false);
        bar->setFixedHeight(39);
        bar->setToolButtonStyle(Qt::ToolButtonIconOnly);
        auto* camera = new QToolButton(bar);
        camera->setText(tr("Perspective"));
        camera->setObjectName("ViewportCameraMenu");
        camera->setPopupMode(QToolButton::InstantPopup);
        camera->setMenu(new QMenu(camera));
        bar->addWidget(camera);
        bar->addSeparator();

        auto addModeAction = [this, bar](
                                  const QString& text, const char* iconPath, const QString& primaryKey,
                                  const QString& altKey, void (EditorMainWindow::*slot)())
        {
            QAction* action = bar->addAction(text);
            action->setCheckable(true);
            if (iconPath != nullptr)
            {
                action->setIcon(QIcon(QString::fromUtf8(iconPath)));
            }
            // Primary industry-standard key plus the legacy numeric key as an alternate.
            action->setShortcuts(QList<QKeySequence>{ QKeySequence(primaryKey), QKeySequence(altKey) });
            // Same context as the Edit actions (O3DE ActionManager alignment), and the action
            // is registered with THIS window so the ActionContextWidgetWatcher matches it while
            // the viewport QWindow has focus (the bridge re-dispatches the key here, P0-2).
            action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
            addAction(action);
            connect(action, &QAction::triggered, this, slot);
            return action;
        };

        auto* group = new QActionGroup(this);
        group->setExclusive(true);
        QAction* select = addModeAction(
            QStringLiteral("Select"), ":/stylesheet/img/UI20/toolbar/Select.svg", QStringLiteral("Q"), QString(),
            &EditorMainWindow::OnTransformModeSelect);
        QAction* move = addModeAction(
            QStringLiteral("Move"), ":/stylesheet/img/UI20/toolbar/Move.svg", QStringLiteral("W"), QStringLiteral("1"),
            &EditorMainWindow::OnTransformModeMove);
        QAction* rotate = addModeAction(
            QStringLiteral("Rotate"), ":/stylesheet/img/UI20/toolbar/Rotate.svg", QStringLiteral("E"), QStringLiteral("2"),
            &EditorMainWindow::OnTransformModeRotate);
        QAction* scale = addModeAction(
            QStringLiteral("Scale"), ":/stylesheet/img/UI20/toolbar/Scale.svg", QStringLiteral("R"), QStringLiteral("3"),
            &EditorMainWindow::OnTransformModeScale);
        // Combined is a CEE-only mode with no stock icon - text alone.
        QAction* combined = addModeAction(
            QStringLiteral("Combined"), nullptr, QStringLiteral("T"), QStringLiteral("4"),
            &EditorMainWindow::OnTransformModeCombined);
        combined->setObjectName("GizmoCombined");
        group->addAction(select);
        group->addAction(move);
        group->addAction(rotate);
        group->addAction(scale);
        group->addAction(combined);
        select->setChecked(true); // default mode is Select (industry norm: don't grab a gizmo on entry).

        bar->addSeparator();

        // No stacked pages here. The two buttons select the active gizmo style.
        auto* styleSwitch = new AzQtComponents::SegmentBar(Qt::Horizontal, bar);
        styleSwitch->setObjectName(QStringLiteral("GizmoStyleSwitch"));
        styleSwitch->setFixedWidth(166);
        styleSwitch->addTab(QStringLiteral("Blender"));
        styleSwitch->addTab(QStringLiteral("Unreal"));
        styleSwitch->setCurrentIndex(
            m_preferences ? static_cast<int>(m_preferences->m_defaultGizmoStyle) : 0);
        connect(styleSwitch, &AzQtComponents::SegmentBar::currentChanged, this, [](int index)
        {
            GizmoControlRequestBus::Broadcast(
                &GizmoControlRequests::SetGizmoStyle, index == 1 ? GizmoStyle::Unreal : GizmoStyle::Blender);
        });
        bar->addWidget(styleSwitch);

        bar->addSeparator();

        // Coordinate space switcher (World / Local, Plan §B5). World = axis-aligned handles;
        // Local aligns them to the entity's orientation.
        auto* spaceGroup = new QActionGroup(this);
        spaceGroup->setExclusive(true);
        auto addSpaceAction = [this, bar, spaceGroup](const QString& text, const char* iconPath, GizmoSpace space)
        {
            QAction* action = bar->addAction(text);
            action->setCheckable(true);
            action->setIcon(QIcon(QString::fromUtf8(iconPath)));
            connect(action, &QAction::triggered, this, [space]()
            {
                GizmoControlRequestBus::Broadcast(&GizmoControlRequests::SetGizmoSpace, space);
            });
            spaceGroup->addAction(action);
            return action;
        };
        QAction* worldSpace = addSpaceAction(QStringLiteral("World"), ":/stylesheet/img/UI20/toolbar/World.svg", GizmoSpace::World);
        addSpaceAction(QStringLiteral("Local"), ":/stylesheet/img/UI20/toolbar/Local.svg", GizmoSpace::Local);
        worldSpace->setChecked(true); // default space is World.

        bar->addSeparator();

        auto* speed = new QDoubleSpinBox(bar);
        speed->setObjectName("ViewportSpeed");
        speed->setFixedWidth(112);
        speed->setToolTip(tr("Camera movement speed in units per second"));
        speed->setPrefix(tr("Speed "));
        speed->setRange(0.01, 10000);
        speed->setSingleStep(0.5);
        speed->setKeyboardTracking(false);
        connect(speed, &QDoubleSpinBox::valueChanged, this, [this](double value)
        {
            m_viewport->SetCameraSpeed(static_cast<float>(value));
            QSettings().setValue("Viewport/CameraSpeed", value);
        });
        speed->setValue(QSettings().value("Viewport/CameraSpeed", 5.0).toDouble());
        bar->addWidget(speed);

        // The shared snap actions are registered after viewport initialization.
        return bar;
    }

    void EditorMainWindow::BuildStatusBar()
    {
        // Show only information available from the host and the active backend.
        QStatusBar* status = statusBar();
        status->setObjectName(QStringLiteral("CeeStatusBar"));
        status->setFixedHeight(29);
        m_statusProject = new AzQtComponents::ElidingLabel(status);
        m_statusProject->setObjectName("ProjectPath");
        m_statusProject->setElideMode(Qt::ElideMiddle);
        m_statusProject->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        m_statusProject->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_statusBackend = new QLabel(QStringLiteral("-"), status);
        m_statusBackend->setObjectName("ActiveBackend");
        m_statusSelection = new QLabel(status);
        m_statusSelection->setObjectName("SceneSelectionCount");
        UpdateSelectionStatus();
        status->addWidget(m_statusProject, 1);
        status->addPermanentWidget(m_statusSelection);
        status->addPermanentWidget(m_statusBackend);
    }

    void EditorMainWindow::OpenViewPane(const QString& paneName)
    {
        m_paneRegistry.Open(paneName);
    }

    void EditorMainWindow::ShowAssetBrowser()
    {
        OpenViewPane(QString::fromLatin1(k_dockAssetBrowser));
    }

    bool EditorMainWindow::IsPanelOpen(const QString& dockName) const
    {
        auto* dock = m_paneRegistry.Dock(dockName);
        return dock && !dock->isClosed();
    }

    void EditorMainWindow::SetPanelOpen(const QString& dockName, bool open)
    {
        if (open)
        {
            OpenViewPane(dockName);
        }
        else
        {
            m_paneRegistry.Close(dockName);
        }
    }

    QWidget* EditorMainWindow::DockContent(const QString& dockName) const
    {
        auto* dock = m_paneRegistry.Dock(dockName);
        return dock ? dock->widget() : nullptr;
    }

    // ------------------------------------------------------- entity operations

    bool EditorMainWindow::CanRenameEntity(AZ::EntityId id) const
    {
        auto* backend = AZ::Interface<IEngineBackend>::Get();
        return backend && id.IsValid() && m_mirrorBridge && !HasPendingCreate() &&
            backend->GetEntityMirror().CanRenameObject() && m_mirrorBridge->Key(id).has_value();
    }

    bool EditorMainWindow::CanCreateEntity() const
    {
        auto* backend = AZ::Interface<IEngineBackend>::Get();
        return backend && m_mirrorBridge && !HasPendingCreate() && backend->GetEntityMirror().CanCreateObject();
    }

    bool EditorMainWindow::HasPendingCreate() const
    {
        return m_mirrorBridge && m_mirrorBridge->HasPendingCreate();
    }

    void EditorMainWindow::RetryPendingCreate()
    {
        if (HasPendingCreate() && !m_mirrorBridge->RetryPendingCreate())
        {
            statusBar()->showMessage(tr("The new native object is still missing from the mirror."), 5000);
        }
    }

    AZ::EntityId EditorMainWindow::CreateUnderSelection(const AZStd::string& type)
    {
        const auto parent = m_mirrorBridge ? m_mirrorBridge->FirstSelectedMirrorId() : AZ::EntityId{};
        return CreateEngineEntity(parent, AZ::Vector3::CreateZero(), type);
    }

    AZ::EntityId EditorMainWindow::CreateEngineEntity(AZ::EntityId parent, const AZ::Vector3& local, const AZStd::string& type)
    {
        if (!m_mirrorBridge)
        {
            return AZ::EntityId{};
        }
        ObjectSpec spec;
        spec.m_typeId = type;
        spec.m_transform = AZ::Transform::CreateTranslation(local);
        statusBar()->clearMessage();
        const auto result = m_mirrorBridge->Create(AZStd::move(spec), parent);
        if (result.m_status != CreateStatus::Created)
        {
            statusBar()->showMessage(QString::fromUtf8(result.m_error.c_str()), 5000);
        }
        return result.m_entity;
    }

    void EditorMainWindow::DeleteSelection()
    {
        RemoveSelectedSubtrees(false);
    }

    void EditorMainWindow::RemoveSelectedSubtrees(bool cut)
    {
        auto* backend = AZ::Interface<IEngineBackend>::Get();
        if (!backend || !m_mirrorBridge || HasPendingCreate())
        {
            return;
        }
        AzToolsFramework::EntityIdList selection;
        AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
            selection, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
        const AzToolsFramework::EntityIdSet selected(selection.begin(), selection.end());
        AzToolsFramework::EntityIdList roots;
        for (auto id : selected)
        {
            if (!m_mirrorBridge->Key(id))
            {
                statusBar()->showMessage(tr("The selection contains an object outside the current scene."), 5000);
                return;
            }
            auto ancestor = id;
            do
            {
                AZ::EntityId parent;
                AZ::TransformBus::EventResult(parent, ancestor, &AZ::TransformBus::Events::GetParentId);
                ancestor = parent;
            } while (ancestor.IsValid() && !selected.contains(ancestor));
            if (!ancestor.IsValid())
            {
                roots.push_back(id);
            }
        }
        m_mirrorBridge->BeforeEdit(cut ? "Cut" : "Delete");
        int removed = 0;
        for (auto id : roots)
        {
            if (backend->GetEntityMirror().DestroyObject(id) == EditResult::Changed)
            {
                ++removed;
            }
        }
        if (removed)
        {
            RefreshFromEngineKeepingState();
        }
        m_mirrorBridge->CommitEdit(removed != 0);
        qInfo("Scene %s removed=%d requested=%zu", cut ? "cut" : "delete", removed, roots.size());
        if (removed != static_cast<int>(roots.size()))
        {
            statusBar()->showMessage(tr("Deleted %1 of %2 selected subtrees.").arg(removed).arg(roots.size()), 5000);
        }
        else if (removed)
        {
            statusBar()->showMessage((cut ? tr("Cut %1 selected subtree(s).") : tr("Deleted %1 selected subtree(s)."))
                .arg(removed), 5000);
        }
    }

    void EditorMainWindow::CutSelection()
    {
        // Cut = copy to the node clipboard, then the normal delete flow (engine nodes destroyed
        // first, editor-side removal, re-mirror).
        // The current node clipboard serializes a single subtree. Never remove
        // additional selected nodes which are absent from the clipboard.
        AzToolsFramework::EntityIdList selection;
        AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
            selection, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
        if (selection.size() != 1 || !CopySelection())
        {
            return;
        }
        // Clipboard notifications may run synchronously. Never delete a
        // different selection if a listener changed it while copying.
        AzToolsFramework::EntityIdList current;
        AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
            current, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
        if (current == selection)
        {
            RemoveSelectedSubtrees(true);
        }
    }

    bool EditorMainWindow::CopySelection()
    {
        IEngineBackend* backend = AZ::Interface<IEngineBackend>::Get();
        if (!backend)
        {
            return false;
        }

        AzToolsFramework::EntityIdList selection;
        AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
            selection, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
        AZStd::vector<AZStd::string> args;
        args.reserve(selection.size());
        for (const AZ::EntityId id : selection)
        {
            args.push_back(id.ToString());
        }
        AZStd::vector<AZ::u8> bytes;
        if (!backend->InvokeCustom("SerializeNodes", args, bytes) || bytes.empty())
        {
            return false;
        }

        if (!CanAccessClipboard(statusBar()))
        {
            return false;
        }
        auto* mime = new QMimeData;
        mime->setData(
            k_nodeClipboardMimeType,
            QByteArray(reinterpret_cast<const char*>(bytes.data()), static_cast<int>(bytes.size())));
        auto* clipboard = QGuiApplication::clipboard();
#ifdef Q_OS_WIN
        const auto sequence = GetClipboardSequenceNumber();
#endif
        clipboard->setMimeData(mime);
        // A locked clipboard can still contain identical bytes from a previous
        // copy. Never let Cut delete a subtree on that basis.
#ifdef Q_OS_WIN
        if (sequence == GetClipboardSequenceNumber() || !clipboard->ownsClipboard())
        {
            statusBar()->showMessage(tr("Could not update the Windows clipboard. Please try again."), 5000);
            return false;
        }
#endif
        const auto* stored = clipboard->mimeData();
        const bool copied = stored && stored->data(k_nodeClipboardMimeType) ==
            QByteArrayView(reinterpret_cast<const char*>(bytes.data()), static_cast<qsizetype>(bytes.size()));
        if (copied)
        {
            // Windows can deliver the clipboard notification after the next shortcut.
            if (auto* manager = AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get())
            {
                manager->UpdateAction("cee.action.entity.paste");
            }
        }
        return copied;
    }

    bool EditorMainWindow::HasNodeClipboard()
    {
#ifdef Q_OS_WIN
        // Called for every selection update. Asking OLE for the whole data
        // object stalls the GUI thread when another application holds it open.
        static const UINT format = RegisterClipboardFormatW(reinterpret_cast<LPCWSTR>(k_nodeClipboardMimeType.utf16()));
        return format && IsClipboardFormatAvailable(format);
#else
        const QMimeData* mime = QGuiApplication::clipboard()->mimeData();
        return mime && mime->hasFormat(k_nodeClipboardMimeType);
#endif
    }

    void EditorMainWindow::PasteSelection()
    {
        if (HasPendingCreate() || !HasNodeClipboard() || !CanAccessClipboard(statusBar()))
        {
            return;
        }
        IEngineBackend* backend = AZ::Interface<IEngineBackend>::Get();
        if (!backend)
        {
            return;
        }

        const QMimeData* mime = QGuiApplication::clipboard()->mimeData();
        if (!mime || !mime->hasFormat(k_nodeClipboardMimeType))
        {
            return;
        }

        const QByteArray raw = mime->data(k_nodeClipboardMimeType);
        if (raw.isEmpty())
        {
            return;
        }
        AZStd::vector<AZ::u8> bytes(raw.cbegin(), raw.cend());

        // v1: paste under the first selected mirror entity, else the scene root (PasteNodes
        // treats an empty parent-id string as the root and bypasses ResolveNode warnings).
        const AZ::EntityId parent = m_mirrorBridge ? m_mirrorBridge->FirstSelectedMirrorId() : AZ::EntityId();
        if (!m_mirrorBridge || !m_mirrorBridge->PasteNodes(parent, bytes, "Paste nodes"))
        {
            statusBar()->showMessage(tr("This scene cannot accept the copied nodes."), 5000);
        }
    }

    void EditorMainWindow::DuplicateSelection()
    {
        if (HasPendingCreate())
        {
            return;
        }
        // Duplicate under the original parent without changing the clipboard.
        IEngineBackend* backend = AZ::Interface<IEngineBackend>::Get();
        if (!backend)
        {
            return;
        }

        AzToolsFramework::EntityIdList selection;
        AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
            selection, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
        AZStd::vector<AZStd::string> args;
        args.reserve(selection.size());
        for (const AZ::EntityId id : selection)
        {
            args.push_back(id.ToString());
        }
        AZStd::vector<AZ::u8> bytes;
        if (!backend->InvokeCustom("SerializeNodes", args, bytes) || bytes.empty())
        {
            return;
        }

        if (!m_mirrorBridge || selection.size() != 1)
        {
            return;
        }
        AZ::EntityId parent;
        AZ::TransformBus::EventResult(parent, selection.front(), &AZ::TransformBus::Events::GetParentId);
        if (!m_mirrorBridge->Key(parent))
        {
            parent = AZ::EntityId{};
        }
        if (!m_mirrorBridge->PasteNodes(parent, bytes, "Duplicate node"))
        {
            statusBar()->showMessage(tr("Could not duplicate the selected node."), 5000);
        }
    }

    void EditorMainWindow::FocusSelection()
    {
        // "Focus on selection" (editor_polish.md P0-3): the industry-standard F-key action.
        // Frame the camera on the union of the selection bounds so lights / cameras / empty
        // nodes (wireframe gizmos) frame just as meshes do.
        if (m_viewport)
        {
            m_viewport->FrameSelection();
        }
    }

    void EditorMainWindow::OpenPinnedInspector(const AzToolsFramework::EntityIdSet& entities)
    {
        if (entities.empty())
        {
            return;
        }
        int pinnedCount = 0;
        for (auto* existing : m_dockManager->dockWidgetsMap())
        {
            if (existing->property("ceePane").toString() == k_dockInspector && existing->widget() &&
                !existing->property("ceeInstance").toString().isEmpty())
            {
                ++pinnedCount;
            }
        }
        if (pinnedCount >= 4)
        {
            return;
        }
        AZ::Entity* entity = nullptr;
        for (const auto& id : entities)
        {
            if (!id.IsValid())
            {
                return;
            }
            AZ::ComponentApplicationBus::BroadcastResult(entity, &AZ::ComponentApplicationBus::Events::FindEntity, id);
            if (!entity)
            {
                qWarning("Cannot pin an unavailable entity.");
                return;
            }
        }
        const QString instance = QUuid::createUuid().toString(QUuid::WithoutBraces);
        auto* dock = m_paneRegistry.EnsureDock(k_dockInspector, instance);
        if (!dock)
        {
            return;
        }
        auto* editor = new AzToolsFramework::EntityPropertyEditor;
        dock->setWidget(editor);
        dock->setFeature(ads::CDockWidget::DockWidgetDeleteOnClose, true);
        editor->SetOverrideEntityIds(entities);
        if (entities.size() == 1)
        {
            dock->setWindowTitle(tr("%1 Inspector").arg(QString::fromUtf8(entity->GetName().c_str())));
            connect(editor, &AzToolsFramework::EntityPropertyEditor::SelectedEntityNameChanged, dock,
                [dock](const AZ::EntityId&, const AZStd::string& name)
                {
                    dock->setWindowTitle(tr("%1 Inspector").arg(QString::fromUtf8(name.c_str())));
                });
        }
        else
        {
            dock->setWindowTitle(tr("%1 Entities - Inspector").arg(entities.size()));
        }
        m_paneRegistry.Open(k_dockInspector, instance);
    }

    void EditorMainWindow::ClosePinnedInspector(AzToolsFramework::EntityPropertyEditor* editor)
    {
        for (auto* dock : m_dockManager->dockWidgetsMap())
        {
            if (editor && dock->widget() == editor && dock->property("ceePane").toString() == k_dockInspector &&
                !dock->property("ceeInstance").toString().isEmpty())
            {
                dock->closeDockWidget();
                return;
            }
        }
    }

    // ------------------------------------------------------- level workflow

    bool EditorMainWindow::ConfirmSceneReplacement()
    {
        if (!m_sceneDirty)
        {
            return true;
        }
        const auto answer = QMessageBox::question(this, tr("Unsaved scene"), tr("Save changes before replacing the scene?"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        return answer == QMessageBox::Discard || (answer == QMessageBox::Save && SaveLevel());
    }

    void EditorMainWindow::NewLevel()
    {
        auto& mirror = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
        if (!mirror.UsesEditorPrefab())
        {
            if (!mirror.GetSceneFileFilter())
            {
                QMessageBox::information(this, tr("New Level"), tr("This engine selects its scene at startup with --scene."));
                return;
            }
            if (ConfirmSceneReplacement() && mirror.OpenScene({}))
            {
                m_mirrorBridge->ResetDocument(true);
                RefreshFromEngineKeepingState();
                m_nativeSavePath.clear();
                SetSceneDocument({});
                MarkSceneDirty();
            }
            return;
        }
        if (!ConfirmSceneReplacement())
        {
            return;
        }
        // Single source of truth for level creation is the application's CreateNewLevel
        // (container Init + prefab focus; the menu path previously skipped both). The object
        // behind QCoreApplication::instance() is the one CrossEngineEditorApplication by
        // construction, so the cast cannot fail.
        if (auto* app = static_cast<CrossEngineEditorApplication*>(QCoreApplication::instance()); !app || !app->CreateNewLevel())
        {
            QMessageBox::warning(this, tr("New Level"), tr("Could not initialize a new level. Check the console for details."));
            return;
        }
        SetSceneDocument({}, QStringLiteral("NewLevel.prefab"));
        ClearSceneDirty();
    }

    void EditorMainWindow::OpenLevel()
    {
        auto& mirror = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
        if (!mirror.UsesEditorPrefab() && !mirror.GetSceneFileFilter())
        {
            QMessageBox::information(this, tr("Open Level"), tr("This engine selects its scene at startup with --scene."));
            return;
        }
        const auto filter = mirror.UsesEditorPrefab() ? QStringLiteral("Prefab (*.prefab)") :
            QString::fromUtf8(mirror.GetSceneFileFilter());
        const QString path = QFileDialog::getOpenFileName(this, tr("Open Level"), {}, filter);
        if (!path.isEmpty())
        {
            OpenRecentFile(path);
        }
    }

    bool EditorMainWindow::SaveLevel(bool saveAs)
    {
        auto& mirror = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
        if (!mirror.UsesEditorPrefab())
        {
            QString target = m_nativeSavePath;
            if (saveAs && !mirror.GetSceneFileFilter())
            {
                return false;
            }
            const bool firstSave = (saveAs || m_sceneDisplayName.isEmpty()) && mirror.GetSceneFileFilter();
            if (firstSave)
            {
                target = QFileDialog::getSaveFileName(this, tr("Save Level"), {}, QString::fromUtf8(mirror.GetSceneFileFilter()));
                if (target.isEmpty())
                {
                    return false;
                }
            }
            if (!mirror.SaveScene(target.toUtf8().constData()))
            {
                QMessageBox::warning(this, tr("Save Level"), tr("The engine could not save this scene. Your changes are still open."));
                return false;
            }
            if (firstSave)
            {
                m_nativeSavePath = target;
                SetSceneDocument(target);
                RecordRecentFile(target);
            }
            m_mirrorBridge->MarkSaved();
            ClearSceneDirty();
            return true;
        }

        // Themed save dialog (editor_polish.md P3): AzQtComponents::FileDialog adds invalid-
        // character validation over the stock QFileDialog.
        const QString path = !saveAs && !m_documentPath.isEmpty() ? m_documentPath : AzQtComponents::FileDialog::GetSaveFileName(
            this, tr("Save Level"), m_documentPath.isEmpty() ? QStringLiteral("NewLevel.prefab") : m_documentPath, QStringLiteral("Prefab (*.prefab)"));
        if (path.isEmpty())
        {
            return false;
        }

        if (!PrefabLevelIO::Save(path))
        {
            QMessageBox::warning(this, tr("Save Level"), tr("Could not save %1.").arg(path));
            return false;
        }
        RecordRecentFile(QDir::toNativeSeparators(path));
        SetSceneDocument(path);
        ClearSceneDirty();
        return true;
    }

    void EditorMainWindow::SetEditTarget(QWidget* widget)
    {
        if (!widget)
        {
            return;
        }
        // Menus, tool buttons and the command palette must not steal the previous edit target.
        for (auto* parent = widget; parent; parent = parent->parentWidget())
        {
            if (qobject_cast<QMenu*>(parent) || qobject_cast<QMenuBar*>(parent) ||
                qobject_cast<QToolBar*>(parent) || qobject_cast<QDialog*>(parent))
            {
                return;
            }
            if (parent == this)
            {
                break;
            }
        }
        const bool wasEditing = m_editTarget == EditTarget::Text;
        disconnect(m_textChanged);
        disconnect(m_textDestroyed);
        m_textTarget.clear();
        auto* line = qobject_cast<QLineEdit*>(widget);
        auto* plain = qobject_cast<QPlainTextEdit*>(widget);
        auto* rich = qobject_cast<QTextEdit*>(widget);
        if (line || plain || rich)
        {
            m_editTarget = EditTarget::Text;
            m_textTarget = widget;
            m_textDestroyed = connect(widget, &QObject::destroyed, this, &EditorMainWindow::RefreshHistoryActions);
            if (line)
            {
                m_textChanged = connect(line, &QLineEdit::textChanged, this, &EditorMainWindow::RefreshHistoryActions);
            }
            else
            {
                auto* doc = plain ? plain->document() : rich->document();
                m_textChanged = connect(doc, &QTextDocument::contentsChanged, this, &EditorMainWindow::RefreshHistoryActions);
            }
        }
        else
        {
            m_editTarget = EditTarget::Scene;
            for (const char* name : { k_dockMaterialInspector, k_dockMaterialPreview })
            {
                auto* content = DockContent(name);
                if (content && (content == widget || content->isAncestorOf(widget)))
                {
                    m_editTarget = EditTarget::Material;
                    break;
                }
            }
        }
        if (m_historyReady && wasEditing != IsEditingText())
        {
            auto* manager = AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get();
            manager->UpdateAction("cee.action.entity.cut");
            manager->UpdateAction("cee.action.entity.delete");
        }
        RefreshHistoryActions();
    }

    bool EditorMainWindow::CanEditHistory(bool redo) const
    {
        if (m_editTarget == EditTarget::Text)
        {
            if (auto* line = qobject_cast<QLineEdit*>(m_textTarget.data()))
            {
                return !line->isReadOnly() && (redo ? line->isRedoAvailable() : line->isUndoAvailable());
            }
            auto* plain = qobject_cast<QPlainTextEdit*>(m_textTarget.data());
            auto* rich = qobject_cast<QTextEdit*>(m_textTarget.data());
            auto* doc = plain && !plain->isReadOnly() ? plain->document() :
                rich && !rich->isReadOnly() ? rich->document() : nullptr;
            return doc && (redo ? doc->isRedoAvailable() : doc->isUndoAvailable());
        }
        if (m_editTarget == EditTarget::Material && !m_activeDocumentId.IsNull())
        {
            const auto* document = AtomToolsFramework::AtomToolsDocumentRequestBus::FindFirstHandler(m_activeDocumentId);
            return document && (redo ? document->CanRedo() : document->CanUndo());
        }
        return m_editTarget == EditTarget::Scene && m_mirrorBridge && m_mirrorBridge->CanReplay(redo);
    }

    void EditorMainWindow::EditHistory(bool redo)
    {
        if (!CanEditHistory(redo))
        {
            return;
        }
        if (m_editTarget == EditTarget::Text)
        {
            // Disabling the last undo/redo action moves keyboard focus off its
            // tool button. Give it back to the editor before the action changes.
            QPointer<QWidget> target = m_textTarget;
            if (auto* focus = QApplication::focusWidget(); focus && m_mainToolBar && m_mainToolBar->isAncestorOf(focus))
            {
                target->setFocus(Qt::ShortcutFocusReason);
            }
            if (target)
            {
                QMetaObject::invokeMethod(target.data(), redo ? "redo" : "undo", Qt::DirectConnection);
            }
        }
        else if (m_editTarget == EditTarget::Material)
        {
            auto* document = AtomToolsFramework::AtomToolsDocumentRequestBus::FindFirstHandler(m_activeDocumentId);
            redo ? document->Redo() : document->Undo();
        }
        else
        {
            const QString command = QString::fromUtf8(m_mirrorBridge->ReplayName(redo));
            if (m_mirrorBridge->Replay(redo))
            {
                qInfo("Scene %s %s", redo ? "redo" : "undo", qPrintable(command));
                statusBar()->showMessage((redo ? tr("Redid %1") : tr("Undid %1")).arg(command), 3500);
            }
            else
            {
                statusBar()->showMessage(tr("The native scene no longer matches its undo history. History was cleared."), 8000);
            }
        }
        RefreshHistoryActions();
    }

    void EditorMainWindow::RefreshHistoryActions()
    {
        if (m_historyReady)
        {
            auto* manager = AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get();
            for (bool redo : { false, true })
            {
                const AZStd::string id(redo ? CeeActions::EditRedo : CeeActions::EditUndo);
                manager->UpdateAction(id);
                const auto description = (redo ? tr("Redo %1") : tr("Undo %1")).arg(
                    m_editTarget == EditTarget::Text ? tr("text edit") :
                    m_editTarget == EditTarget::Material ? tr("material edit") :
                    m_mirrorBridge && m_mirrorBridge->CanReplay(redo) ?
                        QString::fromUtf8(m_mirrorBridge->ReplayName(redo)) : tr("scene edit"));
                manager->SetActionDescription(id, description.toUtf8().constData());
            }
        }
    }

    void EditorMainWindow::OnDocumentUndoStateChanged(const AZ::Uuid& documentId)
    {
        UpdateMaterialDocModifiedMarker(documentId);
        if (documentId == m_activeDocumentId)
        {
            RefreshHistoryActions();
            if (auto* doc = AtomToolsFramework::AtomToolsDocumentRequestBus::FindFirstHandler(documentId);
                doc && m_materialToolbar)
            {
                m_materialToolbar->UpdateUndoRedoState(doc->CanUndo(), doc->CanRedo());
            }
        }
    }

    void EditorMainWindow::ShowCommandPalette()
    {
        CommandPalette::Show(this, CollectCommands());
    }

    void EditorMainWindow::ShowPreferences()
    {
        // Preferences dialog (editor_polish.md P2 / D9 + hotkey rebinding E1). Modal; edits the
        // shared CeePreferences object and applies/persists on change. The shortcuts page gets
        // the live command set (registered actions carry their ids as objectName).
        CeePreferencesDialog dialog(this, m_preferences.get(), CollectCommands());
        connect(&dialog, &CeePreferencesDialog::PreferencesChanged, this, [this]
        {
            if (!m_preferences->Save())
            {
                statusBar()->showMessage(tr("Could not save preferences. Changes apply to this session only."), 6000);
            }
            ApplyAutosaveSettings();
            AzToolsFramework::SetHelpersVisible(m_preferences->m_showViewportHelpers);
        });
        dialog.exec();
    }

    void EditorMainWindow::SaveWorkspace()
    {
        SaveWorkspaceLayout(QStringLiteral("Default"));
    }

    void EditorMainWindow::RestoreWorkspace()
    {
        if (!RestoreWorkspaceLayout(QStringLiteral("Default")))
        {
            statusBar()->showMessage(tr("Could not restore the saved Default workspace."), 5000);
        }
    }

    // ------------------------------------------------------- status / dirty / toast

    void EditorMainWindow::UpdateSelectionStatus()
    {
        if (m_statusSelection)
        {
            AzToolsFramework::EntityIdList selection;
            AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
                selection, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
            m_statusSelection->setText(tr("%1 selected").arg(selection.size()));
        }
    }

    void EditorMainWindow::SetStatusInfo(const QString& projectPath, const QString& backendName)
    {
        m_projectPath = projectPath;
        m_backendName = backendName;
        if (m_statusProject)
        {
            m_statusProject->setText(projectPath);
            m_statusProject->setToolTip(projectPath);
        }
        if (m_statusBackend)
        {
            m_statusBackend->setText(backendName.isEmpty() ? QStringLiteral("-") : backendName);
        }
    }

    void EditorMainWindow::SetSceneDocument(const QString& path, const QString& untitledName)
    {
        m_documentPath = path;
        m_sceneDisplayName = path.isEmpty() ? untitledName : QFileInfo(path).fileName();
        m_untitledId = path.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : QString{};
        UpdateWindowTitle();
    }

    void EditorMainWindow::MarkSceneDirty()
    {
        if (!m_sceneDirty)
        {
            m_sceneDirty = true;
            UpdateWindowTitle();
        }
    }

    void EditorMainWindow::ClearSceneDirty()
    {
        if (m_sceneDirty)
        {
            m_sceneDirty = false;
            UpdateWindowTitle();
        }
    }

    CeeMaterialPreviewPanel* EditorMainWindow::FindMaterialPreviewPanel() const
    {
        if (m_materialPreviewPanel)
        {
            return m_materialPreviewPanel;
        }

        if (auto* content = DockContent(QString::fromLatin1(k_dockMaterialPreview)))
        {
            return qobject_cast<CeeMaterialPreviewPanel*>(content);
        }
        return nullptr;
    }

    void EditorMainWindow::InitializeMaterialPanels()
    {
        // The service and property handlers are now available. A restored visible
        // dock must receive its content even if no document has been opened yet.
        for (const char* name : { k_dockMaterialInspector, k_dockMaterialPreview })
        {
            if (IsPanelOpen(name))
            {
                m_paneRegistry.EnsureContent(name);
            }
        }
        m_materialPreviewPanel = FindMaterialPreviewPanel();
        if (!m_activeDocumentId.IsNull())
        {
            OnDocumentOpened(m_activeDocumentId);
        }
    }

    void EditorMainWindow::OnDocumentOpened(const AZ::Uuid& documentId)
    {
        if (m_materialPreviewPanel && m_activeDocumentId != documentId)
        {
            m_materialPreviewPanel->ClearImage();
        }
        m_activeDocumentId = documentId;
        RefreshHistoryActions();
        OpenViewPane(k_dockMaterialInspector);
        OpenViewPane(k_dockMaterialPreview);
        m_materialPreviewPanel = FindMaterialPreviewPanel();

        if (m_materialInspector)
        {
            m_materialInspector->SetDocumentId(documentId);
        }

        // Add the document to the toolbar combo.
        AZStd::string absPath;
        AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
            absPath, documentId, &AtomToolsFramework::AtomToolsDocumentRequests::GetAbsolutePath);
        if (m_materialToolbar)
        {
            m_materialToolbar->AddDocument(documentId, absPath);
        }
        // A freshly created document can already be modified - sync the "* " marker now.
        UpdateMaterialDocModifiedMarker(documentId);

        // Update undo/redo button state for the newly opened document.
        bool canUndo = false;
        bool canRedo = false;
        AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
            canUndo, documentId, &AtomToolsFramework::AtomToolsDocumentRequests::CanUndo);
        AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
            canRedo, documentId, &AtomToolsFramework::AtomToolsDocumentRequests::CanRedo);
        if (m_materialToolbar)
        {
            m_materialToolbar->UpdateUndoRedoState(canUndo, canRedo);
        }

        // Bind the live material handle to the preview panel.
        // Only one document type (CeeMaterialDocument) is registered with the document system,
        // so every handler on this bus is one and the static_cast is exact; registering a
        // second type would have to replace it with a real type check (the bus interface has
        // no RTTI, so azrtti_cast is not an option).
        AtomToolsFramework::AtomToolsDocumentRequests* docRequests = AtomToolsFramework::AtomToolsDocumentRequestBus::FindFirstHandler(documentId);
        if (auto* ceeDoc = static_cast<CeeMaterialDocument*>(docRequests))
        {
            if (auto* backend = AZ::Interface<IEngineBackend>::Get())
            {
                backend->GetMaterialSource().SetPreviewMaterial(ceeDoc->GetHandle());
            }
            if (m_materialPreviewPanel)
            {
                m_materialPreviewPanel->MarkDirty();
            }
        }
    }

    void EditorMainWindow::OnDocumentCleared(const AZ::Uuid& documentId)
    {
        if (documentId != m_activeDocumentId)
        {
            if (m_materialToolbar)
            {
                m_materialToolbar->RemoveDocument(documentId);
            }
            return;
        }
        m_activeDocumentId = AZ::Uuid::CreateNull();
        RefreshHistoryActions();
        if (m_materialInspector)
        {
            m_materialInspector->Reset();
        }

        // Unbind preview when document closes.
        if (auto* backend = AZ::Interface<IEngineBackend>::Get())
        {
            backend->GetMaterialSource().SetPreviewMaterial(0);
        }
        if (m_materialPreviewPanel)
        {
            m_materialPreviewPanel->ClearImage();
        }

        // Disable undo/redo buttons when no document is active.
        if (m_materialToolbar)
        {
            m_materialToolbar->UpdateUndoRedoState(false, false);
        }

        // Remove the document from the toolbar combo.
        if (m_materialToolbar)
        {
            m_materialToolbar->RemoveDocument(documentId);
            const auto next = m_materialToolbar->CurrentDocumentId();
            if (!next.IsNull())
            {
                OnDocumentOpened(next);
                return;
            }
        }
        if (auto* preview = m_paneRegistry.Dock(k_dockMaterialPreview))
        {
            preview->setWindowTitle(tr("Material Preview"));
            preview->setTabToolTip({});
        }
        // Return only the shared tabs that are still showing the material.
        // A detached tool or a user-selected tab keeps its current position.
        const auto restoreSceneTab = [this](const char* toolName, const char* sceneName)
        {
            auto* tool = m_paneRegistry.Dock(toolName);
            auto* scene = m_dockManager->findDockWidget(sceneName);
            auto* area = tool ? tool->dockAreaWidget() : nullptr;
            if (area && scene && !scene->isClosed() && scene->dockAreaWidget() == area && area->currentDockWidget() == tool)
            {
                scene->setAsCurrentTab();
            }
        };
        restoreSceneTab(k_dockMaterialInspector, k_dockInspector);
        restoreSceneTab(k_dockMaterialPreview, "ViewportDock");
        restoreSceneTab(k_dockMaterialPreview, k_dockOutliner); // Sessions saved with the earlier layout.
    }

    void EditorMainWindow::OnDocumentModified(const AZ::Uuid& documentId)
    {
        if (m_activeDocumentId != documentId)
        {
            UpdateMaterialDocModifiedMarker(documentId);
            return;
        }
        RefreshHistoryActions();
        // Update undo/redo button state whenever a document is modified.
        bool canUndo = false;
        bool canRedo = false;
        AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
            canUndo, documentId, &AtomToolsFramework::AtomToolsDocumentRequests::CanUndo);
        AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
            canRedo, documentId, &AtomToolsFramework::AtomToolsDocumentRequests::CanRedo);
        if (m_materialToolbar)
        {
            m_materialToolbar->UpdateUndoRedoState(canUndo, canRedo);
        }

        UpdateMaterialDocModifiedMarker(documentId);

        // Refresh the material preview only for the active material document so edits
        // elsewhere do not thrash the preview widget.
        if (m_activeDocumentId == documentId && m_materialPreviewPanel)
        {
            m_materialPreviewPanel->MarkDirty();
        }
    }

    void EditorMainWindow::OnDocumentSaved(const AZ::Uuid& documentId)
    {
        if (m_assets)
        {
            AZStd::string path;
            AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
                path, documentId, &AtomToolsFramework::AtomToolsDocumentRequests::GetAbsolutePath);
            m_assets->SourceFileSaved(path);
        }
        // Saving flips IsModified back to false without an OnDocumentModified notification
        // (AtomToolsDocument::Save emits OnDocumentSaved only).
        UpdateMaterialDocModifiedMarker(documentId);
    }

    void EditorMainWindow::UpdateMaterialDocModifiedMarker(const AZ::Uuid& documentId)
    {
        if (!m_materialToolbar)
        {
            return;
        }
        bool isModified = false;
        AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
            isModified, documentId, &AtomToolsFramework::AtomToolsDocumentRequests::IsModified);
        m_materialToolbar->SetDocumentModified(documentId, isModified);
        if (documentId == m_activeDocumentId)
        {
            auto* preview = m_paneRegistry.Dock(k_dockMaterialPreview);
            AZStd::string path;
            AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
                path, documentId, &AtomToolsFramework::AtomToolsDocumentRequests::GetAbsolutePath);
            if (preview && !path.empty())
            {
                const QFileInfo file(QString::fromUtf8(path.c_str()));
                // ADS has already polished the tab by the time a document
                // first opens. Invalidate its cached selector once.
                if (auto* tab = preview->tabWidget(); tab->objectName() != QStringLiteral("MaterialDocumentTab"))
                {
                    tab->setObjectName(QStringLiteral("MaterialDocumentTab"));
                    tab->updateStyle();
                    tab->updateGeometry();
                }
                preview->setWindowTitle((isModified ? QStringLiteral("* ") : QString{}) + file.fileName());
                preview->setTabToolTip(file.absoluteFilePath());
            }
        }
    }

    void EditorMainWindow::RefreshMaterialToolbar()
    {
        if (!m_materialToolbar)
        {
            return;
        }
        m_materialToolbar->RefreshDocumentList();
    }

    void EditorMainWindow::UpdateWindowTitle()
    {
        QString title = QStringLiteral("Cross-Engine Editor");
        if (!m_sceneDisplayName.isEmpty())
        {
            title += QStringLiteral(" - ") + m_sceneDisplayName;
        }
        if (m_sceneDirty)
        {
            title += QStringLiteral("*");
        }
        setWindowTitle(title);
    }

    void EditorMainWindow::ShowToast(AzQtComponents::ToastType type, const QString& title, const QString& description)
    {
        if (!m_toastView)
        {
            return;
        }
        AzQtComponents::ToastConfiguration config(type, title, description);
        AzToolsFramework::ToastRequestBus::Event(k_toastBusId, &AzToolsFramework::ToastRequests::ShowToastNotification, config);
    }

    void EditorMainWindow::showEvent(QShowEvent* event)
    {
        AzQtComponents::DockMainWindow::showEvent(event);
        if (m_toastView)
        {
            m_toastView->OnShow();
        }
    }

    void EditorMainWindow::resizeEvent(QResizeEvent* event)
    {
        AzQtComponents::DockMainWindow::resizeEvent(event);
        if (m_fitDefaultDocks)
        {
            m_layout->SizeDefaultDocks();
        }
        if (m_toastView)
        {
            m_toastView->UpdateToastPosition();
        }
    }

    // ------------------------------------------------------- ActionManager follow-ups

    void EditorMainWindow::OnActionManagerReady()
    {
        // editor_polish.md P1-12: the menu bar is fully generated by the ActionManager. The
        // shell is left with the main toolbar (P1-16), the dynamic menu content (S3
        // exceptions) and enable-state refresh wiring.
        auto* actionManagerInternal = AZ::Interface<AzToolsFramework::ActionManagerInternalInterface>::Get();
        auto* actionManager = AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get();
        auto* menuManagerInternal = AZ::Interface<AzToolsFramework::MenuManagerInternalInterface>::Get();
        if (!actionManagerInternal || !actionManager || !menuManagerInternal)
        {
            return;
        }

        // Level workflow and undo/redo use the compact Sandbox toolbar.
        // Icons are the stock UI20 SVG set from AzQtComponents' resources.qrc (already
        // linked) - the same icon family the native editor's own toolbar actions use
        // (EditorTransformComponentSelection.cpp). A null iconPath leaves the action text-only,
        // which is what the native File/Edit actions are.
        m_mainToolBar = addToolBar(QStringLiteral("Main"));
        m_mainToolBar->setObjectName(QStringLiteral("MainToolBar"));
        m_mainToolBar->setMovable(false);
        m_mainToolBar->setFixedHeight(29);

        auto addToolAction = [this, actionManagerInternal](AZStd::string_view actionId, const char* iconPath)
        {
            if (QAction* action = actionManagerInternal->GetAction(AZStd::string(actionId)))
            {
                if (iconPath != nullptr)
                {
                    action->setIcon(QIcon(QString::fromUtf8(iconPath)));
                }
                m_mainToolBar->addAction(action);
            }
        };
        addToolAction(CeeActions::FileNew, ":/stylesheet/img/UI20/add-16.svg");
        addToolAction(CeeActions::FileOpen, ":/stylesheet/img/UI20/toolbar/Load.svg");
        addToolAction(CeeActions::FileSave, ":/stylesheet/img/UI20/toolbar/Save.svg");
        m_mainToolBar->addSeparator();
        addToolAction(CeeActions::EditUndo, ":/stylesheet/img/UI20/toolbar/undo.svg");
        addToolAction(CeeActions::EditRedo, ":/stylesheet/img/UI20/toolbar/Redo.svg");

        if (auto* header = findChild<QToolBar*>("ViewportHeaderBar"))
        {
            auto* camera = header->findChild<QToolButton*>("ViewportCameraMenu")->menu();
            camera->addAction(actionManagerInternal->GetAction("o3de.action.view.goToPosition"));
            camera->addAction(actionManagerInternal->GetAction("o3de.action.view.centerOnSelection"));
            auto* go = camera->addMenu(tr("Go to Location"));
            auto* save = camera->addMenu(tr("Save Location"));
            for (int index = 0; index < CeeActions::BookmarkCount; ++index)
            {
                const auto id = AZStd::string::format("o3de.action.view.bookmark[%d].", index);
                go->addAction(actionManagerInternal->GetAction(id + "goTo"));
                save->addAction(actionManagerInternal->GetAction(id + "save"));
            }
            // Keep snapping next to the transform tools, ahead of the
            // optional style and speed widgets in the overflow order.
            auto* combined = header->findChild<QAction*>("GizmoCombined");
            header->insertSeparator(combined);
            for (auto id : { CeeActions::GridSnap, CeeActions::AngleSnap, CeeActions::ScaleSnap })
            {
                header->insertAction(combined, actionManagerInternal->GetAction(AZStd::string(id)));
            }
            header->insertSeparator(combined);
        }
        SyncRecentActions();
        RefreshLayoutActions();

        // Copy does not change selection. Paste must also track clipboard
        // changes before the next shortcut, even if Edit was never opened.
        connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, []
        {
            if (auto* manager = AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get())
            {
                manager->UpdateAction("cee.action.entity.paste");
            }
        });

        // --- Dynamic menu content (S3 exceptions; OnActionManagerReady runs once - A7).
        auto hookMenu = [menuManagerInternal, this](AZStd::string_view menuId, auto&& slot)
        {
            if (QMenu* menu = menuManagerInternal->GetMenu(AZStd::string(menuId)))
            {
                connect(menu, &QMenu::aboutToShow, this, slot);
            }
        };

        // Edit menu: fill the Create submenu once the backend can enumerate types.
        hookMenu(EditorIdentifiers::EditMenuIdentifier, [this]
        {
            if (!m_createMenuPopulated)
            {
                PopulateCreateMenu();
            }
            // Refresh selection-sensitive enable states while the menu is opening.
            AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get()->TriggerActionUpdater(AZStd::string(CeeActions::SelectionUpdater));
        });
        // File menu: refresh the Open Recent entries right before showing.
        hookMenu(EditorIdentifiers::FileMenuIdentifier, [this]
        {
            SyncRecentActions();
            AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get()->TriggerActionUpdater(AZStd::string(CeeActions::RecentUpdater));
        });
        // Selection-sensitive enable states also refresh on the context menus.
        for (const AZStd::string_view menuId :
             { EditorIdentifiers::EntityOutlinerContextMenuIdentifier, EditorIdentifiers::ViewportContextMenuIdentifier,
               EditorIdentifiers::InspectorEntityComponentContextMenuIdentifier })
        {
            hookMenu(menuId, []
            {
                AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get()->TriggerActionUpdater(
                    AZStd::string(CeeActions::SelectionUpdater));
            });
        }

        // Panel-toggle check states follow the docking system: every dock visibility change
        // fires the panels updater (A1: the docking system stays the source of truth).
        const auto triggerPanelsUpdater = [actionManager]
        {
            actionManager->TriggerActionUpdater(AZStd::string(CeeActions::PanelsUpdater));
        };
        connect(m_dockManager, &ads::CDockManager::dockWidgetAdded, this, [this, triggerPanelsUpdater](ads::CDockWidget* dock)
        {
            connect(dock, &ads::CDockWidget::viewToggled, this, triggerPanelsUpdater);
        });
        const auto docks = m_dockManager->dockWidgetsMap();
        for (auto it = docks.cbegin(); it != docks.cend(); ++it)
        {
            connect(it.value(), &ads::CDockWidget::viewToggled, this, triggerPanelsUpdater);
        }

        // Registration queues menu contents until the next system tick. Shortcut
        // conflict checks and the palette need the populated actions immediately.
        menuManagerInternal->RefreshMenus();
        menuManagerInternal->RefreshMenuBars();
        HotKeys::Restore(CollectCommands());
        m_historyReady = true;
        connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* current) { SetEditTarget(current); });
        SetEditTarget(QApplication::focusWidget());
    }

    void EditorMainWindow::PopulateCreateMenu()
    {
        // P1-12 / S3: engine types are DATA, not shell code - each becomes a real registered
        // action the first time the Edit menu opens after the backend can enumerate (latched;
        // the backend builds its scene lazily on first surface, so a failed enumeration simply
        // retries on the next open). Registering binds them into the registered Create submenu;
        // the MenuManager refreshes the Edit menu by itself. NO empty placeholder slots exist at
        // any point (the native Recent-Files 10-slot pattern is the rejected compromise).
        IEngineBackend* backend = AZ::Interface<IEngineBackend>::Get();
        auto* actionManager = AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get();
        auto* menuManager = AZ::Interface<AzToolsFramework::MenuManagerInterface>::Get();
        if (!backend || !actionManager || !menuManager)
        {
            return;
        }

        const AZStd::string createMenuId(EditorIdentifiers::EntityCreationMenuIdentifier);
        if (!menuManager->IsMenuRegistered(createMenuId))
        {
            AzToolsFramework::MenuProperties menuProperties;
            menuProperties.m_name = "Create";
            menuManager->RegisterMenu(createMenuId, menuProperties);
            menuManager->AddSubMenuToMenu(AZStd::string(EditorIdentifiers::EditMenuIdentifier), createMenuId, 200);
        }

        AZStd::vector<ObjectTypeInfo> types;
        backend->GetEntityMirror().EnumerateObjectTypes(types);
        if (types.empty())
        {
            return; // latch stays unset: retry on the next open.
        }
        m_createMenuPopulated = true;

        int sortKey = 200; // 100 = "Empty Node" (registered by CeeActionsHandler at startup).
        for (const ObjectTypeInfo& type : types)
        {
            const AZStd::string actionId = AZStd::string::format("cee.action.entity.create.%s", type.m_typeId.c_str());
            if (actionManager->IsActionRegistered(actionId))
            {
                continue;
            }

            AzToolsFramework::ActionProperties properties;
            properties.m_name = type.m_displayName;
            properties.m_description = "Create a " + type.m_displayName + " engine object";
            properties.m_category = "Entity";
            properties.m_menuVisibility = AzToolsFramework::ActionVisibility::AlwaysShow;

            actionManager->RegisterAction(
                AZStd::string(EditorIdentifiers::MainWindowActionContextIdentifier), actionId, properties,
                [this, typeId = type.m_typeId] { CreateUnderSelection(typeId); });
            actionManager->InstallEnabledStateCallback(actionId, [this] { return CanCreateEntity(); });
            actionManager->AddActionToUpdater(AZStd::string(CeeActions::SelectionUpdater), actionId);
            menuManager->AddActionToMenu(createMenuId, actionId, sortKey);
            sortKey += 10;
        }

        // Menu refreshes normally drain on the next system tick; we are inside the Edit menu's
        // aboutToShow, so drain NOW or the freshly registered types appear one tick late on the
        // very first open (review round 1, R9).
        if (auto* menuManagerInternal = AZ::Interface<AzToolsFramework::MenuManagerInternalInterface>::Get())
        {
            menuManagerInternal->RefreshMenus();
        }
    }

    void EditorMainWindow::RecordRecentFile(const QString& path)
    {
        // Keep native and prefab recent files separate.
        QSettings settings;
        settings.beginGroup(RecentGroup());
        QStringList files = settings.value(QStringLiteral("files")).toStringList();
        files.removeAll(path);
        files.prepend(path);
        while (files.size() > k_maxRecentFiles)
        {
            files.removeLast();
        }
        settings.setValue(QStringLiteral("files"), files);
        settings.endGroup();

        SyncRecentActions();
    }

    void EditorMainWindow::OpenRecentFile(const QString& path)
    {
        auto& mirror = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
        if (!mirror.UsesEditorPrefab())
        {
            if (mirror.GetSceneFileFilter() && ConfirmSceneReplacement())
            {
                if (!mirror.OpenScene(path.toUtf8().constData()))
                {
                    QMessageBox::warning(this, tr("Open Level"), tr("The scene is invalid or contains unsupported data."));
                    return;
                }
                m_mirrorBridge->ResetDocument();
                RefreshFromEngineKeepingState();
                m_nativeSavePath.clear();
                SetSceneDocument(path);
                RecordRecentFile(path);
                ClearSceneDirty();
            }
            return;
        }
        if (!ConfirmSceneReplacement())
        {
            return;
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
        {
            AZ_Warning("CrossEngineEditor", false, "Recent file is no longer readable: %s", path.toUtf8().constData());
            QSettings settings;
            settings.beginGroup(RecentGroup());
            QStringList files = settings.value(QStringLiteral("files")).toStringList();
            files.removeAll(path);
            settings.setValue(QStringLiteral("files"), files);
            settings.endGroup();
            SyncRecentActions();
            return;
        }
        const auto size = file.size();
        const QByteArray bytes = file.readAll();
        const auto result = file.error() == QFileDevice::NoError && bytes.size() == size
            ? PrefabLevelIO::Load({ bytes.constData(), static_cast<size_t>(bytes.size()) }, path.toUtf8().constData())
            : PrefabLevelIO::LoadResult::Rejected;
        if (result == PrefabLevelIO::LoadResult::RestoreFailed)
        {
            MarkSceneDirty();
            QMessageBox::critical(this, tr("Open Level"), tr("Loading failed and the previous level could not be restored."));
            return;
        }
        if (result == PrefabLevelIO::LoadResult::Rejected)
        {
            QMessageBox::warning(this, tr("Open Level"), tr("Could not load %1.").arg(path));
            return;
        }
        RecordRecentFile(QDir::toNativeSeparators(path));
        SetSceneDocument(path);
        ClearSceneDirty();
    }

    bool EditorMainWindow::HasRecentFiles() const
    {
        return !QSettings().value(RecentGroup() + "/files").toStringList().isEmpty();
    }

    void EditorMainWindow::ClearRecentFiles()
    {
        QSettings().remove(RecentGroup() + "/files");
        SyncRecentActions();
    }

    void EditorMainWindow::ShowWelcome()
    {
        QMessageBox welcome(QMessageBox::Information, tr("Welcome to CrossEngineEditor"),
            tr("Create a level or open an existing scene."), QMessageBox::Cancel, this);
        welcome.setIconPixmap(QPixmap(":/WelcomeScreenDialog/DefaultProjectImage.png")
            .scaled(128, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        auto* create = welcome.addButton(tr("New Level"), QMessageBox::ActionRole);
        auto* open = welcome.addButton(tr("Open Level..."), QMessageBox::ActionRole);
        auto* actions = AZ::Interface<AzToolsFramework::ActionManagerInternalInterface>::Get();
        auto* newLevel = actions->GetAction(AZStd::string(CeeActions::FileNew));
        auto* openLevel = actions->GetAction(AZStd::string(CeeActions::FileOpen));
        create->setEnabled(newLevel->isEnabled());
        open->setEnabled(openLevel->isEnabled());
        welcome.exec();
        if (welcome.clickedButton() == create)
        {
            newLevel->trigger();
        }
        else if (welcome.clickedButton() == open)
        {
            openLevel->trigger();
        }
    }

    void EditorMainWindow::SaveNamedLayout()
    {
        const QString name = QInputDialog::getText(this, tr("Save Layout"), tr("Layout name")).trimmed();
        if (name.isEmpty())
        {
            return;
        }
        if (name.contains('/') || name.contains(QChar(92)) || name == "." || name == "..")
        {
            QMessageBox::warning(this, tr("Save Layout"), tr("Choose a name without path components."));
            return;
        }
        QSettings settings;
        settings.beginGroup("Workspaces");
        if (settings.childGroups().contains(name) &&
            QMessageBox::question(this, tr("Save Layout"), tr("Replace %1?").arg(name)) != QMessageBox::Yes)
        {
            return;
        }
        SaveWorkspaceLayout(name);
        RefreshLayoutActions();
    }

    void EditorMainWindow::RefreshLayoutActions()
    {
        QSettings settings;
        settings.beginGroup("Workspaces");
        auto* actions = AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get();
        auto* menus = AZ::Interface<AzToolsFramework::MenuManagerInterface>::Get();
        for (const auto& name : settings.childGroups())
        {
            if (name == "Default")
            {
                continue; // CEE already has a dedicated Restore Workspace command.
            }
            const AZStd::string id = "cee.action.layout.load." + AZStd::string(name.toUtf8().toHex().constData());
            if (!actions->IsActionRegistered(id))
            {
                AzToolsFramework::ActionProperties properties;
                properties.m_name = name.toUtf8().constData();
                properties.m_category = "Layout";
                actions->RegisterAction(AZStd::string(EditorIdentifiers::MainWindowActionContextIdentifier),
                    id, properties, [this, name]
                    {
                        if (!RestoreWorkspaceLayout(name))
                        {
                            statusBar()->showMessage(tr("Unable to load %1.").arg(name), 5000);
                        }
                    });
                menus->AddActionToMenu(AZStd::string(EditorIdentifiers::LayoutsMenuIdentifier), id, 300);
            }
        }
    }

    bool EditorMainWindow::CameraBookmark(int index, bool save)
    {
        if (!m_viewport || index < 0 || index >= CeeActions::BookmarkCount)
        {
            return false;
        }
        // The CEE user root owns bookmarks. Keep them out of backend scene files.
        const QString document = m_documentPath.isEmpty() ? m_untitledId :
            QDir(m_projectPath).absoluteFilePath(m_documentPath);
        const QString key = "ViewBookmarks/" + m_backendName + "/" +
            QString::fromLatin1(QUrl::toPercentEncoding(QDir::cleanPath(document))) + "/" + QString::number(index);
        QSettings settings;
        if (save)
        {
            const auto camera = m_viewport->CameraTransform();
            const auto pos = camera.GetTranslation();
            const auto rot = camera.GetRotation();
            settings.setValue(key, QVariantList{ pos.GetX(), pos.GetY(), pos.GetZ(),
                rot.GetX(), rot.GetY(), rot.GetZ(), rot.GetW() });
            settings.sync();
            const bool ok = settings.status() == QSettings::NoError;
            statusBar()->showMessage(ok ? tr("View bookmark %1 saved").arg(index + 1) : tr("Could not save the bookmark."), 3000);
            return ok;
        }
        const auto values = settings.value(key).toList();
        if (values.size() == 7)
        {
            AZ::Vector3 pos(values[0].toFloat(), values[1].toFloat(), values[2].toFloat());
            AZ::Quaternion rot(values[3].toFloat(), values[4].toFloat(), values[5].toFloat(), values[6].toFloat());
            if (pos.IsFinite() && AZ::IsClose(rot.GetLengthSq(), 1.0f, 0.0001f))
            {
                m_viewport->RestoreCamera(AZ::Transform::CreateFromQuaternionAndTranslation(rot, pos));
                return true;
            }
        }
        statusBar()->showMessage(tr("View bookmark %1 is empty or invalid.").arg(index + 1), 3000);
        return false;
    }

    void EditorMainWindow::GoToPosition()
    {
        if (!m_viewport)
        {
            return;
        }
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Go to Position"));
        auto* form = new QFormLayout(&dialog);
        const auto position = m_viewport->GetCameraState().m_position;
        QDoubleSpinBox* fields[3]{};
        for (int i = 0; i < 3; ++i)
        {
            fields[i] = new QDoubleSpinBox(&dialog);
            fields[i]->setDecimals(4);
            fields[i]->setRange(-1e8, 1e8);
            fields[i]->setValue(position.GetElement(i));
            form->addRow(QString(QChar('X' + i)), fields[i]);
        }
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        form->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() == QDialog::Accepted)
        {
            m_viewport->SetCameraPosition(AZ::Vector3(static_cast<float>(fields[0]->value()),
                static_cast<float>(fields[1]->value()), static_cast<float>(fields[2]->value())));
        }
    }

    void EditorMainWindow::SyncRecentActions()
    {
        // Materialize the MRU as lazily registered actions bound into the Open Recent submenu.
        // Slots are created on demand and reused (renamed) as the list changes; a slot beyond
        // the current list length disables itself, and disabled entries hide via
        // HideWhenDisabled - so the submenu only ever shows real files (S3).
        auto* actionManager = AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get();
        auto* menuManager = AZ::Interface<AzToolsFramework::MenuManagerInterface>::Get();
        auto* menuManagerInternal = AZ::Interface<AzToolsFramework::MenuManagerInternalInterface>::Get();
        if (!actionManager || !menuManager || !menuManagerInternal)
        {
            return;
        }

        QSettings settings;
        settings.beginGroup(RecentGroup());
        const QStringList files = settings.value(QStringLiteral("files")).toStringList();
        settings.endGroup();

        const AZStd::string recentMenuId(EditorIdentifiers::RecentFilesMenuIdentifier);
        for (int i = 0; i < k_maxRecentFiles; ++i)
        {
            const AZStd::string actionId = AZStd::string::format("o3de.action.file.recent.file%d", i + 1);
            if (i >= files.size())
            {
                if (actionManager->IsActionRegistered(actionId))
                {
                    actionManager->UpdateAction(actionId); // enabled callback turns it off
                }
                continue;
            }

            const QString path = files.at(i);
            if (!actionManager->IsActionRegistered(actionId))
            {
                AzToolsFramework::ActionProperties properties;
                properties.m_name = path.toUtf8().constData();
                properties.m_category = "Level";
                properties.m_menuVisibility = AzToolsFramework::ActionVisibility::HideWhenDisabled;

                actionManager->RegisterAction(
                    AZStd::string(EditorIdentifiers::MainWindowActionContextIdentifier), actionId, properties,
                    [this, i]
                    {
                        QSettings s;
                        s.beginGroup(RecentGroup());
                        const QStringList list = s.value(QStringLiteral("files")).toStringList();
                        s.endGroup();
                        if (i < list.size())
                        {
                            OpenRecentFile(list.at(i));
                        }
                    });
                actionManager->InstallEnabledStateCallback(actionId, [i]
                {
                    QSettings s;
                    s.beginGroup(RecentGroup());
                    const int count = s.value(QStringLiteral("files")).toStringList().size();
                    s.endGroup();
                    return i < count;
                });
                actionManager->AddActionToUpdater(AZStd::string(CeeActions::RecentUpdater), actionId);
                menuManager->AddActionToMenu(recentMenuId, actionId, 100 + i);
            }
            else
            {
                actionManager->SetActionName(actionId, path.toUtf8().constData());
            }
        }

        actionManager->TriggerActionUpdater(AZStd::string(CeeActions::RecentUpdater));
        // Name/enabled changes need a menu refresh to show (SetActionName does not queue one).
        menuManagerInternal->QueueRefreshForMenu(recentMenuId);
        menuManagerInternal->QueueRefreshForMenu(AZStd::string(EditorIdentifiers::FileMenuIdentifier));
        menuManagerInternal->RefreshMenus();
    }

    void EditorMainWindow::OnAutosaveTimeout()
    {
        if (!m_sceneDirty)
        {
            return;
        }
        IEngineBackend* backend = AZ::Interface<IEngineBackend>::Get();
        if (!backend)
        {
            return;
        }

        auto& mirror = backend->GetEntityMirror();
        const char* suffix = mirror.UsesEditorPrefab() ? "prefab" : mirror.GetRecoveryExtension();
        if (!suffix)
        {
            return;
        }
        const QString path = EditorPaths::RecoveryFile(
            m_backendName, m_projectPath, m_documentPath, m_untitledId, QString::fromLatin1(suffix));
        const bool saved = !path.isEmpty() && QDir().mkpath(QFileInfo(path).absolutePath()) &&
            (mirror.UsesEditorPrefab() ? PrefabLevelIO::SaveCopy(path) : mirror.SaveScene(path.toUtf8().constData()));
        if (!saved)
        {
            AZ_Warning("CrossEngineEditor", false, "Recovery copy failed: %s", qPrintable(path));
        }
        ShowToast(saved ? AzQtComponents::ToastType::Information : AzQtComponents::ToastType::Error,
            saved ? tr("Recovery copy saved") : tr("Could not write recovery copy"), QDir::toNativeSeparators(path));
    }

    void EditorMainWindow::ApplyAutosaveSettings()
    {
        if (!m_autosaveTimer)
        {
            return;
        }
        if (m_preferences && m_preferences->m_autosaveEnabled)
        {
            auto& mirror = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
            if (!mirror.UsesEditorPrefab() && !mirror.GetRecoveryExtension())
            {
                m_autosaveTimer->stop();
                const QString reason = tr("This engine cannot save an independent recovery copy. Save changes manually.");
                AZ_Warning("CrossEngineEditor", false, "%s", qPrintable(reason));
                QTimer::singleShot(0, this, [this, reason]()
                {
                    ShowToast(AzQtComponents::ToastType::Warning, tr("Autosave unavailable"), reason);
                });
                return;
            }
            m_autosaveTimer->start(
                AZStd::max(1, m_preferences->m_autosaveIntervalMinutes) * 60 * 1000);
        }
        else
        {
            m_autosaveTimer->stop();
        }
    }

    void EditorMainWindow::RefreshFromEngineKeepingState()
    {
        // Full re-mirror with the Outliner's expansion/scroll state carried across
        // (editor_polish.md P2). The stock TreeViewState helper works on any QTreeView - the
        // Outliner is a framework widget we cannot rebase onto QTreeViewWithStateSaving.
        QTreeView* outlinerTree = nullptr;
        if (QWidget* outlinerDockContent = DockContent(QString::fromLatin1(k_dockOutliner)))
        {
            outlinerTree = outlinerDockContent->findChild<QTreeView*>();
        }
        if (outlinerTree)
        {
            if (!m_outlinerTreeState)
            {
                m_outlinerTreeState = AzToolsFramework::TreeViewState::CreateTreeViewState();
            }
            m_outlinerTreeState->CaptureSnapshot(outlinerTree);
        }

        if (m_mirrorBridge)
        {
            m_mirrorBridge->RefreshFromEngine();
        }

        if (outlinerTree && m_outlinerTreeState)
        {
            m_outlinerTreeState->ApplySnapshot(outlinerTree);
        }
    }

    // ------------------------------------------------------- close / layout persistence

    void EditorMainWindow::closeEvent(QCloseEvent* event)
    {
        // A scene veto must leave every material open, including inactive documents.
        if (!m_paneRegistry.CanCloseAll() || !ConfirmSceneReplacement())
        {
            event->ignore();
            return;
        }
        bool closed = false;
        AtomToolsFramework::AtomToolsDocumentSystemRequestBus::EventResult(
            closed, k_ceeMaterialToolId, &AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Events::CloseAllDocuments);
        if (!closed)
        {
            event->ignore();
            return;
        }

        // Session-slot auto-save (editor_polish.md P0-10): persist the layout the user is
        // leaving with, regardless of the save/discard choice - layout is UI state, not scene
        // content. Restored after registering the panels on the next launch.
        SaveSessionLayout();
        m_autosaveTimer->stop();
        event->accept();
    }

    void EditorMainWindow::SaveSessionLayout()
    {
        m_layout->Save("Session");
    }

    void EditorMainWindow::RestoreSessionLayout()
    {
        if (!m_layout->Restore("Session"))
        {
            // Wait for the actual wrapper size before placing the first window.
            QTimer::singleShot(0, this, [this]
            {
                auto* host = window();
                if (host->windowState() == Qt::WindowNoState && host->screen())
                {
                    host->showMaximized();
                }
                // ADS gives all resize delta to its central widget. Fit the
                // untouched factory layout when unmaximizing on a large screen.
                // Any user change or workspace restore takes precedence.
                const auto customized = [this] { m_fitDefaultDocks = false; };
                connect(m_dockManager, &ads::CDockManager::restoringState, this, customized);
                connect(m_dockManager, &ads::CDockManager::floatingWidgetCreated, this, customized);
                connect(m_dockManager, &ads::CDockManager::dockAreaCreated, this, customized);
                for (auto* dock : m_dockManager->dockWidgetsMap())
                {
                    connect(dock, &ads::CDockWidget::viewToggled, this, customized);
                }
                for (auto* splitter : m_dockManager->findChildren<QSplitter*>())
                {
                    connect(splitter, &QSplitter::splitterMoved, this, customized);
                }
                m_fitDefaultDocks = true;
                m_layout->SizeDefaultDocks();
            });
        }
    }

    void EditorMainWindow::SaveWorkspaceLayout(const QString& name)
    {
        m_layout->Save("Workspaces/" + name);
    }

    bool EditorMainWindow::RestoreWorkspaceLayout(const QString& name)
    {
        if (!m_layout->Restore("Workspaces/" + name))
        {
            return false;
        }
        InitializeMaterialPanels();
        return true;
    }

    void EditorMainWindow::RestoreFactoryLayout()
    {
        if (!m_layout->RestoreFactory())
        {
            qWarning("Could not restore the factory layout.");
        }
    }

    QList<QAction*> EditorMainWindow::CollectCommands() const
    {
        // The palette and shortcut editor share one row per QAction, including
        // actions that are reachable only from a toolbar or context menu.
        QList<QAction*> commands;
        QSet<QAction*> seen;
        AZStd::function<void(const QList<QAction*>&)> walk = [&](const QList<QAction*>& items)
        {
            for (QAction* action : items)
            {
                if (action->isSeparator() || seen.contains(action))
                {
                    continue;
                }
                seen.insert(action);
                if (auto* menu = action->menu())
                {
                    walk(menu->actions());
                }
                else
                {
                    commands.append(action);
                }
            }
        };

        walk(menuBar()->actions());
        if (m_mainToolBar)
        {
            walk(m_mainToolBar->actions());
        }
        if (auto* menuManagerInternal = AZ::Interface<AzToolsFramework::MenuManagerInternalInterface>::Get())
        {
            for (const AZStd::string_view menuId :
                 { EditorIdentifiers::EntityOutlinerContextMenuIdentifier,
                   EditorIdentifiers::ViewportContextMenuIdentifier,
                   EditorIdentifiers::InspectorEntityComponentContextMenuIdentifier })
            {
                if (QMenu* menu = menuManagerInternal->GetMenu(AZStd::string(menuId)))
                {
                    walk(menu->actions());
                }
            }
        }
        return commands;
    }

    void EditorMainWindow::OnTransformModeSelect()
    {
        GizmoControlRequestBus::Broadcast(&GizmoControlRequests::SetGizmoMode, GizmoMode::Select);
    }

    void EditorMainWindow::OnTransformModeMove()
    {
        GizmoControlRequestBus::Broadcast(&GizmoControlRequests::SetGizmoMode, GizmoMode::Move);
    }

    void EditorMainWindow::OnTransformModeRotate()
    {
        GizmoControlRequestBus::Broadcast(&GizmoControlRequests::SetGizmoMode, GizmoMode::Rotate);
    }

    void EditorMainWindow::OnTransformModeScale()
    {
        GizmoControlRequestBus::Broadcast(&GizmoControlRequests::SetGizmoMode, GizmoMode::Scale);
    }

    void EditorMainWindow::OnTransformModeCombined()
    {
        GizmoControlRequestBus::Broadcast(&GizmoControlRequests::SetGizmoMode, GizmoMode::Combined);
    }
} // namespace CrossEngineEditor
