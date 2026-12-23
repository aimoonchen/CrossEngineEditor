/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <MaterialEditor/CeeMaterialToolbar.h>
#include <MaterialEditor/CeeMaterialDocument.h>

#include "MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentSystemRequestBus.h"
#include "MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentSystem.h"

#include <QComboBox>
#include <QSignalBlocker>
#include <QHBoxLayout>
#include <QToolButton>
#include <QFileInfo>

namespace CrossEngineEditor
{
    CeeMaterialToolbar::CeeMaterialToolbar(QWidget* parent)
        : QWidget(parent)
    {
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(4, 2, 4, 2);
        layout->setSpacing(4);

        m_combo = new QComboBox(this);
        m_combo->setObjectName("MaterialDocuments");
        m_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_combo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        connect(m_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &CeeMaterialToolbar::OnComboChanged);
        layout->addWidget(m_combo, 1);

        auto addButton = [this, layout](const QString& name, const QString& text, const QIcon& icon, auto slot)
        {
            auto* button = new QToolButton(this);
            button->setObjectName(name);
            button->setToolTip(text);
            button->setAccessibleName(text);
            button->setIcon(icon);
            button->setIconSize(QSize(16, 16));
            button->setAutoRaise(true);
            button->setFixedSize(24, 24);
            connect(button, &QToolButton::clicked, this, slot);
            layout->addWidget(button);
            return button;
        };
        auto* create = addButton("MaterialNew", tr("New"), QIcon(":/stylesheet/img/UI20/add-16.svg"),
            &CeeMaterialToolbar::OnNewClicked);
        auto* open = addButton("MaterialOpen", tr("Open"), QIcon(":/stylesheet/img/UI20/toolbar/Load.svg"),
            &CeeMaterialToolbar::OpenDocumentRequested);
        const auto type = CeeMaterialDocument::BuildDocumentTypeInfo();
        if (type.m_supportedExtensionsToCreate.empty() || type.GetDefaultExtensionToSave().empty())
        {
            create->setEnabled(false);
            create->setToolTip(tr("This backend cannot create materials."));
        }
        if (type.m_supportedExtensionsToOpen.empty())
        {
            open->setEnabled(false);
            open->setToolTip(tr("This backend cannot open materials."));
        }
        m_saveButton = addButton("MaterialSave", tr("Save"), QIcon(":/stylesheet/img/UI20/toolbar/Save.svg"),
            &CeeMaterialToolbar::OnSaveClicked);
        m_closeButton = addButton("MaterialClose", tr("Close"), QIcon(":/stylesheet/img/close_small.svg"),
            &CeeMaterialToolbar::OnCloseClicked);
        m_undoButton = addButton("MaterialUndo", tr("Undo"), QIcon(":/stylesheet/img/UI20/toolbar/undo.svg"),
            &CeeMaterialToolbar::OnUndoClicked);
        m_redoButton = addButton("MaterialRedo", tr("Redo"), QIcon(":/stylesheet/img/UI20/toolbar/Redo.svg"),
            &CeeMaterialToolbar::OnRedoClicked);
        RefreshDocumentList();
    }

    QString CeeMaterialToolbar::DocumentEntry::Label() const
    {
        const auto name = QFileInfo(QString::fromUtf8(m_path.c_str())).fileName();
        return m_modified ? QStringLiteral("* ") + name : name;
    }

    void CeeMaterialToolbar::UpdateDocumentControls()
    {
        const bool open = !CurrentDocumentId().IsNull();
        m_combo->setEnabled(open);
        m_combo->setToolTip(m_combo->currentData(Qt::ToolTipRole).toString());
        m_saveButton->setEnabled(open);
        m_closeButton->setEnabled(open);
        if (!open)
        {
            UpdateUndoRedoState(false, false);
        }
    }

    void CeeMaterialToolbar::RefreshDocumentList()
    {
        const QSignalBlocker blocker(m_combo);
        const int active = m_combo->currentIndex();
        m_combo->clear();

        // Programmatic edits and saves need not pass through a property
        // widget. Read each document, including inactive ones, on refresh.
        for (auto& entry : m_documents)
        {
            if (auto* document = AtomToolsFramework::AtomToolsDocumentRequestBus::FindFirstHandler(entry.m_documentId))
            {
                entry.m_path = document->GetAbsolutePath();
                entry.m_modified = document->IsModified();
            }
            m_combo->addItem(entry.Label());
            m_combo->setItemData(m_combo->count() - 1, QString::fromUtf8(entry.m_path.c_str()), Qt::ToolTipRole);
        }

        if (m_combo->count() == 0)
        {
            m_combo->addItem(QStringLiteral("(no document)"));
        }
        else
        {
            m_combo->setCurrentIndex(qBound(0, active, m_combo->count() - 1));
        }
        UpdateDocumentControls();
    }

    void CeeMaterialToolbar::AddDocument(const AZ::Uuid& documentId, const AZStd::string& path)
    {
        const QSignalBlocker blocker(m_combo);
        for (int i = 0; i < static_cast<int>(m_documents.size()); ++i)
        {
            if (m_documents[i].m_documentId == documentId)
            {
                m_documents[i].m_path = path;
                m_combo->setItemText(i, m_documents[i].Label());
                m_combo->setItemData(i, QString::fromUtf8(path.c_str()), Qt::ToolTipRole);
                m_combo->setCurrentIndex(i);
                UpdateDocumentControls();
                return;
            }
        }

        DocumentEntry entry;
        entry.m_documentId = documentId;
        entry.m_path = path;
        if (m_documents.empty())
        {
            m_combo->clear();
        }
        m_documents.push_back(AZStd::move(entry));
        m_combo->addItem(m_documents.back().Label());
        m_combo->setItemData(m_combo->count() - 1, QString::fromUtf8(path.c_str()), Qt::ToolTipRole);
        m_combo->setCurrentIndex(m_combo->count() - 1);
        UpdateDocumentControls();
    }

    void CeeMaterialToolbar::RemoveDocument(const AZ::Uuid& documentId)
    {
        const QSignalBlocker blocker(m_combo);
        for (int i = 0; i < static_cast<int>(m_documents.size()); ++i)
        {
            if (m_documents[i].m_documentId == documentId)
            {
                m_documents.erase(m_documents.begin() + i);
                m_combo->removeItem(i);
                break;
            }
        }

        if (m_combo->count() == 0)
        {
            m_combo->addItem(QStringLiteral("(no document)"));
        }
        UpdateDocumentControls();
    }

    AZ::Uuid CeeMaterialToolbar::CurrentDocumentId() const
    {
        const int idx = m_combo->currentIndex();
        if (idx >= 0 && idx < static_cast<int>(m_documents.size()))
        {
            return m_documents[idx].m_documentId;
        }
        return {};
    }

    void CeeMaterialToolbar::OnComboChanged([[maybe_unused]] int index)
    {
        m_combo->setToolTip(m_combo->currentData(Qt::ToolTipRole).toString());
        const AZ::Uuid docId = CurrentDocumentId();
        if (docId.IsNull())
        {
            return;
        }

        AZStd::string path;
        AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
            path, docId, &AtomToolsFramework::AtomToolsDocumentRequests::GetAbsolutePath);
        Q_EMIT DocumentSelected(path);

        bool canUndo = false;
        bool canRedo = false;
        AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
            canUndo, docId, &AtomToolsFramework::AtomToolsDocumentRequests::CanUndo);
        AtomToolsFramework::AtomToolsDocumentRequestBus::EventResult(
            canRedo, docId, &AtomToolsFramework::AtomToolsDocumentRequests::CanRedo);
        UpdateUndoRedoState(canUndo, canRedo);
    }

    void CeeMaterialToolbar::OnNewClicked()
    {
        Q_EMIT NewDocumentRequested();
    }

    void CeeMaterialToolbar::OnSaveClicked()
    {
        Q_EMIT SaveRequested();
    }

    void CeeMaterialToolbar::OnCloseClicked()
    {
        Q_EMIT CloseRequested();
    }

    void CeeMaterialToolbar::OnUndoClicked()
    {
        Q_EMIT UndoRequested();
    }

    void CeeMaterialToolbar::OnRedoClicked()
    {
        Q_EMIT RedoRequested();
    }

    void CeeMaterialToolbar::UpdateUndoRedoState(bool canUndo, bool canRedo)
    {
        if (m_undoButton)
        {
            m_undoButton->setEnabled(canUndo);
        }
        if (m_redoButton)
        {
            m_redoButton->setEnabled(canRedo);
        }
    }

    void CeeMaterialToolbar::SetDocumentModified(const AZ::Uuid& documentId, bool modified)
    {
        for (int i = 0; i < static_cast<int>(m_documents.size()); ++i)
        {
            if (m_documents[i].m_documentId == documentId)
            {
                m_documents[i].m_modified = modified;
                m_combo->setItemText(i, m_documents[i].Label());
                return;
            }
        }
    }
} // namespace CrossEngineEditor
