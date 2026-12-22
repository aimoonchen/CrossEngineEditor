/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Window/CeePreferencesDialog.h>
#include <Window/CeePreferences.h>
#include <Window/CeeHotKeys.h>

#include <AzCore/Interface/Interface.h>
#include <AzCore/Serialization/SerializeContext.h>

#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzToolsFramework/UI/PropertyEditor/ReflectedPropertyEditor.hxx>

#include <AzQtComponents/Components/Widgets/Card.h>
#include <AzQtComponents/Components/Widgets/CardHeader.h>

AZ_PUSH_DISABLE_WARNING(4251 4800, "-Wunknown-warning-option")
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QSettings>
#include <AzToolsFramework/ActionManager/HotKey/HotKeyManagerInterface.h>
#include <QListWidget>
#include <QPushButton>
#include <QAction>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>
AZ_POP_DISABLE_WARNING

namespace
{
    //! Modal dialog recording the next key press as a QKeySequence (the rebinding editor).
    //! Escape cancels; Backspace/Delete clears the binding.
    class KeyCaptureDialog final : public QDialog
    {
    public:
        explicit KeyCaptureDialog(QWidget* parent)
            : QDialog(parent)
        {
            setWindowTitle(QStringLiteral("Press keys..."));
            setModal(true);
            auto* layout = new QVBoxLayout(this);
            auto* label = new QLabel(QStringLiteral("Press the new key combination.\n\n(Esc cancels, Backspace clears)"), this);
            label->setAlignment(Qt::AlignCenter);
            layout->addWidget(label);
            resize(280, 110);
        }

        void keyPressEvent(QKeyEvent* event) override
        {
            const int key = event->key();
            if (key == Qt::Key_Escape)
            {
                reject();
                return;
            }
            if (key == Qt::Key_Backspace || key == Qt::Key_Delete)
            {
                m_sequence = QKeySequence();
                accept();
                return;
            }
            if (key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Meta)
            {
                return; // modifier alone - keep waiting.
            }
            m_sequence = QKeySequence(key | static_cast<int>(event->modifiers()));
            accept();
        }

        QKeySequence m_sequence;
    };
} // namespace

namespace CrossEngineEditor
{
    CeePreferencesDialog::CeePreferencesDialog(QWidget* parent, CeePreferences* preferences, QList<QAction*> commands)
        : QDialog(parent)
        , m_preferences(preferences)
        , m_commands(AZStd::move(commands))
    {
        setWindowTitle(QStringLiteral("Preferences"));
        setObjectName(QStringLiteral("CeePreferencesDialog"));
        setMinimumSize(650, 420);
        resize(760, 520);

        if (m_preferences)
        {
            m_draft = *m_preferences;
        }
        auto* rootLayout = new QVBoxLayout(this);
        auto* search = new QLineEdit(this);
        search->setObjectName("PreferencesSearch");
        search->setPlaceholderText(tr("Filter settings or shortcuts"));
        search->setClearButtonEnabled(true);
        rootLayout->addWidget(search);

        auto* body = new QWidget(this);
        auto* bodyLayout = new QHBoxLayout(body);
        bodyLayout->setContentsMargins(0, 0, 0, 0);

        // Category list (D9: QTreeWidget-shaped navigation; a flat list widget carries the same
        // structure for two pages without fake nesting).
        auto* categories = new QListWidget(body);
        categories->setObjectName(QStringLiteral("PreferenceCategories"));
        categories->setFixedWidth(180);
        auto* pages = new QStackedWidget(body);
        pages->addWidget(BuildSettingsPage());
        pages->addWidget(BuildShortcutsPage());
        bodyLayout->addWidget(categories);
        bodyLayout->addWidget(pages, /*stretch=*/1);

        categories->addItem(QStringLiteral("General"));
        categories->addItem(QStringLiteral("Shortcuts"));
        categories->setCurrentRow(0);
        pages->setCurrentIndex(0);
        connect(categories, &QListWidget::currentRowChanged, pages, &QStackedWidget::setCurrentIndex);

        connect(search, &QLineEdit::textChanged, this, [this](const QString& text)
        {
            const auto filter = text.trimmed();
            m_propertyEditor->SetFilterString(filter.toUtf8().constData());
            m_propertyEditor->InvalidateAll(filter.toUtf8().constData());
            for (int row = 0; row < m_shortcutTable->rowCount(); ++row)
            {
                const auto* label = m_shortcutTable->item(row, 0);
                const auto* key = m_shortcutTable->item(row, 1);
                const bool match = label->text().contains(filter, Qt::CaseInsensitive) ||
                    key->text().contains(filter, Qt::CaseInsensitive) ||
                    label->data(Qt::UserRole).toString().contains(filter, Qt::CaseInsensitive);
                m_shortcutTable->setRowHidden(row, !match);
            }
        });
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);
        buttons->button(QDialogButtonBox::Apply)->setObjectName("PreferencesApply");
        connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, &CeePreferencesDialog::ApplyChanges);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(this, &QDialog::accepted, this, &CeePreferencesDialog::ApplyChanges);
        connect(this, &QDialog::rejected, this, &CeePreferencesDialog::RejectChanges);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

        rootLayout->addWidget(body, /*stretch=*/1);
        rootLayout->addWidget(buttons);
    }

    CeePreferencesDialog::~CeePreferencesDialog()
    {
        m_propertyEditor->ClearInstances();
    }

    void CeePreferencesDialog::ApplyChanges()
    {
        m_originals.clear();
        if (m_preferences)
        {
            *m_preferences = m_draft;
            Q_EMIT PreferencesChanged();
        }
    }

    void CeePreferencesDialog::RejectChanges()
    {
        auto* manager = AZ::Interface<AzToolsFramework::HotKeyManagerInterface>::Get();
        QSettings settings;
        for (auto it = m_originals.cbegin(); it != m_originals.cend(); ++it)
        {
            const QString id = it.key()->objectName();
            manager->SetActionHotKey(id.toUtf8().constData(), it->binding.toString(QKeySequence::PortableText).toUtf8().constData());
            const QString path = "HotKeys/" + id;
            if (it->setting.isValid())
            {
                settings.setValue(path, it->setting);
            }
            else
            {
                settings.remove(path);
            }
        }
        settings.sync();
        m_originals.clear();
    }

    QWidget* CeePreferencesDialog::BuildSettingsPage()
    {
        // Reflected grid over the SettingsRegistry-backed CeePreferences (D9: data source =
        // SettingsRegistry), framed by a Card (AzQtComponents, P2 A10 control upgrade).
        auto* page = new QWidget(this);
        auto* layout = new QVBoxLayout(page);

        auto* card = new AzQtComponents::Card(page);
        card->setTitle(QStringLiteral("Editor settings"));

        m_propertyEditor = new AzToolsFramework::ReflectedPropertyEditor(card);
        AZ::SerializeContext* serializeContext = nullptr;
        AZ::ComponentApplicationBus::BroadcastResult(
            serializeContext, &AZ::ComponentApplicationRequests::GetSerializeContext);
        m_propertyEditor->Setup(serializeContext, this, /*enableScrollbars=*/true, 220);
        if (m_preferences)
        {
            m_propertyEditor->AddInstance(&m_draft);
            m_propertyEditor->InvalidateAll();
        }

        auto* content = new QWidget(card);
        auto* cardLayout = new QVBoxLayout(content);
        card->setContentWidget(content);
        cardLayout->setContentsMargins(12, 12, 12, 12);
        cardLayout->addWidget(m_propertyEditor);

        layout->addWidget(card);
        layout->addStretch(1);
        return page;
    }

    QWidget* CeePreferencesDialog::BuildShortcutsPage()
    {
        // Hotkey rebinding (E1): HotKeyManagerInterface::SetActionHotKey is public; upstream
        // has no persistence (F4), so bindings made here are stored in QSettings under
        // HotKeys/<action id> and re-applied at startup (EditorMainWindow::OnActionManagerReady).
        auto* page = new QWidget(this);
        auto* layout = new QVBoxLayout(page);

        auto* card = new AzQtComponents::Card(page);
        card->setTitle(tr("Shortcuts"));
        auto* hint = new QLabel(
            QStringLiteral("Double-click a shortcut to change it.\nApply keeps your changes. Cancel restores the last applied shortcuts."), card);
        hint->setWordWrap(true);

        m_shortcutTable = new QTableWidget(/*rows=*/0, /*columns=*/2, card);
        m_shortcutTable->setObjectName(QStringLiteral("ShortcutTable"));
        m_shortcutTable->setSelectionMode(QAbstractItemView::SingleSelection);
        m_shortcutTable->setHorizontalHeaderLabels({ QStringLiteral("Command"), QStringLiteral("Shortcut") });
        m_shortcutTable->horizontalHeader()->setStretchLastSection(false);
        m_shortcutTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        m_shortcutTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_shortcutTable->setEditTriggers(QAbstractItemView::NoEditTriggers);

        for (QAction* action : m_commands)
        {
            if (!HotKeys::IsEditable(action))
            {
                continue;
            }
            const int row = m_shortcutTable->rowCount();
            m_shortcutTable->insertRow(row);
            QString label = action->text().remove(QChar('&'));
            if (action->objectName().startsWith("cee.action.tools.open."))
            {
                label = tr("Open %1").arg(label);
            }
            else if (action->objectName().startsWith("cee.action.view.panel."))
            {
                label = tr("Toggle %1").arg(label);
            }
            m_shortcutTable->setItem(row, 0, new QTableWidgetItem(label));
            m_shortcutTable->setItem(row, 1, new QTableWidgetItem(action->shortcut().toString(QKeySequence::NativeText)));
            // Row items carry the action id for the rebind handler.
            m_shortcutTable->item(row, 0)->setData(Qt::UserRole, action->objectName());
            m_shortcutTable->item(row, 1)->setData(Qt::UserRole, action->objectName());
        }
        if (!m_shortcutTable->rowCount())
        {
            qWarning("No editable actions found in %d commands", int(m_commands.size()));
        }
        m_shortcutTable->sortItems(0);
        m_shortcutTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

        auto* status = new QLabel(card);
        status->setObjectName(QStringLiteral("ShortcutStatus"));
        status->setWordWrap(true);
        auto* reset = new QPushButton(tr("Restore selected shortcut"), card);
        reset->setObjectName(QStringLiteral("ResetShortcut"));
        reset->setEnabled(false);
        connect(m_shortcutTable, &QTableWidget::itemSelectionChanged, reset, [this, reset]
        {
            reset->setEnabled(!m_shortcutTable->selectedItems().isEmpty());
        });
        auto apply = [this, status](int row, const QKeySequence& key, bool restore)
        {
            if (row < 0)
            {
                return;
            }
            const auto id = m_shortcutTable->item(row, 0)->data(Qt::UserRole).toString();
            for (auto* action : m_commands)
            {
                if (action && action->objectName() == id)
                {
                    if (!m_originals.contains(action))
                    {
                        m_originals.insert(action, SavedShortcut{ action->shortcut(), QSettings().value("HotKeys/" + id) });
                    }
                    status->setText(HotKeys::Rebind(action, m_commands, key, restore));
                    m_shortcutTable->item(row, 1)->setText(action->shortcut().toString(QKeySequence::NativeText));
                    return;
                }
            }
        };
        connect(reset, &QPushButton::clicked, this, [this, apply]
        {
            apply(m_shortcutTable->currentRow(), {}, true);
        });
        connect(m_shortcutTable, &QTableWidget::cellDoubleClicked, this, [this, apply](int row, int column)
        {
            if (column == 1)
            {
                KeyCaptureDialog capture(this);
                if (capture.exec() == QDialog::Accepted)
                {
                    apply(row, capture.m_sequence, false);
                }
            }
        });

        auto* content = new QWidget(card);
        auto* cardLayout = new QVBoxLayout(content);
        card->setContentWidget(content);
        cardLayout->setContentsMargins(12, 12, 12, 12);
        cardLayout->addWidget(hint);
        cardLayout->addWidget(m_shortcutTable);
        cardLayout->addWidget(status);
        cardLayout->addWidget(reset);

        layout->addWidget(card);
        return page;
    }

    void CeePreferencesDialog::AfterPropertyModified(AzToolsFramework::InstanceDataNode* /*node*/)
    {
        // The grid edits a local copy until Apply or OK.
    }

    void CeePreferencesDialog::BeforePropertyModified(AzToolsFramework::InstanceDataNode* /*node*/)
    {
    }

    void CeePreferencesDialog::SetPropertyEditingActive(AzToolsFramework::InstanceDataNode* /*node*/)
    {
    }

    void CeePreferencesDialog::SetPropertyEditingComplete(AzToolsFramework::InstanceDataNode* /*node*/)
    {
    }

} // namespace CrossEngineEditor
