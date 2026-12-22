/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#pragma once

#include <AzCore/std/smart_ptr/unique_ptr.h>
#include <QWidget>

class QModelIndex;

namespace AzToolsFramework
{
    class TreeViewState;

    namespace AssetBrowser
    {
        class AssetBrowserFilterModel;
        class AssetBrowserTreeView;
    }
}

namespace CrossEngineEditor
{
    class CeeAssetBrowserService;
    class EntityMirrorBridge;

    //! Each panel owns a proxy and selection. The application owns the source tree.
    class CeeAssetBrowserPanel : public QWidget
    {
    public:
        explicit CeeAssetBrowserPanel(
            CeeAssetBrowserService& service, EntityMirrorBridge* mirrorBridge, QWidget* parent = nullptr);
        ~CeeAssetBrowserPanel() override;

        void Refresh();
        void OpenOrAssignEntry(const QModelIndex& index);

    private:
        void ExpandRoot();

        CeeAssetBrowserService& m_service;
        EntityMirrorBridge* m_mirrorBridge = nullptr;
        AzToolsFramework::AssetBrowser::AssetBrowserFilterModel* m_filterModel = nullptr;
        AzToolsFramework::AssetBrowser::AssetBrowserTreeView* m_treeView = nullptr;
        AZStd::unique_ptr<AzToolsFramework::TreeViewState> m_treeState;
    };
}
