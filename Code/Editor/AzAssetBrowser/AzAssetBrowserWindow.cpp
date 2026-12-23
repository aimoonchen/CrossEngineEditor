/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "AzAssetBrowserWindow.h"
#include "ui_AzAssetBrowserWindow.h"

#include <QApplication>
#include <QFileInfo>
#include <QTimer>
#include <QResizeEvent>
#include <QStyle>
#include <algorithm>

// AzToolsFramework
#include <AzCore/Console/IConsole.h>
#include <AzToolsFramework/API/ToolsApplicationAPI.h>
#include <AzCore/StringFunc/StringFunc.h>
#include <AzToolsFramework/UI/UICore/QTreeViewStateSaver.hxx>
#include <AzToolsFramework/AssetBrowser/AssetBrowserEntry.h>
#include <AzToolsFramework/AssetBrowser/AssetBrowserModel.h>
#include <AzToolsFramework/AssetBrowser/Search/SearchWidget.h>
#include <AzToolsFramework/AssetBrowser/AssetBrowserListModel.h>
#include <AzToolsFramework/AssetBrowser/AssetBrowserFilterModel.h>
#include <AzToolsFramework/AssetBrowser/AssetBrowserThumbnailViewProxyModel.h>
#include <AzToolsFramework/AssetBrowser/Entries/AssetBrowserEntryUtils.h>
#include <AzToolsFramework/AssetBrowser/Views/AssetBrowserTreeView.h>
#include <AzToolsFramework/AssetBrowser/Favorites/AssetBrowserFavoritesView.h>

// AzQtComponents
#include <AzQtComponents/Utilities/QtWindowUtilities.h>
#include <AzQtComponents/Components/Widgets/AssetFolderThumbnailView.h>
#include <AzQtComponents/Components/Widgets/AssetFolderTableView.h>

AZ_CVAR_API_EXTERNED(AZTF_API, bool, ed_useNewAssetBrowserListView);

AZ_CVAR(bool, ed_useWIPAssetBrowserDesign, true, nullptr, AZ::ConsoleFunctorFlags::Null, "Use the in-progress new Asset Browser design");

//! When the Asset Browser window is resized to be less than this many pixels in width
//! the layout changes to accomodate its narrow state better. See AzAssetBrowserWindow::SetNarrowMode
static constexpr int s_narrowModeThreshold = 700;
static constexpr int MinimumWidth = 328;

using namespace AzToolsFramework::AssetBrowser;

namespace
{
    inline QString FromStdString(AZStd::string_view string)
    {
        return QString::fromUtf8(string.data(), static_cast<int>(string.size()));
    }

    void SetupSourceSearch(SearchWidget& search)
    {
        // Use the original selector and its OR filter. These are source
        // extensions, independent of Asset Processor product registrations.
        search.Setup(true, false, true);
        search.GetFilter()->AddFilter(search.GetTypesFilter());
        const auto add = [&search](const QString& label, const QStringList& extensions)
        {
            auto filter = QSharedPointer<CustomFilter>::create([extensions](const AssetBrowserEntry* entry)
            {
                return entry->GetEntryType() == AssetBrowserEntry::AssetEntryType::Source &&
                    extensions.contains(QFileInfo(FromStdString(entry->GetName())).suffix(), Qt::CaseInsensitive);
            });
            filter->SetName(label);
            AzQtComponents::SearchTypeFilter option;
            option.displayName = label;
            option.metadata = QVariant::fromValue(FilterConstType(filter));
            search.AddTypeFilter(option);
        };
        add(QObject::tr("Audio"), { "wav", "ogg", "mp3", "flac" });
        add(QObject::tr("Font"), { "ttf", "otf" });
        add(QObject::tr("Godot Resource"), { "tres", "res" });
        add(QObject::tr("Image"), { "png", "jpg", "jpeg", "bmp", "tga", "dds", "ktx", "ktx2", "svg", "webp" });
        add(QObject::tr("JSON"), { "json" });
        add(QObject::tr("Material"), { "material", "mat", "mtl" });
        add(QObject::tr("Model"), { "fbx", "gltf", "glb", "mdl", "blend", "obj" });
        add(QObject::tr("Scene"), { "scene", "tscn", "scn", "lbp", "prefab" });
        add(QObject::tr("Script"), { "lua", "as", "py", "gd", "cs" });
        add(QObject::tr("Shader"), { "hlsl", "glsl", "vert", "frag", "comp", "spirv", "gdshader" });
    }
}

namespace AzToolsFramework
{
    namespace AssetBrowser
    {
        static constexpr const char* MenuIcon = ":/Menu/menu.svg";
    } // namespace AssetBrowser
} // namespace AzToolsFramework

class ListenerForShowAssetEditorEvent
    : public QObject
    , private AzToolsFramework::EditorEvents::Bus::Handler
    , private AssetBrowserInteractionNotificationBus::Handler
{
public:
    ListenerForShowAssetEditorEvent(QObject* parent, const SourceFileCreatorDetails* creator)
        : QObject(parent)
        , m_creator(creator ? *creator : SourceFileCreatorDetails{})
    {
        AzToolsFramework::EditorEvents::Bus::Handler::BusConnect();
        AssetBrowserInteractionNotificationBus::Handler::BusConnect();
    }

    ~ListenerForShowAssetEditorEvent() override
    {
        AssetBrowserInteractionNotificationBus::Handler::BusDisconnect();
        AzToolsFramework::EditorEvents::Bus::Handler::BusDisconnect();
    }

    // Favorites send the search widget's parent. Route to that specific dock.
    void SelectAsset(QWidget* caller, const AZStd::string& path) override
    {
        SelectInBrowser(caller, path, false);
    }

    void SelectFolderAsset(QWidget* caller, const AZStd::string& path) override
    {
        SelectInBrowser(caller, path, true);
    }

    static void SelectInBrowser(QWidget* caller, const AZStd::string& path, bool folder)
    {
        for (auto* widget = caller; widget; widget = widget->parentWidget())
        {
            if (auto* browser = qobject_cast<AzAssetBrowserWindow*>(widget))
            {
                browser->SelectAsset(FromStdString(path), folder);
                return;
            }
        }
    }

    void SelectAsset(const QString& assetPath) override
    {
        AzToolsFramework::OpenViewPane("AssetBrowserDock");

        AzAssetBrowserWindow* assetBrowser = AzToolsFramework::GetViewPaneWidget<AzAssetBrowserWindow>("AssetBrowserDock");
        if (assetBrowser)
        {
            AzQtComponents::bringWindowToTop(assetBrowser);

            assetBrowser->SelectAsset(assetPath);
        }
    }

    void AddSourceFileCreators(const char* path, const AZ::Uuid&, SourceFileCreatorList& creators) override
    {
        const QFileInfo directory(QString::fromUtf8(path));
        if (m_creator.m_creator && directory.isDir() && directory.isWritable())
        {
            creators.push_back(m_creator);
        }
    }

private:
    SourceFileCreatorDetails m_creator;
};



AzAssetBrowserWindow::AzAssetBrowserWindow(QWidget* parent)
    : QWidget(parent)
    , m_ui(new Ui::AzAssetBrowserWindowClass())
    , m_filterModel(new AzToolsFramework::AssetBrowser::AssetBrowserFilterModel())
    , m_listModel(new AzToolsFramework::AssetBrowser::AssetBrowserListModel())
{
    m_ui->setupUi(this);
    SetupSourceSearch(*m_ui->m_searchWidget);

    CreateToolsMenu();

    namespace AzAssetBrowser = AzToolsFramework::AssetBrowser;

    AzAssetBrowser::AssetBrowserComponentRequestBus::BroadcastResult(
        m_assetBrowserModel, &AzAssetBrowser::AssetBrowserComponentRequests::GetAssetBrowserModel);
    AZ_Assert(m_assetBrowserModel, "Failed to get filebrowser model");
    m_filterModel->setSourceModel(m_assetBrowserModel);
    m_filterModel->SetFilter(m_ui->m_searchWidget->GetFilter());

    m_ui->m_assetBrowserListViewWidget->setVisible(false);
    m_ui->m_toolsMenuButton->setVisible(false);
    m_ui->m_searchWidget->SetFilterInputInterval(AZStd::chrono::milliseconds(250));

    // Use our button container so it spans the entire AssetBrowser and not just the search widget.
    m_ui->m_searchWidget->UseAlternativeButtonContainer(m_ui->containerLayout);

    connect(m_ui->RefreshAssets, &QToolButton::clicked, this, &AzAssetBrowserWindow::RefreshAssets);
    m_ui->RefreshAssets->setIcon(QIcon(":/stylesheet/img/logging/reset.svg"));
    m_ui->RefreshAssets->setAccessibleName(m_ui->RefreshAssets->text());
    m_ui->horizontalLayout->setAlignment(m_ui->RefreshAssets, Qt::AlignTop);

    this->setMinimumWidth(MinimumWidth);

    m_ui->m_assetBrowserFavoritesWidget->SetSearchWidget(m_ui->m_searchWidget);

    connect(m_ui->m_searchWidget, &AzQtComponents::FilteredSearchWidget::TypeFilterChanged, this, &AzAssetBrowserWindow::OnFilterCriteriaChanged);
    connect(
        m_ui->m_assetBrowserTreeViewWidget,
        &AssetBrowserTreeView::selectionChangedSignal,
        this,
        &AzAssetBrowserWindow::SelectionChanged);
    connect(m_ui->m_thumbnailView,
        &AssetBrowserThumbnailView::selectionChangedSignal,
        this,
        &AzAssetBrowserWindow::SelectionChanged);
    connect(
        m_ui->m_tableView,
        &AssetBrowserTableView::selectionChangedSignal,
        this,
        &AzAssetBrowserWindow::SelectionChanged);

    connect(m_ui->m_searchWidget, &SearchWidget::addFavoriteEntriesPressed, this, &AzAssetBrowserWindow::AddFavoriteEntriesButtonPressed);
    connect(
        m_ui->m_searchWidget,
        &SearchWidget::addFavoriteSearchPressed,
        this,
        [this]()
        {
            AddFavoriteSearchButtonPressed();
        }
    );

    if (ed_useNewAssetBrowserListView)
    {
        m_ui->m_toolsMenuButton->setVisible(true);
        m_ui->m_toolsMenuButton->setEnabled(true);
        m_ui->m_toolsMenuButton->setAutoRaise(true);
        m_ui->m_toolsMenuButton->setIcon(QIcon(AzAssetBrowser::MenuIcon));

        m_listModel->setFilterRole(Qt::DisplayRole);
        m_listModel->setSourceModel(m_filterModel.data());
        m_listModel->setDynamicSortFilter(true);
        m_ui->m_assetBrowserListViewWidget->setModel(m_listModel.data());

        m_createMenu = new QMenu("Create New Asset Menu", this);
        m_ui->m_createButton->setMenu(m_createMenu);
        m_ui->m_createButton->setEnabled(false);
        m_ui->m_createButton->setToolTip(tr("Select a folder with registered asset creators"));
        m_ui->m_createButton->setAutoRaise(true);
        m_ui->m_createButton->setPopupMode(QToolButton::InstantPopup);

        connect(m_createMenu, &QMenu::aboutToShow, this, &AzAssetBrowserWindow::AddCreateMenu);

        connect(m_filterModel.data(), &AzAssetBrowser::AssetBrowserFilterModel::filterChanged,
            this, &AzAssetBrowserWindow::UpdateWidgetAfterFilter);

        connect(m_ui->m_assetBrowserListViewWidget->selectionModel(), &QItemSelectionModel::currentChanged,
            this, &AzAssetBrowserWindow::CurrentIndexChangedSlot);

        connect(
            m_ui->m_assetBrowserListViewWidget->selectionModel(),
            &QItemSelectionModel::selectionChanged,
            this,
            [this](const QItemSelection& selected, const QItemSelection& deselected)
            {
                Q_UNUSED(deselected);
                if (selected.indexes().size() > 0)
                {
                    CurrentIndexChangedSlot(selected.indexes()[0]);
                }
                AddCreateMenu();
            });

        connect(m_ui->m_assetBrowserListViewWidget, &QAbstractItemView::doubleClicked,
            this, &AzAssetBrowserWindow::DoubleClickedItem);

        connect(m_ui->m_assetBrowserListViewWidget, &AzAssetBrowser::AssetBrowserListView::ClearStringFilter,
            m_ui->m_searchWidget, &AzAssetBrowser::SearchWidget::ClearStringFilter);

        connect(m_ui->m_assetBrowserListViewWidget, &AzAssetBrowser::AssetBrowserListView::ClearTypeFilter,
            m_ui->m_searchWidget, &AzAssetBrowser::SearchWidget::ClearTypeFilter);

        m_ui->m_assetBrowserListViewWidget->SetIsAssetBrowserMainView();
        connect(m_ui->m_assetBrowserListViewWidget->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &AzAssetBrowserWindow::SelectionChanged);

        connect(
            m_ui->m_thumbnailView,
            &AssetBrowserThumbnailView::entryDoubleClicked,
            this,
            [this](const AssetBrowserEntry* entry)
            {
                OnDoubleClick(entry);
            });

        connect(
            m_ui->m_thumbnailView,
            &AssetBrowserThumbnailView::showInFolderTriggered,
            this,
            [this](const AssetBrowserEntry* entry)
            {
                if (entry && entry->GetEntryType() == AssetBrowserEntry::AssetEntryType::Product)
                {
                    entry = entry->GetParent();
                }

                if (!entry || !entry->GetParent())
                {
                    return;
                }

                m_ui->m_searchWidget->ClearStringFilter();

                QModelIndex indexForEntry;
                m_assetBrowserModel->GetEntryIndex(const_cast<AssetBrowserEntry*>(entry->GetParent()), indexForEntry);

                if (!indexForEntry.isValid())
                {
                    return;
                }

                auto targetIndex = m_filterModel.data()->mapFromSource(indexForEntry);
                m_ui->m_assetBrowserTreeViewWidget->SetShowIndexAfterUpdate(targetIndex);
            });
    }

    connect(m_ui->m_tableView, &AssetBrowserTableView::entryDoubleClicked,
        this,
        [this](const AssetBrowserEntry* entry)
        {
            OnDoubleClick(entry);
        });

    connect(m_ui->m_assetBrowserFavoritesWidget, &AssetBrowserFavoritesView::setFavoritesWindowHeight,
        this,
        &AzAssetBrowserWindow::SetFavoritesWindowHeight);

    if (!ed_useWIPAssetBrowserDesign)
    {
        m_ui->m_breadcrumbsWrapper->hide();
        m_ui->m_middleStackWidget->hide();
        m_ui->m_treeViewButton->hide();
        m_ui->m_thumbnailViewButton->hide();
        m_ui->m_tableViewButton->hide();
        m_ui->m_createButton->hide();
        m_ui->m_searchWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        m_ui->m_assetBrowserFavoritesWidget->hide();
    }

    m_ui->horizontalLayout->setAlignment(m_ui->m_toolsMenuButton, Qt::AlignTop);
    m_ui->horizontalLayout->setAlignment(m_ui->m_treeViewButton, Qt::AlignTop);
    m_ui->horizontalLayout->setAlignment(m_ui->m_tableViewButton, Qt::AlignTop);
    m_ui->horizontalLayout->setAlignment(m_ui->m_thumbnailViewButton, Qt::AlignTop);
    m_ui->horizontalLayout->setAlignment(m_ui->m_breadcrumbsWrapper, Qt::AlignTop);
    m_ui->horizontalLayout->setAlignment(m_ui->m_createButton, Qt::AlignTop);
    m_ui->horizontalLayout->setAlignment(m_ui->framePreCreate, Qt::AlignTop);
    m_ui->horizontalLayout->setAlignment(m_ui->framePostCreate, Qt::AlignTop);
    m_ui->horizontalLayout->setAlignment(m_ui->frame, Qt::AlignTop);

    m_ui->m_breadcrumbsLayout->insertWidget(0, m_ui->m_pathBreadCrumbs->createSeparator());
    m_ui->m_breadcrumbsLayout->insertWidget(0, m_ui->m_pathBreadCrumbs->createBackForwardToolBar());

    connect(m_ui->m_pathBreadCrumbs, &AzQtComponents::BreadCrumbs::linkClicked, this, [this](const QString& path) {
        m_ui->m_assetBrowserTreeViewWidget->SelectFolder(path.toUtf8().constData());
    });
    connect(m_ui->m_pathBreadCrumbs, &AzQtComponents::BreadCrumbs::pathChanged, this, &AzAssetBrowserWindow::BreadcrumbsPathChangedSlot);
    connect(m_ui->m_pathBreadCrumbs, &AzQtComponents::BreadCrumbs::pathEdited, this, [this](const QString& path) {
        const auto* entry = m_ui->m_assetBrowserTreeViewWidget->GetEntryByPath(path);
        const auto* folderEntry = AzToolsFramework::AssetBrowser::Utils::FolderForEntry(entry);
        if (folderEntry)
        {
            // No need to select the folder ourselves, callback from Breadcrumbs will take care of that
            m_ui->m_pathBreadCrumbs->pushFullPath(FromStdString(folderEntry->GetFullPath()), FromStdString(folderEntry->GetVisiblePath()));
        }
    });

    connect(m_ui->m_thumbnailViewButton, &QAbstractButton::clicked, this, [this] { SetCurrentMode(AssetBrowserMode::ThumbnailView); });
    connect(m_ui->m_tableViewButton, &QAbstractButton::clicked, this, [this] { SetCurrentMode(AssetBrowserMode::TableView); });
    connect(m_ui->m_treeViewButton, &QAbstractButton::clicked, this, [this] { SetCurrentMode(AssetBrowserMode::ListView); });

    m_ui->m_assetBrowserTreeViewWidget->setModel(m_filterModel.data());
    m_ui->m_thumbnailView->SetAssetTreeView(m_ui->m_assetBrowserTreeViewWidget);
    m_ui->m_tableView->SetAssetTreeView(m_ui->m_assetBrowserTreeViewWidget);

    connect(m_filterModel.data(), &AzAssetBrowser::AssetBrowserFilterModel::filterChanged, this,
        [this]()
        {
            const bool hasFilter = !m_ui->m_searchWidget->GetFilterString().isEmpty();
            const bool selectFirstFilteredIndex = false;
            auto* tree = m_ui->m_assetBrowserTreeViewWidget;
            tree->UpdateAfterFilter(hasFilter, selectFirstFilteredIndex);
            if (!hasFilter && !m_pendingSelection.isEmpty())
            {
                const auto path = m_pendingSelection.toUtf8();
                m_pendingSelection.clear();
                if (m_selectFolder)
                {
                    tree->SelectFolder(path.constData());
                }
                else
                {
                    tree->SelectFileAtPath(path.constData());
                }
            }
        });

    connect(m_ui->m_assetBrowserTreeViewWidget->selectionModel(), &QItemSelectionModel::currentChanged,
        this, &AzAssetBrowserWindow::CurrentIndexChangedSlot);

    connect(
        m_ui->m_assetBrowserTreeViewWidget->selectionModel(),
        &QItemSelectionModel::selectionChanged,
        this,
        [this](const QItemSelection& selected, const QItemSelection& deselected)
        {
            Q_UNUSED(deselected);
            if (selected.indexes().size() > 0)
            {
                CurrentIndexChangedSlot(selected.indexes()[0]);
            }
            else
            {
                UpdateBreadcrumbs(nullptr);
            }
            AddCreateMenu();
        });

    connect(m_ui->m_assetBrowserTreeViewWidget, &QAbstractItemView::doubleClicked, this, &AzAssetBrowserWindow::DoubleClickedItem);

    connect(m_ui->m_assetBrowserTreeViewWidget, &AzAssetBrowser::AssetBrowserTreeView::ClearStringFilter,
        m_ui->m_searchWidget, &AzAssetBrowser::SearchWidget::ClearStringFilter);

    connect(m_ui->m_assetBrowserTreeViewWidget, &AzAssetBrowser::AssetBrowserTreeView::ClearTypeFilter,
        m_ui->m_searchWidget, &AzAssetBrowser::SearchWidget::ClearTypeFilter);

    connect(
        m_assetBrowserModel,
        &AzAssetBrowser::AssetBrowserModel::RequestOpenItemForEditing,
        this,
        [this](const QModelIndex& index)
        {
            // If multiple AssetBrowsers are open, only the focused browser should perform the rename.
            QWidget* focusWidget = QApplication::focusWidget();
            if (!isAncestorOf(focusWidget))
            {
                return;
            }

            if (m_ui->m_thumbnailView->GetThumbnailActiveView())
            {
                m_ui->m_thumbnailView->OpenItemForEditing(index);
            }
            else if (m_ui->m_tableView->GetTableViewActive())
            {
                m_ui->m_tableView->OpenItemForEditing(index);
            }
            m_ui->m_assetBrowserTreeViewWidget->OpenItemForEditing(index);
        });

    connect(this, &AzAssetBrowserWindow::SizeChangedSignal,
        m_ui->m_assetBrowserListViewWidget, &AzAssetBrowser::AssetBrowserListView::UpdateSizeSlot);

    m_ui->m_assetBrowserTreeViewWidget->SetIsAssetBrowserMainView();
    m_ui->m_thumbnailView->SetIsAssetBrowserMainView();
    m_ui->m_tableView->SetIsAssetBrowserMainView();

    // Preserve the tree independently for each dock across a backend refresh.
    auto* tree = m_ui->m_assetBrowserTreeViewWidget;
    auto snapshot = AzToolsFramework::TreeViewState::CreateTreeViewState();
    connect(m_assetBrowserModel, &QAbstractItemModel::modelAboutToBeReset, this, [tree, state = snapshot.get()]
    {
        state->CaptureSnapshot(tree);
        AssetBrowserPreviewRequestBus::Broadcast(&AssetBrowserPreviewRequest::ClearPreview);
    });
    connect(m_assetBrowserModel, &QAbstractItemModel::modelReset, this, [tree, state = AZStd::move(snapshot)]
    {
        state->ApplySnapshot(tree);
    });
}

AzAssetBrowserWindow::~AzAssetBrowserWindow()
{
    m_ui->m_assetBrowserTreeViewWidget->SaveState();
}

void AzAssetBrowserWindow::AddCreateMenu()
{
    using namespace AzToolsFramework::AssetBrowser;
    if (!m_createMenu)
    {
        return;
    }
    m_createMenu->clear();
    m_ui->m_createButton->setEnabled(false);

    // An inactive ADS tab hides both views. Use the view mode to select
    // the model, including when restoring a selection on a hidden tab.
    const auto selectedAssets = m_ui->m_assetBrowserListViewWidget->isHidden()
        ? m_ui->m_assetBrowserTreeViewWidget->GetSelectedAssets()
        : m_ui->m_assetBrowserListViewWidget->GetSelectedAssets();
    const AssetBrowserEntry* entry = selectedAssets.empty() ? nullptr : selectedAssets.front();
    if (!entry || selectedAssets.size() != 1)
    {
        return;
    }

    if (entry->GetEntryType() == AssetBrowserEntry::AssetEntryType::Product)
    {
        entry = entry->GetParent();
        if (!entry)
        {
            return;
        }
    }
    const auto fullFilePath = entry->GetFullPath();
    const QFileInfo selected(FromStdString(fullFilePath));
    const QFileInfo directory(selected.isDir() ? selected.absoluteFilePath() : selected.absolutePath());
    if (!selected.exists() || !directory.isDir() || !directory.isWritable())
    {
        return;
    }
    const AZStd::string folderPath(directory.absoluteFilePath().toUtf8().constData());

    AZ::Uuid sourceID = AZ::Uuid::CreateNull();
    SourceFileCreatorList creators;
    AssetBrowserInteractionNotificationBus::Broadcast(
        &AssetBrowserInteractionNotificationBus::Events::AddSourceFileCreators, folderPath.c_str(), sourceID, creators);
    if (!creators.empty())
    {
        for (const SourceFileCreatorDetails& creatorDetails : creators)
        {
            if (creatorDetails.m_creator)
            {
                auto* action = m_createMenu->addAction(
                    creatorDetails.m_iconToUse,
                    tr("New ") + tr(creatorDetails.m_displayText.c_str()),
                    [this, sourceID, fullFilePath, folderPath, creatorDetails]()
                    {
                        // The original folder creator appends "/New Folder".
                        // CEE has no Asset Processor to notify us of its creation.
                        if (creatorDetails.m_identifier == "Folder_Creator")
                        {
                            creatorDetails.m_creator(folderPath, sourceID);
                            QTimer::singleShot(0, this, &AzAssetBrowserWindow::RefreshAssets);
                        }
                        else
                        {
                            creatorDetails.m_creator(fullFilePath, sourceID);
                        }
                    });
                action->setData(FromStdString(creatorDetails.m_identifier));
            }
        }
    }
    m_ui->m_createButton->setEnabled(!m_createMenu->isEmpty());
}

QObject* AzAssetBrowserWindow::createListenerForShowAssetEditorEvent(QObject* parent, const SourceFileCreatorDetails* creator)
{
    auto* listener = new ListenerForShowAssetEditorEvent(parent, creator);

    // the listener is attached to the parent and will get cleaned up then
    return listener;
}

bool AzAssetBrowserWindow::ViewWidgetBelongsTo(QWidget* viewWidget)
{
    return m_ui->m_assetBrowserTreeViewWidget == viewWidget ||
        m_ui->m_assetBrowserListViewWidget == viewWidget ||
        m_ui->m_thumbnailView == viewWidget ||
        m_ui->m_tableView == viewWidget;
}

void AzAssetBrowserWindow::resizeEvent(QResizeEvent* resizeEvent)
{
    SetNarrowMode(resizeEvent->size().width() < s_narrowModeThreshold);
    emit SizeChangedSignal(resizeEvent->size().width());
    QWidget::resizeEvent(resizeEvent);
}

void AzAssetBrowserWindow::CreateToolsMenu()
{
    if (m_toolsMenu != nullptr)
    {
        return;
    }

    m_toolsMenu = new QMenu("Asset Browser Mode Selection", this);
    m_ui->m_toolsMenuButton->setMenu(m_toolsMenu);
    m_ui->m_toolsMenuButton->setPopupMode(QToolButton::InstantPopup);

    if (ed_useWIPAssetBrowserDesign)
    {
        auto* openNewAction = new QAction(tr("Open Another Asset Browser"), this);
        openNewAction->setObjectName(QStringLiteral("OpenAnotherAssetBrowser"));
        connect(openNewAction, &QAction::triggered, this, &AzAssetBrowserWindow::OpenAnotherBrowser);
        m_toolsMenu->addAction(openNewAction);

        m_toolsMenu->addSeparator();
        auto* expandAllAction = new QAction(tr("Expand All"), this);
        connect(expandAllAction, &QAction::triggered, this, [this] { m_ui->m_assetBrowserTreeViewWidget->expandAll(); });
        m_toolsMenu->addAction(expandAllAction);

        auto* collapseAllAction = new QAction(tr("Collapse All"), this);
        connect(collapseAllAction, &QAction::triggered, this, [this] { m_ui->m_assetBrowserTreeViewWidget->collapseAll(); });
        m_toolsMenu->addAction(collapseAllAction);

        m_toolsMenu->addSeparator();
        auto* projectSourceAssets = new QAction(tr("Hide Engine Folders"), this);
        projectSourceAssets->setCheckable(true);
        projectSourceAssets->setChecked(true);
        connect(projectSourceAssets, &QAction::triggered, this,
            [this, projectSourceAssets]
            {
                m_ui->m_searchWidget->ToggleEngineFilter(projectSourceAssets->isChecked());
            });
        m_toolsMenu->addAction(projectSourceAssets);
        m_ui->m_searchWidget->ToggleEngineFilter(projectSourceAssets->isChecked());

        auto* unusableProductAssets = new QAction(tr("Hide Unusable Product Assets"), this);
        unusableProductAssets->setCheckable(true);
        unusableProductAssets->setChecked(true);
        connect(
            unusableProductAssets,
            &QAction::triggered,
            this,
            [this, unusableProductAssets]
            {
                m_ui->m_searchWidget->ToggleUnusableProductsFilter(unusableProductAssets->isChecked());
            });
        m_toolsMenu->addAction(unusableProductAssets);
        m_ui->m_searchWidget->ToggleUnusableProductsFilter(unusableProductAssets->isChecked());

        m_ui->m_searchWidget->AddFolderFilter();

        m_assetBrowserDisplayState = AzToolsFramework::AssetBrowser::AssetBrowserDisplayState::TreeViewMode;
        m_ui->m_assetBrowserListViewWidget->setVisible(false);
        m_ui->m_assetBrowserTreeViewWidget->setVisible(true);
        m_ui->m_thumbnailView->SetThumbnailActiveView(true);
        m_ui->m_tableView->SetTableViewActive(false);
    }
    else
    {
        m_listViewMode = new QAction(tr("List View"), this);
        m_listViewMode->setCheckable(true);
        connect(m_listViewMode, &QAction::triggered, this, &AzAssetBrowserWindow::SetListViewMode);
        m_toolsMenu->addAction(m_listViewMode);

        m_treeViewMode = new QAction(tr("Tree View"), this);
        m_treeViewMode->setCheckable(true);
        connect(m_treeViewMode, &QAction::triggered, this, &AzAssetBrowserWindow::SetTreeViewMode);
        m_toolsMenu->addAction(m_treeViewMode);

        connect(m_toolsMenu, &QMenu::aboutToShow, this, &AzAssetBrowserWindow::UpdateDisplayInfo);

        UpdateDisplayInfo();
    }
}

void AzAssetBrowserWindow::UpdateDisplayInfo()
{
    namespace AzAssetBrowser = AzToolsFramework::AssetBrowser;

    if (m_toolsMenu == nullptr)
    {
        return;
    }

    m_treeViewMode->setChecked(false);
    m_listViewMode->setChecked(false);

    switch (m_assetBrowserDisplayState)
    {
    case AzAssetBrowser::AssetBrowserDisplayState::TreeViewMode:
        {
            m_treeViewMode->setChecked(true);
            break;
        }
    case AzAssetBrowser::AssetBrowserDisplayState::ListViewMode:
        {
            m_listViewMode->setChecked(true);
            break;
        }
    }
}

void AzAssetBrowserWindow::SetNarrowMode(bool narrow)
{
    if (m_inNarrowMode == narrow)
    {
        return;
    }

    // In narrow mode, breadcrumbs are below the search bar and view switching buttons
    m_inNarrowMode = narrow;
    if (narrow)
    {
        m_ui->scrollAreaVerticalLayout->insertWidget(1, m_ui->m_breadcrumbsWrapper);
        m_ui->m_searchWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        m_ui->m_breadcrumbsWrapper->setContentsMargins(0, 0, 0, 5);
    }
    else
    {
        m_ui->horizontalLayout->insertWidget(7, m_ui->m_breadcrumbsWrapper);
        m_ui->m_breadcrumbsWrapper->setContentsMargins(0, 0, 0, 0);
        m_ui->horizontalLayout->setAlignment(m_ui->m_breadcrumbsWrapper, Qt::AlignTop);

        // Once we fully move to new design this cvar will be gone and the condition can be deleted
        if (ed_useWIPAssetBrowserDesign)
        {
            m_ui->m_searchWidget->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
        }
    }
}

void AzAssetBrowserWindow::SetTreeViewMode()
{
    namespace AzAssetBrowser = AzToolsFramework::AssetBrowser;

    m_assetBrowserDisplayState = AzAssetBrowser::AssetBrowserDisplayState::TreeViewMode;

    if (!m_ui->m_assetBrowserListViewWidget->isHidden())
    {
        m_ui->m_assetBrowserListViewWidget->setVisible(false);
        m_ui->m_leftsplitter->show();
        m_ui->m_assetBrowserTreeViewWidget->setVisible(true);
    }
}

void AzAssetBrowserWindow::SetListViewMode()
{
    namespace AzAssetBrowser = AzToolsFramework::AssetBrowser;

    m_assetBrowserDisplayState = AzAssetBrowser::AssetBrowserDisplayState::ListViewMode;
    UpdateWidgetAfterFilter();
}


void AzAssetBrowserWindow::UpdateWidgetAfterFilter()
{
    namespace AzAssetBrowser = AzToolsFramework::AssetBrowser;

    const bool hasFilter = !m_ui->m_searchWidget->GetFilterString().isEmpty();
    if (m_assetBrowserDisplayState == AzAssetBrowser::AssetBrowserDisplayState::ListViewMode)
    {
        m_ui->m_assetBrowserListViewWidget->setVisible(hasFilter);
        m_ui->m_leftsplitter->setVisible(!hasFilter);
        m_ui->m_assetBrowserTreeViewWidget->setVisible(!hasFilter);
    }

    if (hasFilter)
    {
        // Clear the selection when the filter is applied.
        m_ui->m_assetBrowserTreeViewWidget->selectionModel()->clearSelection();
        m_ui->m_searchWidget->SetSelectionCount(0);
    }

    if (ed_useNewAssetBrowserListView)
    {
        auto thumbnailWidget = m_ui->m_thumbnailView->GetThumbnailViewWidget();
        auto tableWidget = m_ui->m_tableView->GetTableViewWidget();

        if (hasFilter)
        {
            if (thumbnailWidget)
            {
                thumbnailWidget->setRootIndex({});
                m_ui->m_thumbnailView->SetSearchString(m_ui->m_searchWidget->GetFilterString());
            }
            if (tableWidget)
            {
                tableWidget->setRootIndex({});
                m_ui->m_tableView->SetSearchString(m_ui->m_searchWidget->GetFilterString());
            }
            m_ui->m_assetBrowserTreeViewWidget->SetSearchString(m_ui->m_searchWidget->GetFilterString());
        }
        else
        {
            if (thumbnailWidget)
            {
                m_ui->m_thumbnailView->SetSearchString("");
            }
            if (tableWidget)
            {
                m_ui->m_tableView->SetSearchString("");
            }
            m_ui->m_assetBrowserTreeViewWidget->SetSearchString("");
        }
    }
}

void AzAssetBrowserWindow::UpdateBreadcrumbs(const AzToolsFramework::AssetBrowser::AssetBrowserEntry* selectedEntry) const
{
    using namespace AzToolsFramework::AssetBrowser;

    QString entryPath;
    QString fullPath;
    if (selectedEntry)
    {
        const AssetBrowserEntry* folderEntry = Utils::FolderForEntry(selectedEntry);
        if (folderEntry)
        {
            entryPath = FromStdString(folderEntry->GetVisiblePath());
            fullPath = FromStdString(folderEntry->GetFullPath());
        }
    }
    m_ui->m_pathBreadCrumbs->pushFullPath(fullPath, entryPath);
}

void AzAssetBrowserWindow::SetTwoColumnMode(QWidget* viewToShow)
{
    auto* thumbnailView = qobject_cast<AssetBrowserThumbnailView*>(viewToShow);
    if (thumbnailView && m_ui->m_thumbnailView->GetThumbnailActiveView())
    {
        return;
    }

    auto* tableView = qobject_cast<AssetBrowserTableView*>(viewToShow);
    if (tableView && m_ui->m_tableView->GetTableViewActive())
    {
        return;
    }

    m_ui->m_middleStackWidget->show();
    m_ui->m_middleStackWidget->setCurrentWidget(viewToShow);
    m_ui->m_assetBrowserTreeViewWidget->SetApplySnapshot(false);
    m_ui->m_searchWidget->AddFolderFilter();
    m_ui->m_assetBrowserFavoritesWidget->SetSearchDisabled(false);
    if (thumbnailView)
    {
        m_ui->m_thumbnailView->SetThumbnailActiveView(true);
        m_ui->m_tableView->SetTableViewActive(false);
        m_ui->m_searchWidget->SetSelectionCount(aznumeric_cast<uint32_t>(m_ui->m_thumbnailView->GetSelectedAssets().size()));
    }
    else if (tableView)
    {
        m_ui->m_thumbnailView->SetThumbnailActiveView(false);
        m_ui->m_tableView->SetTableViewActive(true);
        m_ui->m_searchWidget->SetSelectionCount(aznumeric_cast<uint32_t>(m_ui->m_tableView->GetSelectedAssets().size()));
    }
}

void AzAssetBrowserWindow::SetOneColumnMode()
{
    if (m_ui->m_thumbnailView->GetThumbnailActiveView() || m_ui->m_tableView->GetTableViewActive())
    {
        m_ui->m_middleStackWidget->hide();
        m_ui->m_assetBrowserTreeViewWidget->SetApplySnapshot(false);
        m_ui->m_searchWidget->RemoveFolderFilter();
        if (!m_ui->m_assetBrowserTreeViewWidget->selectionModel()->selectedRows().isEmpty())
        {
            m_ui->m_assetBrowserTreeViewWidget->expand(m_ui->m_assetBrowserTreeViewWidget->selectionModel()->selectedRows()[0]);
        }
        m_ui->m_thumbnailView->SetThumbnailActiveView(false);
        m_ui->m_tableView->SetTableViewActive(false);
        m_ui->m_searchWidget->SetSelectionCount(aznumeric_cast<uint32_t>(m_ui->m_assetBrowserTreeViewWidget->GetSelectedAssets().size()));
    }
}

void AzAssetBrowserWindow::AddFavoriteSearchButtonPressed()
{
    AssetBrowserFavoriteRequestBus::Broadcast(&AssetBrowserFavoriteRequestBus::Events::AddFavoriteSearchButtonPressed, m_ui->m_searchWidget);
}

void AzAssetBrowserWindow::AddFavoriteEntriesButtonPressed()
{
    QWidget* sourceWidget = m_ui->m_assetBrowserTreeViewWidget;
    if (!m_ui->m_assetBrowserListViewWidget->isHidden())
    {
        sourceWidget = m_ui->m_assetBrowserListViewWidget;
    }
    else if (m_ui->m_thumbnailView->GetThumbnailActiveView())
    {
        sourceWidget = m_ui->m_thumbnailView;
    }
    else if (m_ui->m_tableView->GetTableViewActive())
    {
        sourceWidget = m_ui->m_tableView;
    }
    AssetBrowserFavoriteRequestBus::Broadcast(&AssetBrowserFavoriteRequestBus::Events::AddFavoriteEntriesButtonPressed, sourceWidget);
}

void AzAssetBrowserWindow::OnDoubleClick(const AssetBrowserEntry* entry)
{
    if (!m_ui->m_assetBrowserTreeViewWidget || !entry || !m_assetBrowserModel || !m_filterModel.data())
    {
        return;
    }

    QModelIndex indexForEntry;
    m_assetBrowserModel->GetEntryIndex(const_cast<AssetBrowserEntry*>(entry), indexForEntry);

    if (!indexForEntry.isValid())
    {
        return;
    }

    auto entryType = entry->GetEntryType();

    if (entryType == AssetBrowserEntry::AssetEntryType::Folder)
    {
        m_ui->m_searchWidget->ClearStringFilter();

        auto selectionModel = m_ui->m_assetBrowserTreeViewWidget->selectionModel();
        auto targetIndex = m_filterModel.data()->mapFromSource(indexForEntry);

        selectionModel->select(targetIndex, QItemSelectionModel::ClearAndSelect);

        auto targetIndexAncestor = targetIndex.parent();
        while (targetIndexAncestor.isValid())
        {
            m_ui->m_assetBrowserTreeViewWidget->expand(targetIndexAncestor);
            targetIndexAncestor = targetIndexAncestor.parent();
        }

        if (m_ui->m_thumbnailView->GetThumbnailActiveView())
        {
            m_ui->m_thumbnailView->GetThumbnailViewWidget()->selectionModel()->clearSelection();
        }
        else if (m_ui->m_tableView->GetTableViewActive())
        {
            m_ui->m_tableView->GetTableViewWidget()->selectionModel()->clearSelection();
        }
        m_ui->m_assetBrowserTreeViewWidget->scrollTo(targetIndex, QAbstractItemView::ScrollHint::PositionAtCenter);
    }
    else if (entryType == AssetBrowserEntry::AssetEntryType::Product || entryType == AssetBrowserEntry::AssetEntryType::Source)
    {
        AZ::Data::AssetId assetIdToOpen;
        AZStd::string fullFilePath;

        if (const AzToolsFramework::AssetBrowser::ProductAssetBrowserEntry* productEntry =
                azrtti_cast<const AzToolsFramework::AssetBrowser::ProductAssetBrowserEntry*>(entry))
        {
            assetIdToOpen = productEntry->GetAssetId();
            fullFilePath = entry->GetFullPath();
        }
        else if (const AzToolsFramework::AssetBrowser::SourceAssetBrowserEntry* sourceEntry =
            azrtti_cast<const AzToolsFramework::AssetBrowser::SourceAssetBrowserEntry*>(entry))
        {
            // manufacture an empty AssetID with the source's UUID
            assetIdToOpen = AZ::Data::AssetId(sourceEntry->GetSourceUuid(), 0);
            fullFilePath = entry->GetFullPath();
        }

        bool handledBySomeone = false;
        if (assetIdToOpen.IsValid())
        {
            AzToolsFramework::AssetBrowser::AssetBrowserInteractionNotificationBus::Broadcast(
                &AzToolsFramework::AssetBrowser::AssetBrowserInteractionNotifications::OpenAssetInAssociatedEditor,
                assetIdToOpen,
                handledBySomeone);
        }

        if (!handledBySomeone && !fullFilePath.empty())
        {
            emit OpenFile(FromStdString(fullFilePath));
        }
    }

}

void AzAssetBrowserWindow::SelectAsset(const QString& assetPath, bool assetIsFolder)
{
    // Resolve by path after the tree, table and thumbnail proxies have all reset.
    // No QModelIndex or entry pointer may survive a backend refresh.
    m_pendingSelection = assetPath;
    m_selectFolder = assetIsFolder;
    m_ui->m_searchWidget->ClearTextFilter();
    m_ui->m_searchWidget->ClearTypeFilter();
    m_filterModel->filterUpdatedSlot();
}

void AzAssetBrowserWindow::CurrentIndexChangedSlot(const QModelIndex& idx) const
{
    using namespace AzToolsFramework::AssetBrowser;
    auto* entry = idx.data(AssetBrowserModel::Roles::EntryRole).value<const AssetBrowserEntry*>();

    UpdateBreadcrumbs(entry);
}

// while its tempting to use Activated here, we don't actually want it to count as activation
// just because on some OS clicking once is activation.
void AzAssetBrowserWindow::DoubleClickedItem(const QModelIndex& element)
{
    const auto* entry = element.data(AssetBrowserModel::Roles::EntryRole).value<const AssetBrowserEntry*>();
    if (entry && entry->GetEntryType() != AssetBrowserEntry::AssetEntryType::Folder)
    {
        OnDoubleClick(entry);
    }
}

//! This slot ignores path change coming from breadcrumbs if we already have a file selected directly in this folder. This may happen
//! in the one column mode where tree view shows files too.
void AzAssetBrowserWindow::BreadcrumbsPathChangedSlot(const QString& path) const
{
    using namespace AzToolsFramework::AssetBrowser;
    const auto* currentEntry =
        m_ui->m_assetBrowserTreeViewWidget->currentIndex().data(AssetBrowserModel::Roles::EntryRole).value<const AssetBrowserEntry*>();

    const AssetBrowserEntry* folderForCurrent = Utils::FolderForEntry(currentEntry);
    const QString currentFolderPath =
        folderForCurrent ? QString::fromUtf8(folderForCurrent->GetVisiblePath().c_str()).replace('\\', '/') : QString();

    if (path.isEmpty())
    {
        m_ui->m_assetBrowserTreeViewWidget->selectionModel()->clear();
    }
    else if (path != currentFolderPath)
    {
        m_ui->m_assetBrowserTreeViewWidget->SelectFolderFromBreadcrumbsPath(path.toUtf8().constData());
    }
}

int AzAssetBrowserWindow::GetSelectionCount()
{
    if (!m_ui->m_assetBrowserListViewWidget->isHidden())
    {
        return aznumeric_cast<int>(m_ui->m_assetBrowserListViewWidget->GetSelectedAssets().size());
    }

    if (m_ui->m_thumbnailView->GetThumbnailActiveView())
    {
        return aznumeric_cast<uint32_t>(m_ui->m_thumbnailView->GetSelectedAssets().size());
    }

    if (m_ui->m_tableView->GetTableViewActive())
    {
        return aznumeric_cast<uint32_t>(m_ui->m_tableView->GetSelectedAssets().size());
    }

    return aznumeric_cast<uint32_t>(m_ui->m_assetBrowserTreeViewWidget->GetSelectedAssets().size());
}

void AzAssetBrowserWindow::OnFilterCriteriaChanged()
{
    m_ui->m_searchWidget->SetSelectionCount(GetSelectionCount());
}

AssetBrowserMode AzAssetBrowserWindow::GetCurrentMode() const
{
    return m_currentMode;
}

void AzAssetBrowserWindow::SetCurrentMode(const AssetBrowserMode mode)
{
    if (ed_useWIPAssetBrowserDesign)
    {
        SetTreeViewMode();
        switch (mode)
        {
        case AssetBrowserMode::TableView:
            SetTwoColumnMode(m_ui->m_tableView);
            break;
        case AssetBrowserMode::ListView:
            SetOneColumnMode();
            if (ed_useNewAssetBrowserListView)
            {
                SetListViewMode();
            }
            break;
        default:
            SetTwoColumnMode(m_ui->m_thumbnailView);
            break;
        }
    }

    m_currentMode = mode;
}

void AzAssetBrowserWindow::SetFavoritesWindowHeight(int height)
{
    QList<int> sizes;
    sizes.append(height);
    sizes.append(m_ui->scrollAreaWidgetContents->height() - height);
    m_ui->m_leftsplitter->setSizes(sizes);
}

void AzAssetBrowserWindow::SelectionChanged(const QItemSelection& selected, [[maybe_unused]] const QItemSelection& deselected)
{
    OnFilterCriteriaChanged();

    // if we select 1 thing, give the previewer a chance to view it.
    QModelIndexList selectedIndices = selected.indexes();

    // Note that the selected indices might be different columns of the same rows.  Its still a valid "single selection"
    // if there is only one unique row, even if there's more than 1 column
    // we also don't care to actually count how many rows there are that are unique, we just need to know if there is exactly
    // one row, so we can stop after finding more than one.

    if (!selectedIndices.empty() && std::all_of(selectedIndices.cbegin(), selectedIndices.cend(), [&](const QModelIndex& index)
        {
            return index.row() == selectedIndices.front().row() && index.parent() == selectedIndices.front().parent();
        }))
    {
        QModelIndex selectedIndex = selectedIndices[0];
        if (selectedIndex.isValid())
        {
            auto* entry = selectedIndex.data(AssetBrowserModel::Roles::EntryRole).value<const AssetBrowserEntry*>();
            if (entry)
            {
                AssetBrowserPreviewRequestBus::Broadcast(&AssetBrowserPreviewRequest::PreviewAsset, entry);
                return;
            }
        }
    }
    // if we get here, we have no selection or multiple selection, clear preview.
    // Note the above code SHOULD early return if more cases appear.
    AssetBrowserPreviewRequestBus::Broadcast(&AssetBrowserPreviewRequest::ClearPreview);
}
