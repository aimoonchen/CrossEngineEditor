// SPDX-License-Identifier: Apache-2.0 OR MIT
#include <Window/EditorConsole.h>
#include <AzCore/Console/IConsole.h>
#include <AzCore/Interface/Interface.h>
#include <AzToolsFramework/UI/Logging/TracePrintFLogPanel.h>

#include <QApplication>
#include <QClipboard>
#include <QKeyEvent>
#include <QLineEdit>
#include <QToolButton>
#include <QAction>
#include <AzToolsFramework/ActionManager/Action/ActionManagerInternalInterface.h>
#include <QPushButton>
#include <QTableView>
#include <QHeaderView>
#include <QLabel>
#include <QStandardItemModel>
#include <QSortFilterProxyModel>
#include <QVBoxLayout>

namespace CrossEngineEditor
{
    namespace
    {
        using namespace AzToolsFramework::LogPanel;
        using AzToolsFramework::Logging::LogLine;

        class CommandLine final : public QLineEdit
        {
        public:
            explicit CommandLine(TracePrintFLogPanel* log)
                : QLineEdit(log->parentWidget())
                , m_log(log)
            {
                setObjectName("ConsoleInput");
                setEnabled(AZ::Interface<AZ::IConsole>::Get() != nullptr);
                setPlaceholderText(isEnabled() ? tr("Enter command   •   Tab to complete   •   ↑ ↓ history") :
                    tr("Console service unavailable"));
                connect(this, &QLineEdit::returnPressed, this, &CommandLine::Submit);
            }

        private:
            bool event(QEvent* event) override
            {
                if (event->type() == QEvent::KeyPress)
                {
                    const int key = static_cast<QKeyEvent*>(event)->key();
                    if ((key == Qt::Key_Up || key == Qt::Key_Down) && !m_history.isEmpty())
                    {
                        if (m_index == m_history.size())
                        {
                            m_draft = text();
                        }
                        m_index = qBound<qsizetype>(qsizetype{ 0 }, m_index + (key == Qt::Key_Up ? -1 : 1), m_history.size());
                        setText(m_index == m_history.size() ? m_draft : m_history.at(m_index));
                        return true;
                    }
                    if (key == Qt::Key_Tab && !text().isEmpty())
                    {
                        if (auto* console = AZ::Interface<AZ::IConsole>::Get())
                        {
                            AZStd::vector<AZStd::string> matches;
                            const auto completion = console->AutoCompleteCommand(text().toUtf8().constData(), &matches);
                            if (!completion.empty())
                            {
                                setText(QString::fromUtf8(completion.c_str()));
                            }
                            if (matches.size() > 1)
                            {
                                QStringList names;
                                for (const auto& name : matches)
                                {
                                    names.append(QString::fromUtf8(name.c_str()));
                                }
                                m_log->InsertLogLine(LogLine::TYPE_MESSAGE, "Console", names.join("  ").toUtf8().constData(), nullptr);
                            }
                        }
                        return true;
                    }
                }
                return QLineEdit::event(event);
            }

            void Submit()
            {
                const auto line = text().trimmed();
                auto* console = AZ::Interface<AZ::IConsole>::Get();
                if (line.isEmpty() || !console)
                {
                    return;
                }
                const auto name = line.simplified().section(' ', 0, 0).toUtf8();
                if (!console->HasCommand(name.constData()))
                {
                    // Do not queue a misspelling for deferred execution on registration.
                    m_log->InsertLogLine(LogLine::TYPE_WARNING, "Console", tr("Unknown command: %1").arg(line).toUtf8().constData(), nullptr);
                    selectAll();
                    return;
                }
                if (m_history.isEmpty() || m_history.last() != line)
                {
                    m_history.append(line);
                    if (m_history.size() > 100)
                    {
                        m_history.removeFirst();
                    }
                }
                m_index = m_history.size();
                clear();
                m_log->InsertLogLine(LogLine::TYPE_MESSAGE, "Console", line.toUtf8().constData(), nullptr);
                const auto result = console->PerformCommand(line.toUtf8().constData());
                if (!result)
                {
                    m_log->InsertLogLine(LogLine::TYPE_WARNING, "Console", result.GetError().c_str(), nullptr);
                }
            }

            TracePrintFLogPanel* m_log;
            QStringList m_history;
            qsizetype m_index = 0;
            QString m_draft;
        };

        QString RowText(QTableView* table, int row)
        {
            QStringList fields;
            auto* model = table->model();
            for (int column = 0; column < model->columnCount(); ++column)
            {
                fields.append(model->index(row, column).data().toString());
            }
            return fields.join('\t');
        }

        // Keep the framework's ring buffer, selection handler and row delegate.
        // A proxy model would break the tab's direct cast in CurrentItemChanged.
        void AddFilter(QWidget* host, QVBoxLayout* layout)
        {
            auto* row = new QHBoxLayout();
            auto* filter = new QLineEdit(host);
            filter->setObjectName("LogFilter");
            filter->setPlaceholderText(QObject::tr("Filter messages"));
            filter->setClearButtonEnabled(true);
            row->addWidget(filter);
            auto* copy = new QPushButton(QObject::tr("Copy visible"), host);
            copy->setObjectName("CopyVisibleLog");
            row->addWidget(copy);
            layout->insertLayout(0, row);
            QObject::connect(copy, &QPushButton::clicked, host, [host]
            {
                QStringList lines;
                for (auto* tab : host->findChildren<AZTracePrintFLogTab*>())
                {
                    if (!tab->isVisibleTo(host))
                    {
                        continue;
                    }
                    auto* view = tab->GetLogView();
                    for (int i = 0; i < view->model()->rowCount(); ++i)
                    {
                        if (!view->isRowHidden(i))
                        {
                            lines.append(RowText(view, i));
                        }
                    }
                }
                if (!lines.isEmpty())
                {
                    QApplication::clipboard()->setText(lines.join('\n'));
                }
            });
            const auto refresh = [host, filter]
            {
                for (auto* tab : host->findChildren<AZTracePrintFLogTab*>())
                {
                    auto* view = tab->GetLogView();
                    const auto text = filter->text().trimmed();
                    for (int i = 0; i < view->model()->rowCount(); ++i)
                    {
                        view->setRowHidden(i, !text.isEmpty() && !RowText(view, i).contains(text, Qt::CaseInsensitive));
                    }
                }
            };
            QObject::connect(filter, &QLineEdit::textChanged, host, refresh);
            for (auto* tab : host->findChildren<AZTracePrintFLogTab*>())
            {
                auto* model = tab->GetLogView()->model();
                QObject::connect(model, &QAbstractItemModel::rowsInserted, host, [filter, refresh]
                {
                    if (!filter->text().isEmpty())
                    {
                        refresh();
                    }
                });
            }
        }
    }

    QWidget* CreateEditorConsole()
    {
        auto* host = new QWidget();
        auto* layout = new QVBoxLayout(host);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        auto* console = new TracePrintFLogPanel(host);
        console->SetStorageID(AZ_CRC_CE("CEE::Console"));
        const auto defaults = [console]
        {
            console->AddLogTab(TabSettings("All output", "", "", true, true, true, true));
            console->AddLogTab(TabSettings("Warnings+Errors", "", "", false, true, true, false));
        };
        if (!console->LoadState())
        {
            defaults();
        }
        QObject::connect(console, &BaseLogPanel::TabsReset, console, defaults);
        AddFilter(host, layout);
        auto* entry = new QHBoxLayout();
        auto* variables = new QToolButton(host);
        variables->setObjectName("ConsoleVariablesButton");
        variables->setToolTip(QObject::tr("Console Variables"));
        variables->setAccessibleName(variables->toolTip());
        variables->setIcon(QIcon(":/controls/img/cvar_dark.bmp"));
        QObject::connect(variables, &QToolButton::clicked, host, []
        {
            if (auto* manager = AZ::Interface<AzToolsFramework::ActionManagerInternalInterface>::Get())
            {
                if (auto* open = manager->GetAction("cee.action.tools.open.ConsoleVariablesDock"))
                {
                    open->trigger();
                }
            }
        });
        entry->addWidget(variables);
        entry->addWidget(new CommandLine(console), 1);
        layout->addLayout(entry);
        return host;
    }

    QWidget* CreateConsoleVariables()
    {
        auto* host = new QWidget;
        auto* layout = new QVBoxLayout(host);
        auto* filter = new QLineEdit(host);
        filter->setObjectName("ConsoleVariableFilter");
        filter->setPlaceholderText(QObject::tr("Search variables"));
        filter->setClearButtonEnabled(true);
        auto* refresh = new QPushButton(QObject::tr("Refresh"), host);
        auto* search = new QHBoxLayout;
        search->addWidget(filter);
        search->addWidget(refresh);
        layout->addLayout(search);
        auto* view = new QTableView(host);
        view->setObjectName("ConsoleVariablesTable");
        view->setSelectionBehavior(QAbstractItemView::SelectRows);
        view->verticalHeader()->hide();
        view->horizontalHeader()->setStretchLastSection(true);
        auto* model = new QStandardItemModel(0, 2, view);
        model->setHorizontalHeaderLabels({ QObject::tr("Name"), QObject::tr("Value") });
        auto* proxy = new QSortFilterProxyModel(view);
        proxy->setSourceModel(model);
        proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
        proxy->setFilterKeyColumn(0);
        view->setModel(proxy);
        view->setSortingEnabled(true);
        view->sortByColumn(0, Qt::AscendingOrder);
        QObject::connect(filter, &QLineEdit::textChanged, proxy, &QSortFilterProxyModel::setFilterWildcard);
        layout->addWidget(view);
        auto* message = new QLabel(host);
        message->setWordWrap(true);
        message->setTextFormat(Qt::PlainText);
        layout->addWidget(message);

        auto reload = [model, message]
        {
            model->removeRows(0, model->rowCount());
            auto* service = AZ::Interface<AZ::IConsole>::Get();
            if (!service)
            {
                message->setText(QObject::tr("Console service unavailable."));
                return;
            }
            using Flags = AZ::ConsoleFunctorFlags;
            service->VisitRegisteredFunctors([model](AZ::ConsoleFunctorBase* variable)
            {
                AZ::CVarFixedString text;
                if (variable->GetTypeId().IsNull() || (variable->GetFlags() & Flags::IsInvisible) != Flags::Null ||
                    variable->GetValue(text) != AZ::GetValueResult::Success)
                {
                    return;
                }
                auto* name = new QStandardItem(QString::fromUtf8(variable->GetName()));
                name->setEditable(false);
                name->setToolTip(QString::fromUtf8(variable->GetDesc()));
                auto* value = new QStandardItem(QString::fromUtf8(text.c_str()));
                value->setEditable((variable->GetFlags() & (Flags::ReadOnly | Flags::IsCheat)) == Flags::Null);
                model->appendRow({ name, value });
            });
            message->setText(QObject::tr("%1 console variables").arg(model->rowCount()));
        };
        QObject::connect(refresh, &QPushButton::clicked, host, reload);
        QObject::connect(model, &QStandardItemModel::itemChanged, host, [model, message](QStandardItem* value)
        {
            if (value->column() != 1 || !value->isEditable())
            {
                return;
            }
            const auto name = model->item(value->row())->text().toUtf8();
            auto* service = AZ::Interface<AZ::IConsole>::Get();
            auto* variable = service ? service->FindCommand(name.constData()) : nullptr;
            using Flags = AZ::ConsoleFunctorFlags;
            if (!variable || variable->GetTypeId().IsNull() ||
                (variable->GetFlags() & (Flags::ReadOnly | Flags::IsCheat)) != Flags::Null)
            {
                message->setText(QObject::tr("Variable unavailable. Refresh to reload the list."));
                return;
            }
            const auto line = name + ' ' + value->text().toUtf8();
            const auto result = service->PerformCommand(line.constData());
            AZ::CVarFixedString current;
            if (service->GetCvarValue(name.constData(), current) == AZ::GetValueResult::Success)
            {
                const QSignalBlocker block(model);
                value->setText(QString::fromUtf8(current.c_str()));
            }
            message->setText(result ? QObject::tr("Current value of %1 is %2").arg(QString::fromUtf8(name), value->text())
                                    : QString::fromUtf8(result.GetError().c_str()));
        });
        reload();
        view->resizeColumnToContents(0);
        return host;
    }

    QWidget* CreateErrorReport(QWidget* console)
    {
        auto* host = new QWidget();
        auto* layout = new QVBoxLayout(host);
        layout->setContentsMargins(0, 0, 0, 0);
        auto* report = aznew AZTracePrintFLogTab(host, TabSettings("Errors", "", "", false, true, true, false));
        layout->addWidget(report);
        // Include retained diagnostics from before the on-demand pane opened.
        auto* logs = console ? console->findChild<TracePrintFLogPanel*>() : nullptr;
        auto* source = logs && logs->GetTabWidgetCount() ? qobject_cast<AZTracePrintFLogTab*>(logs->GetTabWidgetAtIndex(0)) : nullptr;
        if (auto* history = source ? qobject_cast<RingBufferLogDataModel*>(source->GetLogView()->model()) : nullptr)
        {
            auto* model = qobject_cast<RingBufferLogDataModel*>(report->GetLogView()->model());
            for (int i = 0; i < history->rowCount({}); ++i)
            {
                auto line = history->GetLineFromIndex(history->index(i, 0, {}));
                if (line.GetLogType() == LogLine::TYPE_WARNING || line.GetLogType() == LogLine::TYPE_ERROR)
                {
                    line.SetUserData(nullptr);
                    model->AppendLine(line);
                }
            }
            model->CommitAdd();
        }
        AddFilter(host, layout);
        return host;
    }
}
