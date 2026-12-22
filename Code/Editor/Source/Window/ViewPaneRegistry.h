/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#pragma once

#include <AzCore/std/containers/vector.h>
#include <AzCore/std/functional.h>
#include <AzToolsFramework/API/ViewPaneOptions.h>

#include <QObject>
#include <QString>
#include <QSet>

class QWidget;
namespace ads
{
    class CDockManager;
    class CDockWidget;
}

namespace CrossEngineEditor
{
    struct ViewPaneEntry
    {
        QString m_name; // EditorRequests key
        QString m_title;
        QString m_category;
        Qt::DockWidgetArea m_area;
        int m_sortKey;
        AZStd::function<QWidget*()> m_factory;
        bool m_openByDefault = true;
        QString m_tabWith;
        bool m_extension = false;
        AzToolsFramework::ViewPaneOptions m_options;
        //! Additional instances require a live object binding supplied by the caller.
        bool m_requiresBinding = false;

        QString DockName(const QString& instance = {}) const;
        bool UsesFactoryOnOpen(const QString& instance) const
        {
            return m_extension || (!instance.isEmpty() && !m_requiresBinding);
        }
    };

    //! ADS owns the containers. Factories live only as long as their registration.
    class ViewPaneRegistry final : public QObject
    {
    public:
        void SetManager(ads::CDockManager* manager);
        bool RegisterPane(ViewPaneEntry entry);
        bool RegisterExtension(const QString& name, const QString& category,
            const AzToolsFramework::ViewPaneOptions& options, const AZStd::function<QWidget*(QWidget*)>& factory);
        bool Unregister(const QString& name);
        void CreateDefaultDocks();
        void SetRegistrationCallback(AZStd::function<void(const QString&)> callback)
        {
            m_onRegistrationChanged = AZStd::move(callback);
        }

        [[nodiscard]] const AZStd::vector<ViewPaneEntry>& Entries() const { return m_entries; }
        [[nodiscard]] const ViewPaneEntry* Find(const QString& name) const;
        [[nodiscard]] ads::CDockWidget* Dock(const QString& name, const QString& instance = {}) const;
        ads::CDockWidget* EnsureDock(const QString& name, const QString& instance);
        QWidget* EnsureContent(const QString& name, const QString& instance = {});
        QWidget* Open(const QString& name, const QString& instance = {});
        bool Close(const QString& name, const QString& instance = {});
        bool CanCloseAll(const QSet<QString>& keepOpen = {}) const;
        void ReleaseClosedContents();

    private:
        ads::CDockWidget* CreateDock(const ViewPaneEntry& entry, const QString& instance);
        ads::CDockManager* m_manager = nullptr;
        AZStd::vector<ViewPaneEntry> m_entries;
        AZStd::function<void(const QString&)> m_onRegistrationChanged;
        bool m_initialized = false;
    };
} // namespace CrossEngineEditor
