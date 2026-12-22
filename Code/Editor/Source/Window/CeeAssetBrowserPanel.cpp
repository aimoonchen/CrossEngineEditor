/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Window/CeeAssetBrowserPanel.h>

#include <Application/EntityMirrorBridge.h>

#include <Application/CeeAssetBrowserService.h>
#include <AzCore/StringFunc/StringFunc.h>
#include <AzCore/std/chrono/chrono.h>

#include <AzToolsFramework/AssetBrowser/Entries/AssetBrowserEntry.h>
#include <AzToolsFramework/AssetBrowser/AssetBrowserModel.h>
#include <AzToolsFramework/AssetBrowser/AssetBrowserFilterModel.h>
#include <AzToolsFramework/AssetBrowser/Search/SearchWidget.h>
#include <AzToolsFramework/AssetBrowser/Views/AssetBrowserTreeView.h>
#include <AzToolsFramework/UI/UICore/QTreeViewStateSaver.hxx>

// Vendor: AtomToolsFramework Document system request bus
#include "MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentSystemRequestBus.h"

#include <QHBoxLayout>
#include <QToolButton>
#include <QVBoxLayout>

namespace CrossEngineEditor
{
    CeeAssetBrowserPanel::CeeAssetBrowserPanel(
        CeeAssetBrowserService& service, EntityMirrorBridge* mirrorBridge, QWidget* parent)
        : QWidget(parent)
        , m_service(service)
        , m_mirrorBridge(mirrorBridge)
    {
        m_filterModel = aznew AzToolsFramework::AssetBrowser::AssetBrowserFilterModel(this, false);
        m_filterModel->setSourceModel(m_service.GetAssetBrowserModel());

        // Stock search composition (same as the native Asset Browser, AzAssetBrowserWindow.cpp):
        // the SearchWidget owns the composite filter, the filter model just consumes it.
        // Text filter only - CEE entries have no asset-database types to filter by. The
        // StringFilter matches on display name (Filter.cpp), which is all CEE entries carry.
        auto* searchWidget = new AzToolsFramework::AssetBrowser::SearchWidget(this);
        searchWidget->Setup(true, false);
        searchWidget->SetFilterInputInterval(AZStd::chrono::milliseconds(250)); // native value
        m_filterModel->SetFilter(searchWidget->GetFilter());

        connect(m_filterModel, &QAbstractItemModel::modelAboutToBeReset, this, [this]()
        {
            m_treeState = AzToolsFramework::TreeViewState::CreateTreeViewState();
            m_treeState->CaptureSnapshot(m_treeView);
        });
        m_treeView = new AzToolsFramework::AssetBrowser::AssetBrowserTreeView(this);
        m_treeView->setModel(m_filterModel); // asserts it's a FilterModel, sorts by name

        connect(m_filterModel, &QAbstractItemModel::modelReset, this, [this]()
        {
            if (m_treeState)
            {
                m_treeState->ApplySnapshot(m_treeView);
                m_treeState.reset();
            }
        });
        connect(m_treeView, &QTreeView::doubleClicked, this,
            [this](const QModelIndex& index) { OpenOrAssignEntry(index); });

        auto* refreshButton = new QToolButton(this);
        refreshButton->setObjectName(QStringLiteral("RefreshAssets"));
        refreshButton->setText(QStringLiteral("Refresh"));
        refreshButton->setToolTip(QStringLiteral("Re-enumerate the asset source"));
        connect(refreshButton, &QToolButton::clicked, this, [this]() { Refresh(); });

        auto* toolbar = new QHBoxLayout();
        toolbar->addWidget(searchWidget, 1);
        toolbar->addWidget(refreshButton);

        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addLayout(toolbar);
        layout->addWidget(m_treeView);

        ExpandRoot();
    }

    CeeAssetBrowserPanel::~CeeAssetBrowserPanel() = default;

    void CeeAssetBrowserPanel::Refresh()
    {
        m_service.Refresh();
    }

    void CeeAssetBrowserPanel::ExpandRoot()
    {
        // Keep the top-level "Assets" node expanded so the tree reads as a browser.
        const QModelIndex rootIndex = m_service.GetAssetBrowserModel()->index(0, 0);
        if (rootIndex.isValid())
        {
            m_treeView->expand(m_filterModel->mapFromSource(rootIndex));
        }
    }

    void CeeAssetBrowserPanel::OpenOrAssignEntry(const QModelIndex& index)
    {
        // Migration L1 (rbfx_migration.md §3.4 double-click open). The official index -> entry
        // pattern is internalPointer on the SOURCE index (AssetBrowserTreeView.cpp:716).
        const QModelIndex sourceIndex = m_filterModel->mapToSource(index);
        const auto* entry = sourceIndex.isValid()
            ? static_cast<const AzToolsFramework::AssetBrowser::AssetBrowserEntry*>(sourceIndex.internalPointer())
            : nullptr;
        if (entry == nullptr
            || entry->GetEntryType() != AzToolsFramework::AssetBrowser::AssetBrowserEntry::AssetEntryType::Source)
        {
            return; // folders just expand/collapse
        }

        const AZ::IO::Path fullPath = entry->GetFullPath();
        const AZStd::string path(fullPath.c_str());
        AZStd::string extension;
        if (!AZ::StringFunc::Path::GetExtension(path.c_str(), extension, false))
        {
            return;
        }

        if (azstricmp(extension.c_str(), "mdl") == 0 || azstricmp(extension.c_str(), "xml") == 0)
        {
            if (m_mirrorBridge)
            {
                m_mirrorBridge->SpawnAssetAtOrigin(path);
            }
            return;
        }
        // Material double-click opens the document (AtomToolsDocumentSystemRequestBus).
        if (azstricmp(extension.c_str(), "mat") == 0 || azstricmp(extension.c_str(), "material") == 0)
        {
            AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Broadcast(
                &AtomToolsFramework::AtomToolsDocumentSystemRequestBus::Events::OpenDocument, path);
            return;
        }
        if (azstricmp(extension.c_str(), "ani") == 0)
        {
            // TODO: Animation document (v2).
            return;
        }

        // Anything else has no open action in v1; say so on the Console trace panel.
        AZ_Warning("CrossEngineEditor", false,
            "AssetBrowser double-click: no open action for .%s yet (v1 spawns .mdl/.xml, opens .mat/.material).",
            extension.c_str());
    }
} // namespace CrossEngineEditor
