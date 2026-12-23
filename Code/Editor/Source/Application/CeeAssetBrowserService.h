// SPDX-License-Identifier: Apache-2.0 OR MIT
#pragma once

#include <AzCore/std/smart_ptr/shared_ptr.h>
#include <AzCore/std/smart_ptr/unique_ptr.h>
#include <AzToolsFramework/AssetBrowser/AssetBrowserBus.h>

namespace CrossEngineEditor
{
    class CeeRootEntry;
    class CeeAssetBrowserIconProvider;
    class IAssetSource;

    //! One model for all CEE panels, pickers and property editors. The backend
    //! supplies files only. No Asset Processor connection or product database.
    class CeeAssetBrowserService final
        : private AzToolsFramework::AssetBrowser::AssetBrowserComponentRequestBus::Handler
    {
    public:
        explicit CeeAssetBrowserService(IAssetSource& source);
        ~CeeAssetBrowserService() override;

        AzToolsFramework::AssetBrowser::AssetBrowserModel* GetAssetBrowserModel() override;
        bool AreEntriesReady() override;
        void PickAssets(AzToolsFramework::AssetBrowser::AssetSelectionModel& selection, QWidget* parent) override;
        AzQtComponents::StyledBusyLabel* GetStyledBusyLabel() override;
        void Refresh();
        void SourceFileSaved(const AZStd::string& path);

    private:
        void QueueRefresh();

        IAssetSource& m_source;
        AZStd::unique_ptr<CeeAssetBrowserIconProvider> m_icons;
        AZStd::unique_ptr<AzQtComponents::StyledBusyLabel> m_busy;
        AZStd::unique_ptr<AzToolsFramework::AssetBrowser::AssetBrowserModel> m_model;
        AZStd::shared_ptr<CeeRootEntry> m_root;
        bool m_ready = false;
        bool m_refreshing = false;
        bool m_refreshPending = false;
        bool m_refreshPosted = false;
        int m_pickerDepth = 0;
    };
}
