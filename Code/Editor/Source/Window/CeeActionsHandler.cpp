/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Window/CeeActionsHandler.h>
#include <Window/CeeActionIds.h>
#include <Window/CeeHotKeys.h>
#include <Window/EditorMainWindow.h>

#include <AzCore/Interface/Interface.h>

#include <AzToolsFramework/ActionManager/Action/ActionManagerInterface.h>
#include <AzToolsFramework/ActionManager/Action/ActionManagerInternalInterface.h>
#include <AzToolsFramework/ActionManager/Menu/MenuManagerInternalInterface.h>
#include <AzToolsFramework/ActionManager/HotKey/HotKeyManagerInterface.h>
#include <AzToolsFramework/ActionManager/Menu/MenuManagerInterface.h>
#include <AzToolsFramework/Editor/ActionManagerIdentifiers/EditorContextIdentifiers.h>
#include <AzToolsFramework/Editor/ActionManagerIdentifiers/EditorMenuIdentifiers.h>

#include <BackendAPI/IEngineBackend.h>
#include <AzToolsFramework/Entity/EditorEntityContextBus.h>
#include <AzToolsFramework/UI/Outliner/EntityOutlinerRequestBus.h>
#include <AzQtComponents/Components/StyleManager.h>
#include <Viewport/GizmoManager.h>
#include <QApplication>
#include <QLineEdit>
#include <QMessageBox>
#include <QMenu>
#include <QLabel>
#include <QToolButton>
#include <QUrlQuery>

AZ_PUSH_DISABLE_WARNING(4251 4800, "-Wunknown-warning-option")
#include <QDesktopServices>
#include <QPointer>
#include <QSettings>
#include <QToolBar>
#include <QUrl>
AZ_POP_DISABLE_WARNING

namespace CrossEngineEditor
{
    namespace
    {
        constexpr AZStd::string_view k_entityCreate = "cee.action.entity.create";
        constexpr AZStd::string_view k_entityCut = "cee.action.entity.cut";
        constexpr AZStd::string_view k_entityCopy = "cee.action.entity.copy";
        constexpr AZStd::string_view k_entityPaste = "cee.action.entity.paste";
        constexpr AZStd::string_view k_entityDuplicate = "cee.action.entity.duplicate";
        constexpr AZStd::string_view k_entityDelete = "cee.action.entity.delete";
        constexpr auto k_focusSelection = CeeActions::Center;
        constexpr AZStd::string_view k_workspaceSave = "cee.action.view.saveWorkspace";
        constexpr AZStd::string_view k_factoryLayout = "o3de.action.layout.restoreDefault";
        constexpr AZStd::string_view k_workspaceRestore = "cee.action.view.restoreWorkspace";
        constexpr AZStd::string_view k_commandPalette = "cee.action.view.commandPalette";
        constexpr auto k_preferences = CeeActions::Preferences;
        constexpr auto k_helpDocs = CeeActions::Documentation;
        constexpr AZStd::string_view k_helpApi = "cee.action.help.api";
        constexpr AZStd::string_view k_helpGithub = "cee.action.help.github";

        AZStd::string ViewPanelActionId(AZStd::string_view dockName)
        {
            return AZStd::string::format("cee.action.view.panel.%.*s",
                aznumeric_cast<int>(dockName.size()), dockName.data());
        }

        AZStd::string ToolsOpenActionId(AZStd::string_view dockName)
        {
            return AZStd::string::format("cee.action.tools.open.%.*s",
                aznumeric_cast<int>(dockName.size()), dockName.data());
        }
    } // namespace

    CeeActionsHandler::CeeActionsHandler(EditorMainWindow* mainWindow)
        : m_mainWindow(mainWindow)
    {
        HotKeys::Migrate();
        m_actionManagerInterface = AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get();
        m_hotKeyManagerInterface = AZ::Interface<AzToolsFramework::HotKeyManagerInterface>::Get();
        m_menuManagerInterface = AZ::Interface<AzToolsFramework::MenuManagerInterface>::Get();

        AzToolsFramework::ActionManagerRegistrationNotificationBus::Handler::BusConnect();
        AzToolsFramework::ToolsApplicationNotificationBus::Handler::BusConnect();
    }

    CeeActionsHandler::~CeeActionsHandler()
    {
        m_mainWindow->GetPaneRegistry().SetRegistrationCallback({});
        AzToolsFramework::ToolsApplicationNotificationBus::Handler::BusDisconnect();
        AzToolsFramework::ActionManagerRegistrationNotificationBus::Handler::BusDisconnect();
    }

    // ------------------------------------------------------------------ helpers

    void CeeActionsHandler::RegisterMainWindowAction(
        const char* actionIdentifier, const char* name, const char* description, AZStd::function<void()> operation,
        const char* hotKey)
    {
        AzToolsFramework::ActionProperties properties;
        properties.m_name = name;
        properties.m_description = description;
        properties.m_category = "Editor";
        properties.m_menuVisibility = AzToolsFramework::ActionVisibility::AlwaysShow;

        m_actionManagerInterface->RegisterAction(
            AZStd::string(EditorIdentifiers::MainWindowActionContextIdentifier), AZStd::string(actionIdentifier),
            properties, AZStd::move(operation));

        if (hotKey != nullptr)
        {
            m_hotKeyManagerInterface->SetActionHotKey(AZStd::string(actionIdentifier), hotKey);
        }
    }

    void CeeActionsHandler::RegisterSelectionSensitiveAction(
        const char* actionIdentifier, const char* name, const char* description, AZStd::function<void()> operation,
        const char* hotKey)
    {
        RegisterMainWindowAction(actionIdentifier, name, description, AZStd::move(operation), hotKey);
        // Enabled = something selected (paste = clipboard instead); evaluated whenever the
        // selection updater fires (selection change + relevant menu aboutToShow) - Ruler 2.
        const bool clipboardBased = AZStd::string_view(actionIdentifier) == k_entityPaste;
        const bool destructive = AZStd::string_view(actionIdentifier) == k_entityDelete ||
            AZStd::string_view(actionIdentifier) == k_entityCut;
        m_actionManagerInterface->InstallEnabledStateCallback(
            AZStd::string(actionIdentifier),
            [clipboardBased, destructive, window = m_mainWindow]() -> bool
            {
                if (destructive && window->IsEditingText())
                {
                    return false;
                }
                return clipboardBased ? EditorMainWindow::HasNodeClipboard() : AnyEntitySelected();
            });
        m_actionManagerInterface->AddActionToUpdater(
            AZStd::string(CeeActions::SelectionUpdater), AZStd::string(actionIdentifier));
    }

    void CeeActionsHandler::RegisterPaneActions(const ViewPaneEntry& pane)
    {
        const QString name = pane.m_name;
        const AZStd::string key(name.toUtf8().constData());
        const auto openId = ToolsOpenActionId(key);
        const auto toggleId = ViewPanelActionId(key);
        const QString label = pane.m_options.optionalMenuText.isEmpty() ? pane.m_title : pane.m_options.optionalMenuText;

        // ActionManager has no per-action unregister. Never retain an entry,
        // factory or widget from an extension in its long-lived callbacks.
        if (!m_actionManagerInterface->IsActionRegistered(openId))
        {
            QPointer<EditorMainWindow> window(m_mainWindow);
            auto available = [window, name] { return window && window->GetPaneRegistry().Find(name); };
            RegisterMainWindowAction(openId.c_str(), label.toUtf8().constData(), "Open or activate this pane", [window, name]
            {
                if (window)
                {
                    window->OpenViewPane(name);
                }
            });
            AzToolsFramework::ActionProperties properties;
            properties.m_name = pane.m_title.toUtf8().constData();
            properties.m_category = "View";
            properties.m_menuVisibility = AzToolsFramework::ActionVisibility::AlwaysShow;
            m_actionManagerInterface->RegisterCheckableAction(
                AZStd::string(EditorIdentifiers::MainWindowActionContextIdentifier), toggleId, properties,
                [window, name]
                {
                    if (window)
                    {
                        window->SetPanelOpen(name, !window->IsPanelOpen(name));
                    }
                },
                [window, name] { return window && window->IsPanelOpen(name); });
            m_actionManagerInterface->InstallEnabledStateCallback(openId, available);
            m_actionManagerInterface->InstallEnabledStateCallback(toggleId, available);
            m_actionManagerInterface->AddActionToUpdater(AZStd::string(CeeActions::PanelsUpdater), toggleId);
        }

        m_actionManagerInterface->SetActionName(openId, label.toUtf8().constData());
        m_actionManagerInterface->SetActionName(toggleId, pane.m_title.toUtf8().constData());
        m_actionManagerInterface->SetActionCategory(openId, pane.m_category.toUtf8().constData());
        m_actionManagerInterface->SetActionIconPath(openId, pane.m_options.toolbarIcon);
        auto* action = AZ::Interface<AzToolsFramework::ActionManagerInternalInterface>::Get()->GetAction(openId);
        HotKeys::RememberDefault(action, pane.m_options.shortcut);
        const QString binding = QSettings().value("HotKeys/" + QString::fromUtf8(openId.c_str()),
            pane.m_options.shortcut.toString(QKeySequence::PortableText)).toString();
        m_hotKeyManagerInterface->SetActionHotKey(openId, binding.toUtf8().constData());
        m_actionManagerInterface->UpdateAction(openId);
        m_actionManagerInterface->UpdateAction(toggleId);
    }

    void CeeActionsHandler::BindPaneActions(const ViewPaneEntry& pane)
    {
        const AZStd::string key(pane.m_name.toUtf8().constData());
        const auto openId = ToolsOpenActionId(key);
        if (pane.m_options.showInMenu)
        {
            m_menuManagerInterface->AddActionToMenu(
                AZStd::string(EditorIdentifiers::ToolsMenuIdentifier), openId, pane.m_sortKey);
            m_menuManagerInterface->AddActionToMenu(
                AZStd::string(EditorIdentifiers::ViewMenuIdentifier), ViewPanelActionId(key), 1000 + pane.m_sortKey);
        }
        if (pane.m_options.showOnToolsToolbar)
        {
            if (!m_toolsToolbar)
            {
                m_toolsToolbar = m_mainWindow->addToolBar(QStringLiteral("Tools"));
                m_toolsToolbar->setObjectName("ToolsToolBar");
                m_toolsToolbar->setMovable(false);
                m_toolsToolbar->setFixedHeight(29);
            }
            m_toolsToolbar->addAction(AZ::Interface<AzToolsFramework::ActionManagerInternalInterface>::Get()->GetAction(openId));
            m_toolsToolbar->show();
        }
    }

    void CeeActionsHandler::RefreshPaneActions(const QString& name)
    {
        if (const auto* pane = m_mainWindow->GetPaneRegistry().Find(name))
        {
            RegisterPaneActions(*pane);
            BindPaneActions(*pane);
        }
        else
        {
            const AZStd::string key(name.toUtf8().constData());
            const auto openId = ToolsOpenActionId(key);
            const auto toggleId = ViewPanelActionId(key);
            m_menuManagerInterface->RemoveActionFromMenu(AZStd::string(EditorIdentifiers::ToolsMenuIdentifier), openId);
            m_menuManagerInterface->RemoveActionFromMenu(AZStd::string(EditorIdentifiers::ViewMenuIdentifier), toggleId);
            auto* action = AZ::Interface<AzToolsFramework::ActionManagerInternalInterface>::Get()->GetAction(openId);
            if (m_toolsToolbar)
            {
                m_toolsToolbar->removeAction(action);
                if (m_toolsToolbar->actions().isEmpty())
                {
                    m_toolsToolbar->hide();
                }
            }
            action->setIcon({});
            m_hotKeyManagerInterface->SetActionHotKey(openId, {});
            m_actionManagerInterface->UpdateAction(openId);
            m_actionManagerInterface->UpdateAction(toggleId);
        }
        AZ::Interface<AzToolsFramework::MenuManagerInternalInterface>::Get()->RefreshMenus();
    }

    bool CeeActionsHandler::AnyEntitySelected()
    {
        AzToolsFramework::EntityIdList selection;
        AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
            selection, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
        return !selection.empty();
    }

    // ------------------------------------------------------------------ hooks

    void CeeActionsHandler::OnActionContextRegistrationHook()
    {
        // The four action contexts are already registered in StartCommon before the main window
        // is constructed (see CrossEngineEditorApplication.cpp), so that framework controls
        // (EntityPropertyEditor, AssetBrowserTreeView, ConsoleTextEdit) can successfully
        // self-assign to their context during their constructors.
        // Here we only install the main-window widget watcher for shortcut resolution.
        m_hotKeyManagerInterface->AssignWidgetToActionContext(
            AZStd::string(EditorIdentifiers::MainWindowActionContextIdentifier), m_mainWindow);
    }

    void CeeActionsHandler::OnActionUpdaterRegistrationHook()
    {
        m_actionManagerInterface->RegisterActionUpdater(AZStd::string(CeeActions::SelectionUpdater));
        m_actionManagerInterface->RegisterActionUpdater(AZStd::string(CeeActions::RecentUpdater));
        m_actionManagerInterface->RegisterActionUpdater(AZStd::string(CeeActions::PanelsUpdater));
    }

    void CeeActionsHandler::OnActionRegistrationHook()
    {
        const AZStd::string context(EditorIdentifiers::MainWindowActionContextIdentifier);
        EditorMainWindow* mainWindow = m_mainWindow;

        for (bool redo : { false, true })
        {
            const AZStd::string id(redo ? CeeActions::EditRedo : CeeActions::EditUndo);
            RegisterMainWindowAction(id.c_str(), redo ? "&Redo" : "&Undo",
                "Use the focused text or document history. Scene history requires native replay support.",
                [mainWindow, redo] { mainWindow->EditHistory(redo); }, redo ? "Ctrl+Shift+Z" : "Ctrl+Z");
            m_actionManagerInterface->InstallEnabledStateCallback(id, [mainWindow, redo]
            {
                return mainWindow->CanEditHistory(redo);
            });
        }

        // --- File (P1-12: same operations the handwritten menu drove, hotkeys via HotKeyManager).
        RegisterMainWindowAction(
            CeeActions::FileNew.data(), "New Level", "Create a fresh in-memory level", [mainWindow]
            {
                mainWindow->NewLevel();
            },
            "Ctrl+N");
        RegisterMainWindowAction(
            CeeActions::FileOpen.data(), "Open Level...", "Open a level in the active engine", [mainWindow]
            {
                mainWindow->OpenLevel();
            },
            "Ctrl+O");
        RegisterMainWindowAction(
            CeeActions::FileSave.data(), "Save", "Save the current level",
            [mainWindow]
            {
                mainWindow->SaveLevel();
            },
            "Ctrl+S");

        // --- Preferences (P2 / D9 + E1 hotkey rebinding page).
        RegisterMainWindowAction(
            k_preferences.data(), "Global Preferences...", "Editor preferences (autosave, viewport, hotkeys)", [mainWindow]
            {
                mainWindow->ShowPreferences();
            },
            "Ctrl+Alt+P");

        // --- Engine-semantic entity pool (P0-5): every entry delegates to the SAME main-window
        // operation (single source of truth). Selection-sensitive entries gray out with no
        // selection (Ruler 2); paste tracks the node clipboard.
        RegisterMainWindowAction(
            k_entityCreate.data(), "Empty Node", "Create an empty engine node and re-sync the mirror", [mainWindow]
            {
                mainWindow->CreateUnderSelection();
            },
            "Ctrl+Shift+N");
        m_actionManagerInterface->InstallEnabledStateCallback(AZStd::string(k_entityCreate),
            [mainWindow] { return mainWindow->CanCreateEntity(); });
        m_actionManagerInterface->AddActionToUpdater(AZStd::string(CeeActions::SelectionUpdater), AZStd::string(k_entityCreate));
        if (!mainWindow->CanCreateEntity())
        {
            m_actionManagerInterface->SetActionDescription(AZStd::string(k_entityCreate), "This backend cannot create native nodes.");
        }
        RegisterMainWindowAction("cee.action.entity.retry", "Retry Scene Synchronization",
            "Locate the pending node without creating a second one", [mainWindow] { mainWindow->RetryPendingCreate(); });
        m_actionManagerInterface->InstallEnabledStateCallback("cee.action.entity.retry",
            [mainWindow] { return mainWindow->HasPendingCreate(); });
        m_actionManagerInterface->AddActionToUpdater(AZStd::string(CeeActions::SelectionUpdater), "cee.action.entity.retry");
        RegisterSelectionSensitiveAction(
            k_entityCut.data(), "Cut", "Cut the selected entities to the node clipboard", [mainWindow]
            {
                mainWindow->CutSelection();
            },
            "Ctrl+X");
        RegisterSelectionSensitiveAction(
            k_entityCopy.data(), "Copy", "Copy the selected entities to the node clipboard", [mainWindow]
            {
                mainWindow->CopySelection();
            },
            "Ctrl+C");
        RegisterSelectionSensitiveAction(
            k_entityPaste.data(), "Paste", "Paste the node clipboard under the first selected entity", [mainWindow]
            {
                mainWindow->PasteSelection();
            },
            "Ctrl+V");
        RegisterSelectionSensitiveAction(
            k_entityDuplicate.data(), "Duplicate", "Duplicate the selected entities (Blender-style)", [mainWindow]
            {
                mainWindow->DuplicateSelection();
            },
            "Ctrl+D");
        RegisterSelectionSensitiveAction(
            k_entityDelete.data(), "Delete", "Delete the selected entities on both sides of the mirror", [mainWindow]
            {
                mainWindow->DeleteSelection();
            },
            "Delete");
        RegisterSelectionSensitiveAction(
            k_focusSelection.data(), "Find Selected Entities in Viewport", "Frame the camera on the selected entities", [mainWindow]
            {
                mainWindow->FocusSelection();
            },
            "Z");

        // --- View: workspaces / command palette.
        RegisterMainWindowAction(
            k_workspaceSave.data(), "Save Workspace", "Save the current layout as the default workspace",
            [mainWindow]
            {
                mainWindow->SaveWorkspace();
            });
        RegisterMainWindowAction(
            k_workspaceRestore.data(), "Restore Workspace", "Restore the default workspace layout", [mainWindow]
            {
                mainWindow->RestoreWorkspace();
            });
        RegisterMainWindowAction(
            k_factoryLayout.data(), "Restore Default Layout", "Reset the panes to the factory layout", [mainWindow]
            {
                mainWindow->RestoreFactoryLayout();
            });
        RegisterMainWindowAction(
            k_commandPalette.data(), "Command Palette", "Fuzzy search and run any registered command", [mainWindow]
            {
                mainWindow->ShowCommandPalette();
            },
            "Ctrl+P");

        RegisterMainWindowAction("o3de.action.file.saveAs", "Save As...", "Save the level to a new path",
            [mainWindow] { mainWindow->SaveLevel(true); });
        auto& mirror = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
        if (!mirror.UsesEditorPrefab() && !mirror.GetSceneFileFilter())
        {
            for (const char* id : { CeeActions::FileNew.data(), CeeActions::FileOpen.data(), "o3de.action.file.saveAs" })
            {
                m_actionManagerInterface->SetActionDescription(id, "This backend selects the scene at startup.");
                m_actionManagerInterface->InstallEnabledStateCallback(id, [] { return false; });
            }
        }
        RegisterMainWindowAction(CeeActions::ClearRecent.data(), "Clear All", "Clear this engine's recent levels",
            [mainWindow] { mainWindow->ClearRecentFiles(); });
        m_actionManagerInterface->InstallEnabledStateCallback(AZStd::string(CeeActions::ClearRecent),
            [mainWindow] { return mainWindow->HasRecentFiles(); });
        m_actionManagerInterface->AddActionToUpdater(AZStd::string(CeeActions::RecentUpdater), AZStd::string(CeeActions::ClearRecent));
        RegisterMainWindowAction("o3de.action.file.showLog", "Show Log", "Open the live editor log",
            [mainWindow] { mainWindow->OpenViewPane("ConsoleDock"); });
        RegisterMainWindowAction("o3de.action.editor.exit", "Exit", "Close the editor",
            [mainWindow] { mainWindow->window()->close(); });
        RegisterMainWindowAction("o3de.action.layout.componentEntityLayout", "Component Entity Layout (Default)",
            "Restore the component entity layout", [mainWindow] { mainWindow->RestoreFactoryLayout(); });
        RegisterMainWindowAction("o3de.action.layout.save", "Save Layout...", "Save a named layout",
            [mainWindow] { mainWindow->SaveNamedLayout(); });
        for (int index = 0; index < CeeActions::BookmarkCount; ++index)
        {
            const auto id = AZStd::string::format("o3de.action.view.bookmark[%d].", index);
            const auto slotName = AZStd::string::format("Location %d", index + 1);
            RegisterMainWindowAction((id + "goTo").c_str(), ("Go to " + slotName).c_str(), "Restore camera position and orientation",
                [mainWindow, index] { mainWindow->CameraBookmark(index, false); }, AZStd::string::format("Shift+F%d", index + 1).c_str());
            RegisterMainWindowAction((id + "save").c_str(), ("Save " + slotName).c_str(), "Save camera position and orientation",
                [mainWindow, index] { mainWindow->CameraBookmark(index, true); }, AZStd::string::format("Ctrl+F%d", index + 1).c_str());
        }
        RegisterMainWindowAction("o3de.action.view.goToPosition", "Go to Position...", "Move the viewport camera",
            [mainWindow] { mainWindow->GoToPosition(); });
        m_actionManagerInterface->SetActionIconPath("o3de.action.view.goToPosition", ":/Menu/camera.svg");
        RegisterMainWindowAction("o3de.action.view.refreshEditorStyle", "Refresh Style", "Reload editor styles", []
        {
            if (auto* style = qApp->findChild<AzQtComponents::StyleManager*>())
            {
                style->refresh();
            }
        });
        RegisterSelectionSensitiveAction("o3de.action.entityOutliner.findEntity", "Find in Entity Outliner",
            "Reveal the selection in the Entity Outliner", [mainWindow]
            {
                mainWindow->OpenViewPane("OutlinerDock");
                AzToolsFramework::EntityIdList selection;
                AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
                    selection, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
                AzToolsFramework::EditorEntityContextNotificationBus::Broadcast(
                    &AzToolsFramework::EditorEntityContextNotification::OnFocusInEntityOutliner, selection);
            }, nullptr);

        struct Snap
        {
            AZStd::string_view id;
            const char* name;
            const char* icon;
            GizmoControlRequests::SnapFlag flag;
        };
        const Snap snapping[] = {
            { CeeActions::GridSnap, "Grid snapping", ":/stylesheet/img/UI20/toolbar/Grid.svg", &GizmoSnapSettings::m_gridSnapEnabled },
            { CeeActions::AngleSnap, "Angle snapping", ":/stylesheet/img/UI20/toolbar/Angle.svg", &GizmoSnapSettings::m_angleSnapEnabled },
            { CeeActions::ScaleSnap, "Scale snapping", ":/stylesheet/img/UI20/toolbar/Scale.svg", &GizmoSnapSettings::m_scaleSnapEnabled }
        };
        for (const auto& snap : snapping)
        {
            AzToolsFramework::ActionProperties properties;
            properties.m_name = snap.name;
            properties.m_iconPath = snap.icon;
            properties.m_category = "Edit";
            m_actionManagerInterface->RegisterCheckableAction(context, AZStd::string(snap.id), properties,
                [flag = snap.flag] { GizmoControlRequestBus::Broadcast(&GizmoControlRequests::ToggleSnap, flag); },
                [flag = snap.flag]
                {
                    bool enabled = false;
                    GizmoControlRequestBus::BroadcastResult(enabled, &GizmoControlRequests::IsSnapEnabled, flag);
                    return enabled;
                });
        }

        auto renameTarget = []()
        {
            AzToolsFramework::EntityIdList selection;
            AzToolsFramework::ToolsApplicationRequestBus::BroadcastResult(
                selection, &AzToolsFramework::ToolsApplicationRequests::GetSelectedEntities);
            return selection.size() == 1 ? selection.front() : AZ::EntityId{};
        };
        RegisterMainWindowAction("o3de.action.entity.rename", "Rename", "Requires a single node with a writable native name.",
            [mainWindow, renameTarget]
            {
                const auto id = renameTarget();
                mainWindow->OpenViewPane("OutlinerDock");
                AzToolsFramework::EntityOutlinerRequestBus::Broadcast(
                    &AzToolsFramework::EntityOutlinerRequests::TriggerRenameEntityUi, id);
            }, "F2");
        m_actionManagerInterface->InstallEnabledStateCallback("o3de.action.entity.rename", [mainWindow, renameTarget]
        {
            return mainWindow->CanRenameEntity(renameTarget());
        });
        m_actionManagerInterface->AddActionToUpdater(AZStd::string(CeeActions::SelectionUpdater), "o3de.action.entity.rename");

        RegisterMainWindowAction("o3de.action.game.debugging.errorDialog", "Error Report", "Review and copy recent warnings and errors",
            [mainWindow] { mainWindow->OpenViewPane("ErrorReportDock"); });

        RegisterMainWindowAction("o3de.action.edit.editorSettingsManager", "Editor Settings Manager...",
            "Import or export general editor preferences", [mainWindow] { mainWindow->OpenViewPane("SettingsManagerDock"); });

        struct Unavailable { const char* id; const char* name; const char* reason; };
        const Unavailable unavailable[] = {
            { "o3de.action.file.newComponent", "New Component", "Requires the component creation wizard." },
            { "o3de.action.file.saveLevelStatistics", "Save Level Statistics", "Requires a level statistics provider." },
            { "o3de.action.project.new", "New Project...", "No project manager is connected." },
            { "o3de.action.project.open", "Open Project...", "Select a working project at startup with --project." },
            { "o3de.action.project.editSettings", "Edit Project Settings...", "No project settings provider is connected." },
            { "o3de.action.platform.editSettings", "Edit Platform Settings...", "No platform settings provider is connected." },
            { "o3de.action.game.play", "Play Game", "No gameplay runtime is connected." },
            { "o3de.action.game.playMaximized", "Play Game (Maximized)", "No gameplay runtime is connected." },
            { "o3de.action.game.simulate", "Simulate", "No simulation service is connected." },
            { "o3de.action.game.movePlayerAndCameraSeparately", "Move Player and Camera Separately", "Requires an active player." },
            { "o3de.action.game.audio.stopAllSounds", "Stop All Sounds", "No audio service is connected." },
            { "o3de.action.game.audio.refresh", "Refresh", "No audio service is connected." },
            { "o3de.action.game.debugging.toolboxMacros", "Configure Toolbox Macros...", "No macro service is connected." },
            { "o3de.action.tools.luaEditor", "Lua Editor", "No Lua editor is configured." },
        };
        for (const auto& item : unavailable)
        {
            RegisterMainWindowAction(item.id, item.name, item.reason, [] {});
            m_actionManagerInterface->InstallEnabledStateCallback(item.id, [] { return false; });
        }
        m_actionManagerInterface->SetActionIconPath("o3de.action.game.play", ":/stylesheet/img/UI20/toolbar/Play.svg");
        m_actionManagerInterface->SetActionIconPath("o3de.action.game.simulate", ":/stylesheet/img/UI20/toolbar/Simulate_Physics.svg");

        struct Link { const char* id; const char* name; const char* url; };
        const Link links[] = {
            { "o3de.action.help.tutorials", "Tutorials", "https://o3de.org/docs/learning-guide/" },
            { k_helpDocs.data(), "Open 3D Engine Documentation", "https://o3de.org/docs/" },
            { "o3de.action.help.documentation.releasenotes", "Release Notes", "https://o3de.org/docs/release-notes/" },
            { "o3de.action.help.resources.gamedevblog", "GameDev Blog", "https://o3de.org/news-blogs/" },
            { "o3de.action.help.resources.forums", "Forums", "https://discord.com/invite/o3de" },
            { k_helpApi.data(), "API Reference", "https://o3de.org/docs/api/" },
            { k_helpGithub.data(), "O3DE on GitHub", "https://github.com/o3de/o3de" }
        };
        for (const auto& link : links)
        {
            RegisterMainWindowAction(link.id, link.name, link.url,
                [url = QUrl(QString::fromLatin1(link.url))] { QDesktopServices::openUrl(url); });
        }
        RegisterMainWindowAction("o3de.action.help.abouto3de", "&About O3DE", "About this editor", [mainWindow]
        {
            QMessageBox::about(mainWindow, "CrossEngineEditor",
                QObject::tr("CrossEngineEditor uses the Open 3D Engine editor frameworks and Qt %1.").arg(qVersion()));
        });
        RegisterMainWindowAction("o3de.action.help.welcome", "&Welcome", "Show startup actions",
            [mainWindow] { mainWindow->ShowWelcome(); });
        AzToolsFramework::WidgetActionProperties search;
        search.m_name = "Search Documentation";
        m_actionManagerInterface->RegisterWidgetAction("o3de.widgetAction.help.searchDocumentation", search, []
        {
            auto* input = new QLineEdit;
            input->setPlaceholderText(QObject::tr("Search Documentation"));
            QObject::connect(input, &QLineEdit::returnPressed, input, [input]
            {
                QUrl url("https://www.o3de.org/search/");
                QUrlQuery query;
                query.addQueryItem("query", input->text());
                url.setQuery(query);
                QDesktopServices::openUrl(url);
            });
            return input;
        });

        for (const auto& pane : mainWindow->GetPaneRegistry().Entries())
        {
            RegisterPaneActions(pane);
        }

        // --- Backend seam (P1-13 / M1): engine-specific actions come from the backend's static
        // table, registered by this GENERIC loop - a new engine wires its commands by
        // implementing one contract method, never by editing the shell. Patterns without a menu
        // id are command-palette only.
        if (auto* backend = AZ::Interface<IEngineBackend>::Get())
        {
            for (EngineActionPattern& pattern : backend->GetActionRegistrationPatterns())
            {
                if (pattern.m_id.empty() || !pattern.m_handler)
                {
                    continue;
                }

                AzToolsFramework::ActionProperties properties;
                properties.m_name = pattern.m_name;
                properties.m_description = pattern.m_description;
                properties.m_category = "Engine";
                properties.m_menuVisibility = AzToolsFramework::ActionVisibility::AlwaysShow;

                m_actionManagerInterface->RegisterAction(
                    context, pattern.m_id, properties, AZStd::move(pattern.m_handler));

                if (!pattern.m_hotKey.empty())
                {
                    m_hotKeyManagerInterface->SetActionHotKey(pattern.m_id, pattern.m_hotKey);
                }
                if (!pattern.m_menuIdentifier.empty())
                {
                    m_menuManagerInterface->AddActionToMenu(pattern.m_menuIdentifier, pattern.m_id, pattern.m_sortKey);
                }
            }
        }
    }

    void CeeActionsHandler::OnMenuBarRegistrationHook()
    {
        m_menuManagerInterface->RegisterMenuBar(
            AZStd::string(EditorIdentifiers::EditorMainWindowMenuBarIdentifier), m_mainWindow);
    }

    void CeeActionsHandler::OnMenuRegistrationHook()
    {
        struct MenuEntry
        {
            AZStd::string_view m_id;
            const char* m_name;
        };

        // Keep the same menu identifiers for framework components and extensions.
        const MenuEntry entries[] = {
            { EditorIdentifiers::FileMenuIdentifier, "&File" },
            { EditorIdentifiers::RecentFilesMenuIdentifier, "Open Recent" },
            { EditorIdentifiers::EditMenuIdentifier, "&Edit" },
            { EditorIdentifiers::EditModifyMenuIdentifier, "Modify" },
            { EditorIdentifiers::EditModifySnapMenuIdentifier, "Snap" },
            { EditorIdentifiers::EditModifyModesMenuIdentifier, "Transform Mode" },
            { EditorIdentifiers::EditSettingsMenuIdentifier, "Editor Settings" },
            { EditorIdentifiers::GameMenuIdentifier, "&Game" },
            { EditorIdentifiers::PlayGameMenuIdentifier, "Play Game" },
            { EditorIdentifiers::GameAudioMenuIdentifier, "Audio" },
            { EditorIdentifiers::GameDebuggingMenuIdentifier, "Debugging" },
            { EditorIdentifiers::ToolBoxMacrosMenuIdentifier, "ToolBox Macros" },
            { EditorIdentifiers::ToolsMenuIdentifier, "&Tools" },
            { EditorIdentifiers::ViewMenuIdentifier, "&View" },
            { EditorIdentifiers::LayoutsMenuIdentifier, "Layouts" },
            { EditorIdentifiers::ViewportMenuIdentifier, "Viewport" },
            { EditorIdentifiers::GoToLocationMenuIdentifier, "Go to Location" },
            { EditorIdentifiers::SaveLocationMenuIdentifier, "Save Location" },
            { EditorIdentifiers::HelpMenuIdentifier, "&Help" },
            { EditorIdentifiers::HelpDocumentationMenuIdentifier, "Documentation" },
            { EditorIdentifiers::HelpGameDevResourcesMenuIdentifier, "GameDev Resources" },
            { EditorIdentifiers::EntityCreationMenuIdentifier, "Create" },
        };
        for (const auto& entry : entries)
        {
            AzToolsFramework::MenuProperties properties;
            properties.m_name = entry.m_name;
            m_menuManagerInterface->RegisterMenu(AZStd::string(entry.m_id), properties);
        }

        // The three ActionManager-backed context menus (editor_polish.md P0-5 / F7). Ids reuse
        // the framework identifiers because the display sites hard-code them. The fourth
        // right-click surface (Inspector property rows) is a local QMenu the
        // EntityPropertyEditor builds itself - it needs no registration.
        for (const MenuEntry& entry :
             { MenuEntry{ EditorIdentifiers::EntityOutlinerContextMenuIdentifier, "Entity Outliner Context Menu" },
               MenuEntry{ EditorIdentifiers::ViewportContextMenuIdentifier, "Viewport Context Menu" },
               MenuEntry{ EditorIdentifiers::InspectorEntityComponentContextMenuIdentifier,
                          "Inspector Component Context Menu" } })
        {
            AzToolsFramework::MenuProperties menuProperties;
            menuProperties.m_name = entry.m_name;
            m_menuManagerInterface->RegisterMenu(AZStd::string(entry.m_id), menuProperties);
        }
    }

    void CeeActionsHandler::OnMenuBindingHook()
    {
        const AZStd::string menuBar(EditorIdentifiers::EditorMainWindowMenuBarIdentifier);
        using namespace EditorIdentifiers;
        int order = 0;
        for (auto menu : { FileMenuIdentifier, EditMenuIdentifier, GameMenuIdentifier, ToolsMenuIdentifier,
                 ViewMenuIdentifier, HelpMenuIdentifier })
        {
            m_menuManagerInterface->AddMenuToMenuBar(menuBar, AZStd::string(menu), order += 100);
        }
        auto action = [this](AZStd::string_view menu, AZStd::string_view id, int key)
        {
            m_menuManagerInterface->AddActionToMenu(AZStd::string(menu), AZStd::string(id), key);
        };
        auto submenu = [this](AZStd::string_view menu, AZStd::string_view id, int key)
        {
            m_menuManagerInterface->AddSubMenuToMenu(AZStd::string(menu), AZStd::string(id), key);
        };
        auto separator = [this](AZStd::string_view menu, int key)
        {
            m_menuManagerInterface->AddSeparatorToMenu(AZStd::string(menu), key);
        };
        auto widget = [this](AZStd::string_view menu, AZStd::string_view id, int key)
        {
            m_menuManagerInterface->AddWidgetToMenu(AZStd::string(menu), AZStd::string(id), key);
        };

        // File
        action(FileMenuIdentifier, "o3de.action.file.new", 100);
        action(FileMenuIdentifier, "o3de.action.file.newComponent", 110);
        action(FileMenuIdentifier, "o3de.action.file.open", 200);
        submenu(FileMenuIdentifier, RecentFilesMenuIdentifier, 300);
        separator(RecentFilesMenuIdentifier, 200);
        action(RecentFilesMenuIdentifier, "o3de.action.file.recent.clearAll", 300);
        separator(FileMenuIdentifier, 400);
        action(FileMenuIdentifier, "o3de.action.file.save", 500);
        action(FileMenuIdentifier, "o3de.action.file.saveAs", 600);
        action(FileMenuIdentifier, "o3de.action.file.saveLevelStatistics", 700);
        separator(FileMenuIdentifier, 800);
        action(FileMenuIdentifier, "o3de.action.project.new", 900);
        action(FileMenuIdentifier, "o3de.action.project.open", 1000);
        separator(FileMenuIdentifier, 1100);
        action(FileMenuIdentifier, "o3de.action.file.showLog", 1200);
        separator(FileMenuIdentifier, 1300);
        action(FileMenuIdentifier, "o3de.action.editor.exit", 1400);

        // Edit
        action(EditMenuIdentifier, "o3de.action.edit.undo", 100);
        action(EditMenuIdentifier, "o3de.action.edit.redo", 200);
        submenu(EditMenuIdentifier, EditModifyMenuIdentifier, 1800);
        submenu(EditModifyMenuIdentifier, EditModifySnapMenuIdentifier, 100);
        action(EditModifySnapMenuIdentifier, "o3de.action.edit.snap.toggleGridSnapping", 100);
        action(EditModifySnapMenuIdentifier, "o3de.action.edit.snap.toggleAngleSnapping", 200);
        submenu(EditModifyMenuIdentifier, EditModifyModesMenuIdentifier, 200);
        separator(EditMenuIdentifier, 1900);
        submenu(EditMenuIdentifier, EditSettingsMenuIdentifier, 2000);
        action(EditSettingsMenuIdentifier, "o3de.action.edit.globalPreferences", 100);
        action(EditSettingsMenuIdentifier, "o3de.action.edit.editorSettingsManager", 200);
        action(EditSettingsMenuIdentifier, "o3de.action.project.editSettings", 300);
        action(EditSettingsMenuIdentifier, "o3de.action.platform.editSettings", 400);

        submenu(EditMenuIdentifier, EntityCreationMenuIdentifier, 300);
        action(EntityCreationMenuIdentifier, k_entityCreate, 100);
        action(EditMenuIdentifier, "cee.action.entity.retry", 400);
        action(EditMenuIdentifier, k_entityCut, 500);
        action(EditMenuIdentifier, k_entityCopy, 600);
        action(EditMenuIdentifier, k_entityPaste, 700);
        action(EditMenuIdentifier, k_entityDuplicate, 800);
        action(EditMenuIdentifier, k_entityDelete, 900);
        action(EditModifySnapMenuIdentifier, CeeActions::ScaleSnap, 300);

        // Game
        submenu(GameMenuIdentifier, PlayGameMenuIdentifier, 100);
        action(PlayGameMenuIdentifier, "o3de.action.game.play", 100);
        action(PlayGameMenuIdentifier, "o3de.action.game.playMaximized", 200);
        action(GameMenuIdentifier, "o3de.action.game.simulate", 200);
        separator(GameMenuIdentifier, 300);
        separator(GameMenuIdentifier, 600);
        action(GameMenuIdentifier, "o3de.action.game.movePlayerAndCameraSeparately", 700);
        separator(GameMenuIdentifier, 800);
        submenu(GameMenuIdentifier, GameAudioMenuIdentifier, 900);
        action(GameAudioMenuIdentifier, "o3de.action.game.audio.stopAllSounds", 100);
        action(GameAudioMenuIdentifier, "o3de.action.game.audio.refresh", 200);
        separator(GameMenuIdentifier, 1000);
        submenu(GameMenuIdentifier, GameDebuggingMenuIdentifier, 1100);
        action(GameDebuggingMenuIdentifier, "o3de.action.game.debugging.errorDialog", 100);
        separator(GameDebuggingMenuIdentifier, 200);
        submenu(GameDebuggingMenuIdentifier, ToolBoxMacrosMenuIdentifier, 300);
        separator(ToolBoxMacrosMenuIdentifier, 200);
        action(ToolBoxMacrosMenuIdentifier, "o3de.action.game.debugging.toolboxMacros", 300);

        // Tools
        action(ToolsMenuIdentifier, "o3de.action.tools.luaEditor",
            m_actionManagerInterface->GenerateActionAlphabeticalSortKey("o3de.action.tools.luaEditor"));
        for (const auto& pane : m_mainWindow->GetPaneRegistry().Entries())
        {
            BindPaneActions(pane);
        }

        // View
        submenu(ViewMenuIdentifier, LayoutsMenuIdentifier, 100);
        action(LayoutsMenuIdentifier, "o3de.action.layout.componentEntityLayout", 100);
        separator(LayoutsMenuIdentifier, 200);
        separator(LayoutsMenuIdentifier, 400);
        action(LayoutsMenuIdentifier, "o3de.action.layout.save", 500);
        action(LayoutsMenuIdentifier, "o3de.action.layout.restoreDefault", 600);
        submenu(ViewMenuIdentifier, ViewportMenuIdentifier, 200);
        action(ViewportMenuIdentifier, "o3de.action.view.goToPosition", 100);
        action(ViewportMenuIdentifier, "o3de.action.view.centerOnSelection", 200);
        submenu(ViewportMenuIdentifier, GoToLocationMenuIdentifier, 300);
        submenu(ViewportMenuIdentifier, SaveLocationMenuIdentifier, 400);
        for (int index = 0; index < CeeActions::BookmarkCount; ++index)
        {
            const auto id = AZStd::string::format("o3de.action.view.bookmark[%d].", index);
            action(GoToLocationMenuIdentifier, id + "goTo", (index + 1) * 100);
            action(SaveLocationMenuIdentifier, id + "save", (index + 1) * 100);
        }
        separator(ViewportMenuIdentifier, 500);
        action(ViewMenuIdentifier, "o3de.action.view.refreshEditorStyle", 300);

        // Help
        widget(HelpMenuIdentifier, "o3de.widgetAction.help.searchDocumentation", 100);
        action(HelpMenuIdentifier, "o3de.action.help.tutorials", 200);
        submenu(HelpMenuIdentifier, HelpDocumentationMenuIdentifier, 300);
        action(HelpDocumentationMenuIdentifier, "o3de.action.help.documentation.o3de", 100);
        action(HelpDocumentationMenuIdentifier, "o3de.action.help.documentation.releasenotes", 300);
        submenu(HelpMenuIdentifier, HelpGameDevResourcesMenuIdentifier, 400);
        action(HelpGameDevResourcesMenuIdentifier, "o3de.action.help.resources.gamedevblog", 100);
        action(HelpGameDevResourcesMenuIdentifier, "o3de.action.help.resources.forums", 200);
        separator(HelpMenuIdentifier, 500);
        action(HelpMenuIdentifier, "o3de.action.help.abouto3de", 600);
        action(HelpMenuIdentifier, "o3de.action.help.welcome", 700);
        action(HelpDocumentationMenuIdentifier, k_helpApi, 400);
        action(HelpGameDevResourcesMenuIdentifier, k_helpGithub, 300);
        separator(ViewMenuIdentifier, 90000);
        action(ViewMenuIdentifier, k_workspaceSave, 91000);
        action(ViewMenuIdentifier, k_workspaceRestore, 92000);
        action(ViewMenuIdentifier, k_commandPalette, 94000);
        action(EntityOutlinerContextMenuIdentifier, "o3de.action.entity.rename", 70100);
        action(ViewportContextMenuIdentifier, "o3de.action.entityOutliner.findEntity", 80100);

        // Bind the entity pool into all three context menus (the native's sort-key layout:
        // create ~200, clipboard ~20k/30k, duplicate/delete ~40k, focus ~80k).
        for (const AZStd::string_view menuId :
             { EditorIdentifiers::EntityOutlinerContextMenuIdentifier,
               EditorIdentifiers::ViewportContextMenuIdentifier,
               EditorIdentifiers::InspectorEntityComponentContextMenuIdentifier })
        {
            const AZStd::string menu(menuId);
            submenu(menuId, EntityCreationMenuIdentifier, 200);
            m_menuManagerInterface->AddSeparatorToMenu(menu, 10000);
            m_menuManagerInterface->AddActionToMenu(menu, AZStd::string(k_entityCut), 20000);
            m_menuManagerInterface->AddActionToMenu(menu, AZStd::string(k_entityCopy), 21000);
            m_menuManagerInterface->AddActionToMenu(menu, AZStd::string(k_entityPaste), 22000);
            m_menuManagerInterface->AddSeparatorToMenu(menu, 30000);
            m_menuManagerInterface->AddActionToMenu(menu, AZStd::string(k_entityDuplicate), 40000);
            m_menuManagerInterface->AddActionToMenu(menu, AZStd::string(k_entityDelete), 40100);
            m_menuManagerInterface->AddSeparatorToMenu(menu, 70000);
            m_menuManagerInterface->AddActionToMenu(menu, AZStd::string(k_focusSelection), 80000);
        }
    }

    void CeeActionsHandler::OnPostActionManagerRegistrationHook()
    {
        // Registration bookmark for the acceptance log (P0-4): every handler connected to this
        // bus before TriggerRegistrationNotifications() has now registered.
        AZ_Printf("CrossEngineEditor", "ActionManager registration complete (CeeActionsHandler post-hook).\n");

        // Let the main window build its toolbar and wire dynamic menu content (P1-12/16).
        if (m_mainWindow)
        {
            auto* actions = AZ::Interface<AzToolsFramework::ActionManagerInternalInterface>::Get();
            auto* menus = AZ::Interface<AzToolsFramework::MenuManagerInternalInterface>::Get();
            m_mainWindow->OnActionManagerReady();
            auto* bar = m_mainWindow->addToolBar("Play Controls");
            bar->setObjectName("PlayControlsToolBar");
            bar->setMovable(false);
            bar->setFixedHeight(29);
            bar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            auto* spacer = new QWidget(bar);
            spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            bar->addWidget(spacer);
            bar->addSeparator();
            bar->addWidget(new QLabel("Play Controls", bar));
            auto* play = actions->GetAction("o3de.action.game.play");
            bar->addAction(play);
            if (auto* button = qobject_cast<QToolButton*>(bar->widgetForAction(play)))
            {
                button->setMenu(menus->GetMenu(AZStd::string(EditorIdentifiers::PlayGameMenuIdentifier)));
                button->setPopupMode(QToolButton::MenuButtonPopup);
            }
            bar->addSeparator();
            bar->addAction(actions->GetAction("o3de.action.game.simulate"));
            m_mainWindow->GetPaneRegistry().SetRegistrationCallback(
                [this](const QString& name) { RefreshPaneActions(name); });
        }

        // Prime the enable states once so the first menu opens honest.
        m_actionManagerInterface->TriggerActionUpdater(AZStd::string(CeeActions::SelectionUpdater));
        m_actionManagerInterface->TriggerActionUpdater(AZStd::string(CeeActions::PanelsUpdater));
    }

    void CeeActionsHandler::AfterEntitySelectionChanged(
        [[maybe_unused]] const AzToolsFramework::EntityIdList& newlySelectedEntities,
        [[maybe_unused]] const AzToolsFramework::EntityIdList& newlyDeselectedEntities)
    {
        m_mainWindow->UpdateSelectionStatus();
        m_actionManagerInterface->TriggerActionUpdater(AZStd::string(CeeActions::SelectionUpdater));
    }
} // namespace CrossEngineEditor
