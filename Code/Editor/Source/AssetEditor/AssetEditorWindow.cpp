/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <AssetEditor/AssetEditorWindow.h>
#include <Window/ViewPaneRegistry.h>
#include <AzToolsFramework/AssetEditor/AssetEditorWidget.h>
#include <AzToolsFramework/AssetEditor/AssetEditorTab.h>
#include <QCloseEvent>
#include <QMessageBox>
#include "ui_AssetEditorWindow.h"

namespace CrossEngineEditor
{
    namespace
    {
        using namespace AzToolsFramework::AssetEditor;

        class AssetEditorWindow final : public QWidget
        {
        public:
            explicit AssetEditorWindow(QWidget* parent)
                : QWidget(parent)
            {
                m_ui.setupUi(this);
                connect(m_ui.m_assetEditorWidget, &AssetEditorWidget::OnAssetSaveFailedSignal, this, [this](const AZStd::string& error)
                {
                    QMessageBox::warning(this, tr("Unable to Save Asset"), QString::fromUtf8(error.c_str()));
                });
            }

        protected:
            void closeEvent(QCloseEvent* event) override
            {
                // SaveAllAndClose closes its grandparent if empty. ADS has
                // already dispatched a close request to this pane.
                if (!m_ui.m_assetEditorWidget->findChild<AssetEditorTab*>() || m_ui.m_assetEditorWidget->SaveAllAndClose())
                {
                    event->accept();
                }
                else
                {
                    event->ignore();
                }
            }

        private:
            Ui::AssetEditorWindowClass m_ui;
        };
    }

    void RegisterAssetEditor(ViewPaneRegistry& panes)
    {
        AzToolsFramework::ViewPaneOptions options;
        options.preferedDockingArea = Qt::NoDockWidgetArea;
        options.showOnToolsToolbar = true;
        options.toolbarIcon = ":/Menu/asset_editor.svg";
        panes.RegisterExtension("Asset Editor", "Tools", options, [](QWidget* parent)
        {
            return new AssetEditorWindow(parent);
        });
    }
}
