/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#pragma once

//! Registers the Sandbox menu hierarchy and independent editor extensions.

#include <AzCore/std/functional.h>
#include <AzCore/std/string/string.h>

#include <AzToolsFramework/ActionManager/ActionManagerRegistrationNotificationBus.h>
#include <AzToolsFramework/API/ToolsApplicationAPI.h>

class QToolBar;

namespace AzToolsFramework
{
    class ActionManagerInterface;
    class HotKeyManagerInterface;
    class MenuManagerInterface;
}

namespace CrossEngineEditor
{
    class EditorMainWindow;
    struct ViewPaneEntry;

    class CeeActionsHandler final
        : private AzToolsFramework::ActionManagerRegistrationNotificationBus::Handler
        , private AzToolsFramework::ToolsApplicationNotificationBus::Handler
    {
    public:
        explicit CeeActionsHandler(EditorMainWindow* mainWindow);
        ~CeeActionsHandler() override;

    private:
        // AzToolsFramework::ActionManagerRegistrationNotificationBus::Handler...
        void OnActionContextRegistrationHook() override;
        void OnActionUpdaterRegistrationHook() override;
        void OnActionRegistrationHook() override;
        void OnMenuBarRegistrationHook() override;
        void OnMenuRegistrationHook() override;
        void OnMenuBindingHook() override;
        void OnPostActionManagerRegistrationHook() override;

        // AzToolsFramework::ToolsApplicationNotificationBus::Handler...
        //! Keep the selection-sensitive entries' enable state honest (Ruler 2).
        void AfterEntitySelectionChanged(
            const AzToolsFramework::EntityIdList& newlySelectedEntities,
            const AzToolsFramework::EntityIdList& newlyDeselectedEntities) override;

        //! Register one action in the main-window context that delegates to a main-window
        //! operation (the single source of truth - the same path every menu uses).
        void RegisterMainWindowAction(
            const char* actionIdentifier, const char* name, const char* description, AZStd::function<void()> operation,
            const char* hotKey = nullptr);
        //! Selection-sensitive variant: also installs the enabled-state callback and adds the
        //! action to the selection updater.
        void RegisterSelectionSensitiveAction(
            const char* actionIdentifier, const char* name, const char* description, AZStd::function<void()> operation,
            const char* hotKey = nullptr);
        void RegisterPaneActions(const ViewPaneEntry& pane);
        void BindPaneActions(const ViewPaneEntry& pane);
        void RefreshPaneActions(const QString& name);
        QToolBar* m_toolsToolbar = nullptr;

        //! True when at least one entity is selected (enable state for the edit pool).
        static bool AnyEntitySelected();

        EditorMainWindow* m_mainWindow = nullptr;

        AzToolsFramework::ActionManagerInterface* m_actionManagerInterface = nullptr;
        AzToolsFramework::HotKeyManagerInterface* m_hotKeyManagerInterface = nullptr;
        AzToolsFramework::MenuManagerInterface* m_menuManagerInterface = nullptr;
    };
} // namespace CrossEngineEditor
