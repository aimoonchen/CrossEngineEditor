// SPDX-License-Identifier: Apache-2.0 OR MIT
#include <algorithm>
#include <functional>
#include "LubanFaults.h"
#include <QStatusBar>
#include <QClipboard>
#include <QTreeView>
#include <QDropEvent>
#include <AzToolsFramework/UI/Outliner/EntityOutlinerListModel.hxx>
#include <Application/CrossEngineEditorApplication.h>
#include <Application/PrefabLevelIO.h>
#include <Application/EditorPaths.h>
#include <Window/CeePreferences.h>
#include <Viewport/GizmoManager.h>
#include <Viewport/EngineViewport.h>
#include <AzToolsFramework/ViewportSelection/EditorInteractionSystemViewportSelectionRequestBus.h>
#include <AzToolsFramework/Undo/UndoSystem.h>
#include <AzToolsFramework/ViewportSelection/EditorSelectionUtil.h>
#include <AzToolsFramework/ViewportSelection/EditorVisibleEntityDataCache.h>
#include <QMouseEvent>
#include <QWindow>
#include <cmath>
#include <cstdio>
#include <BackendAPI/IAssetSource.h>
#include <AzCore/Settings/SettingsRegistryMergeUtils.h>
#include <AzCore/IO/FileIO.h>
#include <AzCore/Debug/TraceMessageBus.h>
#include <AzCore/Utils/Utils.h>
#include <AzQtComponents/Components/StyledBusyLabel.h>
#include <AzToolsFramework/API/ViewPaneOptions.h>
#include <AzToolsFramework/ActionManager/Menu/MenuManagerInternalInterface.h>
#include <AzToolsFramework/Editor/ActionManagerIdentifiers/EditorMenuIdentifiers.h>
#include <QMenu>
#include <QToolBar>
#include <QComboBox>
#include <QTextDocumentFragment>
#include <QMenuBar>
#include <QDoubleSpinBox>
#include <QScrollArea>
#include <Viewport/EditorViewportWidget.h>
#include <QTableWidget>
#include <QTableView>
#include <AzCore/Console/IConsole.h>
#include <AzFramework/Asset/Benchmark/BenchmarkSettingsAsset.h>
#include <AzToolsFramework/AssetEditor/AssetEditorWidget.h>
#include <AzToolsFramework/AssetEditor/AssetEditorTab.h>
#include <AzCore/Serialization/Utils.h>
#include <AzToolsFramework/API/EditorPythonRunnerRequestsBus.h>
#include <AzToolsFramework/PaintBrush/GlobalPaintBrushSettingsRequestBus.h>
#include <AzToolsFramework/PaintBrush/GlobalPaintBrushSettingsNotificationBus.h>
#include <AzToolsFramework/UI/Logging/TracePrintFLogPanel.h>
#include <QListWidget>
#include <AzToolsFramework/ToolsComponents/TransformComponent.h>
#include <AzToolsFramework/UI/PropertyEditor/EntityPropertyEditor.hxx>
#include <AzToolsFramework/UI/PropertyEditor/PropertyRowWidget.hxx>
#include <AzToolsFramework/ToolsComponents/EditorOnlyEntityComponent.h>
#include <AzCore/Serialization/EditContext.h>
#include <QDirIterator>
#include <QLabel>
#include <DockWidgetTab.h>
#include <AzToolsFramework/ActionManager/Action/ActionManagerInterface.h>
#include <AzToolsFramework/ActionManager/Action/ActionManagerInternalInterface.h>
#include <AzToolsFramework/AssetBrowser/AssetBrowserBus.h>
#include <AzToolsFramework/AssetBrowser/AssetBrowserModel.h>
#include <AzToolsFramework/AssetBrowser/AssetSelectionModel.h>
#include <AzToolsFramework/AssetBrowser/AssetPicker/AssetPickerDialog.h>
#include <AzToolsFramework/AssetBrowser/Views/AssetBrowserTreeView.h>
#include <MaterialEditor/Vendor/AtomToolsFramework/Inspector/PropertyWidgets/PropertyStringBrowseEditCtrl.h>
#include <AzToolsFramework/UI/PropertyEditor/Model/AssetCompleterModel.h>
#include <AzToolsFramework/AssetBrowser/Search/SearchWidget.h>
#include <AzToolsFramework/AssetBrowser/Favorites/AssetBrowserFavoritesModel.h>
#include <QAbstractProxyModel>
#include <QMimeData>
#include <QEventLoop>
#include <QPainter>
#include <QToolButton>
#include <AzToolsFramework/AssetBrowser/Entries/RootAssetBrowserEntry.h>
#include <DockAreaWidget.h>
#include <DockManager.h>
#include <FloatingDockContainer.h>
#include <QScreen>
#include <DockWidget.h>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QCompleter>
#include <QCheckBox>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <memory>
#include <QFile>
#include <Window/EditorMainWindow.h>
#include <Window/PaneLayout.h>
#include <MaterialEditor/CeeMaterialToolbar.h>
#include <QCloseEvent>
#include <BackendAPI/IEngineBackend.h>
#include <BackendAPI/EngineSession.h>
#include <BackendAPI/ISceneRenderer.h>
#include <Application/EntityMirrorBridge.h>
#include <MaterialEditor/CeeMaterialPreviewPanel.h>
#include <BackendAPI/IEntityMirror.h>
#include <Framework/EngineNodeComponent.h>
#include <AzCore/Component/TransformBus.h>
#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzToolsFramework/Entity/EditorEntityContextBus.h>
#include <AzToolsFramework/UI/PropertyEditor/PropertyEditorAPI.h>
#include <BackendAPI/IMaterialSource.h>
#include <MaterialEditor/CeeMaterialDocument.h>
#include <MaterialEditor/Vendor/AtomToolsFramework/Util/Util.h>
#include <MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentSystemRequestBus.h>
#include <MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentNotificationBus.h>
#include <QDir>
#include <QAbstractButton>
#include <QApplication>
#include <QMessageBox>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTimer>
#include <qt_windows.h>
#include <psapi.h>
#include <QElapsedTimer>
#include "WindowsDrop.h"
#include "SystemInput.h"

namespace CrossEngineEditor
{
    // Withhold the actual window callback, keeping the native writer active.
    struct MirrorRefreshProbe
    {
        static EntityMirrorBridge& Bridge(EditorMainWindow& window)
        {
            return *window.m_mirrorBridge;
        }

        static void Delay(EditorMainWindow& window)
        {
            window.m_mirrorBridge->SetRefreshCallback([] {});
        }

        static void Resume(EditorMainWindow& window)
        {
            window.m_mirrorBridge->SetRefreshCallback([&window] { window.RefreshFromEngineKeepingState(); });
        }
    };

    namespace
    {
        using namespace AtomToolsFramework;

        // CTest exercises qwindows on a hidden desktop. Only the explicit
        // interactive runner requests input from another process.
        void WindowsKey(HWND handle, UINT key, bool control = false, wchar_t character = 0)
        {
            if (SystemInput::Enabled())
            {
                SystemInput::Request(handle, "key", key, control, character);
                return;
            }
            BYTE original[256]{};
            GetKeyboardState(original);
            BYTE state[256]{};
            state[VK_CONTROL] = state[VK_LCONTROL] = control ? 0x80 : 0;
            state[key] = 0x80;
            SetKeyboardState(state);
            const LPARAM scan = 1 | (MapVirtualKeyW(key, MAPVK_VK_TO_VSC) << 16);
            // qwindows consumes the WM_CHAR queued by TranslateMessage
            // while dispatching the key-down, including the text of edits.
            MSG down{ handle, WM_KEYDOWN, key, scan };
            if (character)
            {
                // qwindows pairs a queued WM_CHAR with the key-down. Supply
                // the translated character explicitly for mixed-case names.
                PostMessageW(handle, WM_CHAR, character, scan);
            }
            else
            {
                TranslateMessage(&down);
            }
            DispatchMessageW(&down);
            state[key] = 0;
            SetKeyboardState(state);
            SendMessageW(handle, WM_KEYUP, key, scan | 0xc0000000);
            SetKeyboardState(original);
            QApplication::processEvents();
        }

        void WindowsMouse(QWindow* window, QEvent::Type type, const QPointF& point, Qt::MouseButton button, bool flush = true)
        {
            const auto pixel = (point * window->devicePixelRatio()).toPoint();
            const bool middle = button == Qt::MiddleButton;
            if (SystemInput::Enabled())
            {
                const auto hwnd = reinterpret_cast<HWND>(window->winId());
                const auto pos = SystemInput::ScreenPoint(hwnd, pixel);
                SystemInput::Request(hwnd, type == QEvent::MouseMove ? "move" :
                    type == QEvent::MouseButtonPress ? "down" : "up", pos.x, pos.y, middle);
                return;
            }
            const auto event = type == QEvent::MouseMove ? WM_MOUSEMOVE : type == QEvent::MouseButtonPress ?
                (middle ? WM_MBUTTONDOWN : WM_LBUTTONDOWN) : (middle ? WM_MBUTTONUP : WM_LBUTTONUP);
            const WPARAM buttons = type == QEvent::MouseButtonRelease || button == Qt::NoButton ?
                0 : (middle ? MK_MBUTTON : MK_LBUTTON);
            SendMessageW(reinterpret_cast<HWND>(window->winId()), event, buttons, MAKELPARAM(pixel.x(), pixel.y()));
            if (flush)
            {
                QApplication::processEvents();
            }
        }

        bool ClickOnDesktop(QWidget* widget, QPoint position)
        {
            if (!widget || !widget->isVisible() || !widget->isEnabled() || !widget->rect().contains(position))
            {
                return false;
            }
            auto* host = widget->window();
            auto* surface = host->windowHandle();
            auto* target = host->childAt(widget->mapTo(host, position));
            if (!surface || (target && target != widget && !widget->isAncestorOf(target)))
            {
                return false;
            }
            const QPoint point = widget->mapTo(host, position);
            if (SystemInput::Enabled())
            {
                const auto hwnd = reinterpret_cast<HWND>(surface->winId());
                const auto pos = SystemInput::ScreenPoint(hwnd, point * surface->devicePixelRatio());
                SystemInput::Request(hwnd, "click", pos.x, pos.y);
                return true;
            }
            // Dispatch a complete stationary click before pumping the hidden desktop.
            // Its system cursor stays elsewhere and would post an unrelated leave
            // between the press and release, cancelling an Outliner selection.
            WindowsMouse(surface, QEvent::MouseMove, point, Qt::NoButton);
            WindowsMouse(surface, QEvent::MouseButtonPress, point, Qt::LeftButton, false);
            WindowsMouse(surface, QEvent::MouseButtonRelease, point, Qt::LeftButton);
            return true;
        }

        // Only intercept the expected write failure for the deliberately blocked destination.
        struct ExpectedFailure final : AZ::Debug::TraceMessageBus::Handler
        {
            explicit ExpectedFailure(const char* filename = "b.json") : m_filename(filename) {}
            bool OnPreError(const char* window, const char*, int, const char*, const char* message) override
            {
                if (AZStd::string_view(window) == "AtomToolsDocumentSystem" &&
                    AZStd::string_view(message).find(m_filename) != AZStd::string_view::npos)
                {
                    ++count;
                    return true;
                }
                return false;
            }
            int count = 0;
            const char* m_filename;
        };

        struct Events final : AtomToolsDocumentNotificationBus::Handler
        {
            Events() { BusConnect(k_ceeMaterialToolId); }
            ~Events() override { BusDisconnect(); }
            void OnDocumentOpened(const AZ::Uuid&) override { ++opened; }
            void OnDocumentSaved(const AZ::Uuid&) override { ++saved; }
            int opened = 0;
            int saved = 0;
        };

#define CEE_CHECK(expr) do { if (!(expr)) { qCritical("Document test failed at %d: %s", __LINE__, #expr); return false; } } while (false)

        void AnswerDocumentDialogs(QTimer& responder, QList<QMessageBox::StandardButton>& answers)
        {
            QObject::connect(&responder, &QTimer::timeout, [&answers]()
            {
                // The active top-level may be an AzQtComponents decoration wrapper.
                for (auto* widget : QApplication::allWidgets())
                {
                    auto* box = qobject_cast<QMessageBox*>(widget);
                    if (!box || !box->isVisible())
                    {
                        continue;
                    }
                    if (!answers.isEmpty() && box->standardButtons().testFlag(answers.first()))
                    {
                        auto* button = box->button(answers.first());
                        if (qEnvironmentVariableIntValue("CEE_WINDOWS_INPUT") == 1)
                        {
                            if (!button || !ClickOnDesktop(button, button->rect().center()))
                            {
                                box->reject();
                                return;
                            }
                            qInfo("Windows dialog click %d", int(answers.first()));
                        }
                        else
                        {
                            button->click();
                        }
                        answers.removeFirst();
                    }
                    else
                    {
                        qInfo("CEE test dialog: %s", qPrintable(box->text()));
                        box->reject();
                    }
                    return;
                }
            });
            responder.start(25);
        }

        bool TestDocuments()
        {
            // A nested checkout or an installed O3DE must not supply the host's resource root.
            const QDir bin(QCoreApplication::applicationDirPath());
            CEE_CHECK(QDir(QString::fromUtf8(AZ::Utils::GetEnginePath().c_str())) == bin);
            CEE_CHECK(QDir(QString::fromUtf8(AZ::Utils::GetProjectPath().c_str())) == bin);
            CEE_CHECK(bin.exists("Assets/Editor/Icons/AssetBrowser/Folder_80.svg"));
            CEE_CHECK(bin.exists("Registry/application_lifecycle_events.setreg"));
            CEE_CHECK(QFile::exists(":/CrossEngineEditor/MaterialTypes/filament/LitOpaque.json"));
            CEE_CHECK(QFile::exists(":/CrossEngineEditor/MaterialTypes/rbfx/StandardPBR.json"));
            CEE_CHECK(!qApp->styleSheet().isEmpty());
            AZStd::vector<AssetEntryInfo> noProject;
            AZ::Interface<IEngineBackend>::Get()->GetAssetSource().EnumerateRoot(noProject);
            CEE_CHECK(noProject.empty());
            CEE_CHECK(QDir(EditorPaths::MaterialDirectory()) == QDir(QDir(EditorPaths::UserRoot()).filePath("Materials")));
            QTemporaryDir dir(QDir(EditorPaths::MaterialDirectory()).filePath("cee-docs-XXXXXX"));
            CEE_CHECK(dir.isValid());
            const auto level = dir.filePath(QStringLiteral("level.prefab"));
            auto* owner = AZ::Interface<PrefabLevelIO::Ownership>::Get();
            auto* system = AZ::Interface<PrefabLevelIO::Prefab::PrefabSystemComponentInterface>::Get();
            CEE_CHECK(owner && system);
            const auto id = owner->GetRootPrefabTemplateId();
            const auto source = owner->GetRootPrefabInstance()->get().GetTemplateSourcePath();
            AZStd::string before;
            CEE_CHECK(PrefabLevelIO::Snapshot(before));
            system->SetTemplateDirtyFlag(id, true);
            CEE_CHECK(PrefabLevelIO::Load("{", "broken.prefab") == PrefabLevelIO::LoadResult::Rejected);
            CEE_CHECK(PrefabLevelIO::Load("{}", "broken.prefab") == PrefabLevelIO::LoadResult::Rejected);
            CEE_CHECK(PrefabLevelIO::Load(R"({"ContainerEntity":{}})", "broken.prefab") == PrefabLevelIO::LoadResult::Rejected);
            CEE_CHECK(PrefabLevelIO::Load(R"({"ContainerEntity":{"Id":"root"},"Entities":{"child":{}}})", "broken.prefab")
                == PrefabLevelIO::LoadResult::Rejected);
            CEE_CHECK(PrefabLevelIO::Load(R"({"ContainerEntity":{"Id":"root"},"Instances":{"nested":null}})", "broken.prefab")
                == PrefabLevelIO::LoadResult::Rejected);
            CEE_CHECK(!PrefabLevelIO::Save(dir.filePath(QStringLiteral("missing/file.prefab"))));
            AZStd::string after;
            CEE_CHECK(PrefabLevelIO::Snapshot(after) && before == after);
            CEE_CHECK(owner->GetRootPrefabTemplateId() == id && system->IsTemplateDirty(id));
            CEE_CHECK(owner->GetRootPrefabInstance()->get().GetTemplateSourcePath() == source);
            CEE_CHECK(PrefabLevelIO::Save(level) && !system->IsTemplateDirty(id));
            CEE_CHECK(PrefabLevelIO::Load(before, level.toUtf8().constData()) == PrefabLevelIO::LoadResult::Loaded);
            CEE_CHECK(static_cast<CrossEngineEditorApplication*>(QCoreApplication::instance())->CreateNewLevel());
            CEE_CHECK(owner->GetRootPrefabInstance()->get().GetTemplateSourcePath() == source);
            qInfo("CEE Prefab tests passed");

            auto* docs = AtomToolsDocumentSystemRequestBus::FindFirstHandler(k_ceeMaterialToolId);
            CEE_CHECK(docs && docs->GetDocumentCount() == 0);
            Events events;
            QList<QMessageBox::StandardButton> answers;
            QTimer responder;
            AnswerDocumentDialogs(responder, answers);
            const AZStd::string pathA = dir.filePath(QStringLiteral("a.json")).toUtf8().constData();
            const AZStd::string pathB = dir.filePath(QStringLiteral("b.json")).toUtf8().constData();
            const auto a = docs->CreateDocumentFromFilePath({}, pathA);
            const auto b = docs->CreateDocumentFromFilePath({}, pathB);
            CEE_CHECK(!a.IsNull() && !b.IsNull() && events.opened == 2 && events.saved == 2);
            auto& materials = AZ::Interface<IEngineBackend>::Get()->GetMaterialSource();
            for (const auto& docId : { a, b })
            {
                auto* doc = static_cast<CeeMaterialDocument*>(AtomToolsDocumentRequestBus::FindFirstHandler(docId));
                CEE_CHECK(doc && doc->BeginEdit());
                CEE_CHECK(materials.SetPropertyValue(doc->GetHandle(), "metallic", 0.75f) == SetResult::Applied);
                CEE_CHECK(doc->EndEdit() && doc->IsModified());
            }
            EditorMainWindow* window = nullptr;
            for (auto* widget : QApplication::allWidgets())
            {
                if ((window = qobject_cast<EditorMainWindow*>(widget)))
                {
                    break;
                }
            }
            CEE_CHECK(window);
            CEE_CHECK(window->IsPanelOpen("MaterialInspectorDock") && window->IsPanelOpen("MaterialPreviewDock"));
            CEE_CHECK(window->FindMaterialPreviewPanel());
            auto* toolbar = window->findChild<CeeMaterialToolbar*>();
            CEE_CHECK(toolbar && toolbar->CurrentDocumentId() == b);
            window->RefreshMaterialToolbar();
            auto* documents = toolbar->findChild<QComboBox*>("MaterialDocuments");
            if (documents)
            {
                qInfo("Refresh material documents count=%d first='%s' active='%s'", documents->count(),
                    qPrintable(documents->itemText(0)), qPrintable(documents->currentText()));
            }
            CEE_CHECK(documents && documents->count() == 2 && documents->itemText(0) == "* a.json" &&
                documents->currentText() == "* b.json" && toolbar->CurrentDocumentId() == b);
            // AzQtComponents forces rich text for word wrapping on ToolTipChange.
            const auto path = documents->currentData(Qt::ToolTipRole).toString();
            CEE_CHECK(QFileInfo(path) == QFileInfo(QString::fromUtf8(pathB.c_str())));
            CEE_CHECK(QTextDocumentFragment::fromHtml(documents->toolTip()).toPlainText() == path);
            auto* actions = AZ::Interface<AzToolsFramework::ActionManagerInternalInterface>::Get();
            auto* undo = actions->GetAction("o3de.action.edit.undo");
            auto* redo = actions->GetAction("o3de.action.edit.redo");
            auto* docA = AtomToolsDocumentRequestBus::FindFirstHandler(a);
            auto* docB = AtomToolsDocumentRequestBus::FindFirstHandler(b);
            CEE_CHECK(docA && docB && docA->CanUndo() && docB->CanUndo());
            toolbar->UndoRequested();
            CEE_CHECK(docA->CanUndo() && docB->CanRedo() && !undo->isEnabled() && redo->isEnabled());
            undo->trigger();
            CEE_CHECK(docA->CanUndo() && !docA->CanRedo() && docB->CanRedo());
            redo->trigger();
            CEE_CHECK(docB->CanUndo() && !docB->CanRedo() && undo->isEnabled());
            answers = { QMessageBox::Cancel };
            toolbar->CloseRequested();
            CEE_CHECK(answers.isEmpty() && docs->GetDocumentCount() == 2);
            answers = { QMessageBox::Cancel };
            window->MarkSceneDirty();
            QCloseEvent close;
            QApplication::sendEvent(window, &close);
            CEE_CHECK(!close.isAccepted() && answers.isEmpty() && docs->GetDocumentCount() == 2);
            window->ClearSceneDirty();
            answers = { QMessageBox::Discard, QMessageBox::Cancel };
            CEE_CHECK(!docs->CloseAllDocuments() && answers.isEmpty() && docs->GetDocumentCount() == 2);
            // Replace one temporary destination with a directory to force a backend write failure.
            const auto target = QString::fromUtf8(pathB.c_str());
            CEE_CHECK(QFile::remove(target) && QDir().mkdir(target));
            answers = { QMessageBox::Save };
            ExpectedFailure error;
            error.BusConnect();
            CEE_CHECK(!docs->CloseDocument(b) && answers.isEmpty() && events.saved == 2);
            error.BusDisconnect();
            CEE_CHECK(error.count == 1 && docs->GetDocumentCount() == 2);
            CEE_CHECK(QDir().rmdir(target));
            answers = { QMessageBox::Save, QMessageBox::Save };
            CEE_CHECK(docs->CloseAllDocuments() && answers.isEmpty() && events.saved == 4);
            CEE_CHECK(docs->GetDocumentCount() == 0);
            CEE_CHECK(!documents->isEnabled() && documents->toolTip().isEmpty());
            for (const auto name : { "MaterialSave", "MaterialClose", "MaterialUndo", "MaterialRedo" })
            {
                auto* button = toolbar->findChild<QToolButton*>(name);
                CEE_CHECK(button && !button->isEnabled());
            }
            const auto reopened = docs->OpenDocument(pathA);
            CEE_CHECK(!reopened.IsNull() && events.opened == 3);
            CEE_CHECK(documents->isEnabled() && documents->currentText() == "a.json" &&
                toolbar->findChild<QToolButton*>("MaterialSave")->isEnabled() &&
                toolbar->findChild<QToolButton*>("MaterialClose")->isEnabled());
            auto* loaded = static_cast<CeeMaterialDocument*>(AtomToolsDocumentRequestBus::FindFirstHandler(reopened));
            CEE_CHECK(loaded && loaded->GetCurrentValues().at("metallic") == MaterialPropertyValue(0.75f));
            CEE_CHECK(docs->CloseDocument(reopened));
            return true;
        }

        bool TestGodotMaterial(EditorMainWindow& window, bool readBack)
        {
            auto* docs = AtomToolsDocumentSystemRequestBus::FindFirstHandler(k_ceeMaterialToolId);
            CEE_CHECK(docs && docs->GetDocumentCount() == 0);
            QList<QMessageBox::StandardButton> answers;
            QTimer responder;
            AnswerDocumentDialogs(responder, answers);
            const QDir project(qEnvironmentVariable("CEE_TEST_OUTPUT"));
            const auto file = project.filePath(QStringLiteral("standard.tres"));
            CEE_CHECK(project.exists("project.godot") && QFile::exists(file) == readBack);
            const AZStd::string path = file.toUtf8().constData();
            auto* backend = AZ::Interface<IEngineBackend>::Get();
            auto& source = backend->GetMaterialSource();
            const bool desktop = qEnvironmentVariableIntValue("CEE_WINDOWS_INPUT") == 1;
            if (desktop)
            {
                window.OpenViewPane("MaterialInspectorDock");
                QApplication::setActiveWindow(window.window());
                QApplication::processEvents();
            }
            auto* materialDock = window.GetPaneRegistry().Dock("MaterialInspectorDock");
            const auto clickTool = [&](const char* name)
            {
                auto* button = materialDock ? materialDock->findChild<QToolButton*>(name) : nullptr;
                int clicks = 0;
                if (!button)
                {
                    return false;
                }
                auto listener = QObject::connect(button, &QToolButton::clicked, [&clicks] { ++clicks; });
                const bool sent = ClickOnDesktop(button, button->rect().center());
                QObject::disconnect(listener);
                qInfo("Windows click %s count=%d", name, clicks);
                return sent && clicks == 1;
            };
            AZ::Uuid id;
            if (desktop)
            {
                CEE_CHECK(materialDock);
                auto* toolbar = materialDock->findChild<CeeMaterialToolbar*>();
                CEE_CHECK(toolbar);
                // Use Qt's file dialog on the isolated desktop. Only the
                // starting directory is supplied by the fixture.
                const bool previous = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
                QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
                QTimer picker;
                bool accepted = false;
                QObject::connect(&picker, &QTimer::timeout, [&]
                {
                    for (auto* widget : QApplication::allWidgets())
                    {
                        auto* dialog = qobject_cast<QFileDialog*>(widget);
                        if (!dialog || !dialog->isVisible())
                        {
                            continue;
                        }
                        picker.stop();
                        dialog->setDirectory(project.absolutePath());
                        QApplication::setActiveWindow(dialog->window());
                        QApplication::processEvents();
                        auto* edit = dialog->findChild<QLineEdit*>("fileNameEdit");
                        auto* box = dialog->findChild<QDialogButtonBox*>();
                        auto* button = box ? box->button(readBack ? QDialogButtonBox::Open : QDialogButtonBox::Save) : nullptr;
                        if (edit && button && ClickOnDesktop(edit, edit->rect().center()))
                        {
                            const auto handle = reinterpret_cast<HWND>(dialog->window()->winId());
                            WindowsKey(handle, 'A', true);
                            for (char ch : QByteArray("STANDARD.TRES"))
                            {
                                WindowsKey(handle, ch == '.' ? VK_OEM_PERIOD : ch);
                            }
                            if (auto* completer = edit->completer(); completer && completer->popup() && completer->popup()->isVisible())
                            {
                                WindowsKey(reinterpret_cast<HWND>(completer->popup()->window()->winId()), VK_ESCAPE);
                            }
                            qInfo("Windows material filename %s, button=%d, path=%s", qPrintable(edit->text()),
                                button->isEnabled(), qPrintable(dialog->selectedFiles().value(0)));
                            accepted = edit->text() == "standard.tres" && ClickOnDesktop(button, button->rect().center());
                        }
                        if (dialog->isVisible())
                        {
                            dialog->reject();
                            accepted = false;
                        }
                        return;
                    }
                });
                picker.start(50);
                const bool clicked = clickTool(readBack ? "MaterialOpen" : "MaterialNew");
                qInfo("Windows material dialog accepted=%d, documents=%zu", accepted, size_t(docs->GetDocumentCount()));
                QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, previous);
                QApplication::setActiveWindow(window.window());
                CEE_CHECK(clicked && accepted && docs->GetDocumentCount() == 1);
                id = toolbar->CurrentDocumentId();
            }
            else
            {
                id = readBack ? docs->OpenDocument(path) : docs->CreateDocumentFromFilePath({}, path);
            }
            CEE_CHECK(!id.IsNull());
            auto* doc = static_cast<CeeMaterialDocument*>(AtomToolsDocumentRequestBus::FindFirstHandler(id));
            CEE_CHECK(doc && !doc->IsModified() && doc->GetCurrentValues().contains("metallic"));
            CEE_CHECK(QFileInfo(QString::fromUtf8(doc->GetAbsolutePath().c_str())) == QFileInfo(file));
            QApplication::processEvents();
            auto* provider = AzToolsFramework::AssetBrowser::AssetBrowserComponentRequestBus::FindFirstHandler();
            auto* assets = provider ? provider->GetAssetBrowserModel() : nullptr;
            CEE_CHECK(assets && assets->findIndex(file).isValid());
            qInfo("Godot material indexed on %s", readBack ? "reopen" : "creation");
            if (!readBack)
            {
                const auto original = doc->GetCurrentValues().at("metallic");
                if (desktop)
                {
                    QApplication::setActiveWindow(window.window());
                    QApplication::processEvents();
                    CEE_CHECK(materialDock);
                    QPointer<QDoubleSpinBox> field;
                    for (auto* row : materialDock->findChildren<AzToolsFramework::PropertyRowWidget*>())
                    {
                        if (row->label() == "Metallic" && row->isVisible())
                        {
                            field = row->findChild<QDoubleSpinBox*>();
                            if (field)
                            {
                                break;
                            }
                        }
                    }
                    CEE_CHECK(field);
                    for (auto* parent = field->parentWidget(); parent; parent = parent->parentWidget())
                    {
                        if (auto* scroll = qobject_cast<QScrollArea*>(parent))
                        {
                            scroll->ensureWidgetVisible(field);
                        }
                    }
                    QApplication::processEvents();
                    CEE_CHECK(ClickOnDesktop(field, field->rect().center()));
                    const auto handle = reinterpret_cast<HWND>(window.window()->winId());
                    WindowsKey(handle, 'A', true);
                    for (UINT code : { int('0'), VK_OEM_PERIOD, int('7'), int('5'), VK_RETURN })
                    {
                        WindowsKey(handle, code);
                    }
                    qInfo("Windows metallic field %s", field ? qPrintable(field->text()) : "refreshed");
                }
                else
                {
                    CEE_CHECK(doc->BeginEdit());
                    CEE_CHECK(source.SetPropertyValue(doc->GetHandle(), "metallic", 0.75f) == SetResult::Applied);
                    CEE_CHECK(doc->EndEdit());
                }
                CEE_CHECK(doc->CanUndo() && doc->IsModified());
                answers = { QMessageBox::Cancel };
                if (desktop)
                {
                    CEE_CHECK(clickTool("MaterialClose"));
                    QApplication::setActiveWindow(window.window());
                    CEE_CHECK(clickTool("MaterialUndo"));
                }
                else
                {
                    CEE_CHECK(!docs->CloseDocument(id));
                    doc->Undo();
                }
                CEE_CHECK(answers.isEmpty() && docs->GetDocumentCount() == 1);
                CEE_CHECK(doc->CanRedo() && doc->GetCurrentValues().at("metallic") == original);
                if (desktop)
                {
                    CEE_CHECK(clickTool("MaterialRedo") && doc->IsModified() && !doc->CanRedo());
                    QFile disk(file);
                    CEE_CHECK(disk.open(QIODevice::ReadOnly));
                    const QByteArray before = disk.readAll();
                    disk.close();
                    FILE* locked = nullptr;
                    CEE_CHECK(!before.isEmpty() && _wfopen_s(&locked, file.toStdWString().c_str(), L"rb") == 0);
                    ExpectedFailure error("standard.tres");
                    error.BusConnect();
                    const bool clicked = clickTool("MaterialSave");
                    error.BusDisconnect();
                    std::fclose(locked);
                    CEE_CHECK(clicked && error.count == 1 && doc->IsModified() && doc->CanUndo() && !doc->CanRedo());
                    CEE_CHECK(disk.open(QIODevice::ReadOnly) && disk.readAll() == before);
                    disk.close();
                    CEE_CHECK(project.entryList({ ".cee-*" }, QDir::Files | QDir::Hidden).isEmpty());
                    qInfo("Windows locked material save kept %lld bytes and undo history", qlonglong(before.size()));
                    QApplication::setActiveWindow(window.window());
                    CEE_CHECK(clickTool("MaterialSave"));
                    CEE_CHECK(disk.open(QIODevice::ReadOnly) && disk.readAll() != before);
                }
                else
                {
                    doc->Redo();
                    CEE_CHECK(docs->SaveDocument(id));
                }
                CEE_CHECK(doc->CanUndo() && !doc->IsModified());
            }
            CEE_CHECK(doc->GetCurrentValues().at("metallic") == MaterialPropertyValue(0.75f));
            // One readback consumer at a time. The normal frame callback can
            // run while Godot dispatches native window messages.
            auto* previewPanel = window.FindMaterialPreviewPanel();
            CEE_CHECK(previewPanel);
            previewPanel->ClearDirty();
            source.SetPreviewMaterial(doc->GetHandle());
            AZStd::vector<AZ::u8> pixels;
            for (int attempt = 0; attempt < 6; ++attempt)
            {
                if (source.AcquirePreviewImage(512, 512, pixels) == PreviewResult::Updated)
                {
                    break;
                }
                EngineSession::BeginFrame();
                backend->Tick(1.0f / 60.0f);
            }
            CEE_CHECK(pixels.size() == 512 * 512 * 4);
            const QImage preview(pixels.data(), 512, 512, QImage::Format_RGBA8888);
            CEE_CHECK(preview.save(project.filePath(readBack ? "reopen.png" : "created.png")));
            CEE_CHECK(preview.pixel(256, 256) != preview.pixel(0, 0));
            if (qEnvironmentVariableIsSet("CEE_VISUAL_CASE"))
            {
                previewPanel->SetImageData(512, 512, pixels);
                auto* zoom = previewPanel->findChild<QComboBox*>("MaterialPreviewZoom");
                auto* checker = previewPanel->findChild<QToolButton*>("MaterialTransparencyGrid");
                CEE_CHECK(zoom && zoom->isVisible() && zoom->isEnabled() && zoom->currentData().toInt() == 0);
                CEE_CHECK(checker && checker->isVisible() && checker->isEnabled() && !checker->icon().isNull());
                const auto previewBody = [previewPanel]
                {
                    return previewPanel->grab(previewPanel->rect().adjusted(0, 39, 0, 0)).toImage();
                };
                const auto fitted = previewBody();
                checker->click();
                const auto grid = previewBody();
                CEE_CHECK(fitted != grid);
                zoom->setCurrentIndex(zoom->findData(25));
                CEE_CHECK(zoom->currentData().toInt() == 25 && grid != previewBody());
                zoom->setCurrentIndex(0);
                checker->click();
                CEE_CHECK(!doc->IsModified());
                auto* inspector = window.GetPaneRegistry().Dock("MaterialInspectorDock");
                CEE_CHECK(inspector && inspector->isVisible() && inspector->width() >= 256);
                CEE_CHECK(previewPanel->isVisible() && previewPanel->width() >= 180);
                auto* previewDock = window.GetPaneRegistry().Dock("MaterialPreviewDock");
                CEE_CHECK(previewDock && previewDock->windowTitle() == QFileInfo(file).fileName());
                auto* combo = inspector->findChild<QComboBox*>("MaterialDocuments");
                CEE_CHECK(combo && combo->currentText() == "standard.tres" && combo->isVisible());
                for (auto name : { "MaterialNew", "MaterialOpen", "MaterialSave", "MaterialClose", "MaterialUndo", "MaterialRedo" })
                {
                    auto* button = inspector->findChild<QToolButton*>(name);
                    CEE_CHECK(button && button->isVisible() && !button->icon().isNull());
                    CEE_CHECK(inspector->rect().contains(QRect(button->mapTo(inspector, QPoint()), button->size())));
                }
                qInfo("Material inspector %d, preview %d", inspector->width(), previewPanel->width());
                CEE_CHECK(window.window()->grab().save(project.filePath(readBack ? "material-reopen.png" : "material.png")));
            }
            CEE_CHECK((desktop ? clickTool("MaterialClose") : docs->CloseDocument(id)) && docs->GetDocumentCount() == 0);
            CEE_CHECK(!previewPanel->findChild<QComboBox*>("MaterialPreviewZoom")->isEnabled());
            for (const char* name : { "OutlinerDock", "InspectorDock" })
            {
                auto* pane = window.GetPaneRegistry().Dock(name);
                CEE_CHECK(pane && pane->isVisible());
            }
            return true;
        }

        bool TestPaths(EditorMainWindow& window)
        {
            using namespace AZ::SettingsRegistryMergeUtils;
            const QDir user(qEnvironmentVariable("CEE_USER_ROOT"));
            const QDir bin(QCoreApplication::applicationDirPath());
            qInfo("Paths: bin=%s cwd=%s user=%s", qPrintable(bin.path()), qPrintable(QDir::currentPath()), qPrintable(user.path()));
            CEE_CHECK(bin != QDir::current() && bin != user);
            CEE_CHECK(QDir(QString::fromUtf8(AZ::Utils::GetEnginePath().c_str())) == bin);
            CEE_CHECK(QDir(QString::fromUtf8(AZ::Utils::GetProjectPath().c_str())) == bin);
            auto* registry = AZ::SettingsRegistry::Get();
            auto* io = AZ::IO::FileIOBase::GetInstance();
            CEE_CHECK(registry && io);
            for (const auto* key : { FilePathKey_O3deManifestRootFolder, FilePathKey_ProjectUserPath,
                    FilePathKey_ProjectLogPath, FilePathKey_CacheProjectRootFolder, FilePathKey_CacheRootFolder, FilePathKey_DevWriteStorage })
            {
                AZ::IO::FixedMaxPath path;
                CEE_CHECK(registry->Get(path.Native(), key));
                const QString value = QDir::fromNativeSeparators(QString::fromUtf8(path.c_str()));
                qInfo("%s=%s", key, qPrintable(value));
                CEE_CHECK(value == user.path() || value.startsWith(user.path() + "/"));
                CEE_CHECK(QDir().mkpath(value));
                QTemporaryFile probe(QDir(value).filePath("test-XXXXXX"));
                CEE_CHECK(probe.open() && probe.write("OK") == 2 && probe.flush());
            }
            for (const auto* alias : { "@user@", "@usercache@", "@log@", "@products@" })
            {
                CEE_CHECK(io->GetAlias(alias));
                const auto path = QDir::fromNativeSeparators(QString::fromUtf8(io->GetAlias(alias)));
                qInfo("%s=%s", alias, qPrintable(path));
                CEE_CHECK(path == user.path() || path.startsWith(user.path() + "/"));
            }
            QSettings settings;
            CEE_CHECK(settings.fileName().startsWith(user.path() + "/"));
            settings.setValue("Probe/Unicode", QStringLiteral("用户"));
            settings.sync();
            CEE_CHECK(settings.status() == QSettings::NoError && QSettings().value("Probe/Unicode").toString() == QStringLiteral("用户"));
            CeePreferences preferences;
            preferences.m_autosaveIntervalMinutes = 13;
            preferences.Save();
            CEE_CHECK(user.exists("cee_preferences.setreg"));
            CeePreferences loaded;
            loaded.Load();
            CEE_CHECK(loaded.m_autosaveIntervalMinutes == 13);
            const auto exportedFile = user.filePath("导出.json");
            CEE_CHECK(loaded.Export(exportedFile));
            CeePreferences imported;
            CEE_CHECK(imported.Import(exportedFile) && imported.m_autosaveIntervalMinutes == 13);
            QFile invalid(exportedFile);
            CEE_CHECK(invalid.open(QIODevice::WriteOnly | QIODevice::Truncate));
            invalid.write(R"({"autosaveIntervalMinutes":0,"defaultGizmoStyle":80})");
            invalid.close();
            CEE_CHECK(!imported.Import(exportedFile) && imported.m_autosaveIntervalMinutes == 13);
            CEE_CHECK(!imported.Export(user.path()));

            auto& source = AZ::Interface<IEngineBackend>::Get()->GetAssetSource();
            AZStd::vector<AssetEntryInfo> entries;
            source.EnumerateRoot(entries);
            CEE_CHECK(entries.size() == 2 && entries[0].m_isFolder && entries[0].m_displayName == "folder");
            CEE_CHECK(!entries[1].m_isFolder && entries[1].m_displayName == "中文 file.json");
            AZStd::vector<AssetEntryInfo> children;
            source.EnumerateChildren(entries[0], children);
            CEE_CHECK(children.size() == 1 && children[0].m_displayName == "child.txt");
            children.clear();
            source.EnumerateChildren({ bin.path().toUtf8().constData(), "unrelated", true }, children);
            CEE_CHECK(children.empty());

            // Never point the migration test at real registry values.
            QTemporaryDir profile(user.filePath("migration-XXXXXX"));
            CEE_CHECK(profile.isValid());
            QSettings old(profile.filePath("old.ini"), QSettings::IniFormat);
            QSettings current(profile.filePath("new.ini"), QSettings::IniFormat);
            old.setValue("Session/geometry", QByteArray("abc"));
            old.setValue("Workspaces/Default/state", QByteArray("xyz"));
            old.setValue("HotKeys/cee.action.edit.undo", "Ctrl+U");
            current.setValue("HotKeys/cee.action.edit.undo", "Ctrl+K");
            CEE_CHECK(user.mkpath("user"));
            QFile xml(user.filePath("user/UserSettings.xml"));
            CEE_CHECK(xml.open(QFile::WriteOnly) && xml.write("old") == 3);
            xml.close();
            CEE_CHECK(EditorPaths::MigrateSettings(old, current, user.path(), profile.path()));
            CEE_CHECK(current.value("Session/geometry").toByteArray() == "abc");
            CEE_CHECK(current.value("Workspaces/Default/state").toByteArray() == "xyz");
            CEE_CHECK(current.value("HotKeys/cee.action.edit.undo").toString() == "Ctrl+K");
            QSettings backup(profile.filePath("Legacy/settings.ini"), QSettings::IniFormat);
            CEE_CHECK(backup.value("HotKeys/cee.action.edit.undo").toString() == "Ctrl+U");
            CEE_CHECK(QFileInfo::exists(profile.filePath("Legacy/cee_preferences.setreg")));
            CEE_CHECK(QFileInfo::exists(profile.filePath("cee_preferences.setreg")));
            current.remove("Session");
            old.setValue("Session/geometry", "changed");
            CEE_CHECK(EditorPaths::MigrateSettings(old, current, user.path(), profile.path()));
            CEE_CHECK(!current.contains("Session/geometry") && backup.value("Session/geometry").toByteArray() == "abc");
            CEE_CHECK(QFileInfo(profile.filePath("Legacy/UserSettings.xml")).size() == 3);
            CEE_CHECK(QFileInfo(profile.filePath("UserSettings.xml")).size() == 3);

            const QString project = QDir::current().filePath(QStringLiteral("工作 project"));
            CEE_CHECK(QDir(EditorPaths::MaterialDirectory()) == QDir(project));
            AZStd::string material = QDir(project).filePath(QStringLiteral("中文 file.json")).toUtf8().constData();
            CEE_CHECK(ValidateDocumentPath(material));
            AZStd::string installed = bin.filePath("test.json").toUtf8().constData();
            CEE_CHECK(!ValidateDocumentPath(installed));
            CEE_CHECK(GetPathsInSourceFoldersMatchingFilter([](const AZStd::string&) { return true; }).size() == 2);
            const QString name = QStringLiteral("中文 file.prefab");
            const QString copy = EditorPaths::RecoveryFile("null", project, name, {}, "prefab");
            CEE_CHECK(copy.startsWith(user.filePath("Recovery/null/")) && copy.endsWith(".prefab"));
            CEE_CHECK(copy == EditorPaths::RecoveryFile("null", project + "/.", QDir(project).filePath(name), {}, "prefab"));
            CEE_CHECK(copy != EditorPaths::RecoveryFile("null", project + "2", name, {}, "prefab"));
            CEE_CHECK(copy != EditorPaths::RecoveryFile("null", project, "folder/" + name, {}, "prefab"));
            CEE_CHECK(copy != EditorPaths::RecoveryFile("other", project, name, {}, "prefab"));
            CEE_CHECK(EditorPaths::RecoveryFile("null", project, {}, "one", "prefab") !=
                EditorPaths::RecoveryFile("null", project, {}, "two", "prefab"));
            CEE_CHECK(EditorPaths::RecoveryFile("godot", project, "res://test.scn", {}, "tscn").endsWith(".scn"));
            auto* owner = AZ::Interface<PrefabLevelIO::Ownership>::Get();
            auto* system = AZ::Interface<PrefabLevelIO::Prefab::PrefabSystemComponentInterface>::Get();
            auto* timer = window.findChild<QTimer*>("SceneAutosave");
            CEE_CHECK(owner && system && timer && timer->isActive());
            const auto id = owner->GetRootPrefabTemplateId();
            const auto before = owner->GetRootPrefabInstance()->get().GetTemplateSourcePath();
            window.SetSceneDocument(name);
            window.MarkSceneDirty();
            system->SetTemplateDirtyFlag(id, true);
            const auto title = window.windowTitle();
            CEE_CHECK(QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection));
            QFile saved(copy);
            CEE_CHECK(saved.open(QFile::ReadOnly) && QJsonDocument::fromJson(saved.readAll()).object().contains("ContainerEntity"));
            saved.close();
            CEE_CHECK(window.IsSceneDirty() && system->IsTemplateDirty(id) && window.windowTitle() == title);
            CEE_CHECK(owner->GetRootPrefabInstance()->get().GetTemplateSourcePath() == before);
            CEE_CHECK(QFile::remove(copy) && QDir().mkdir(copy));
            CEE_CHECK(QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection));
            CEE_CHECK(QFileInfo(copy).isDir() && window.IsSceneDirty() && system->IsTemplateDirty(id));
            CEE_CHECK(owner->GetRootPrefabInstance()->get().GetTemplateSourcePath() == before);
            system->SetTemplateDirtyFlag(id, false);
            return true;
        }

#undef CEE_CHECK

        using namespace AzToolsFramework;
        using namespace AzToolsFramework::AssetBrowser;
        constexpr const char* ProbePane = "CEE Sandbox Test Pane";

        struct VetoPane final : QWidget
        {
            bool refuse = true;
            void closeEvent(QCloseEvent* event) override { event->setAccepted(!refuse); }
        };

        struct CustomPane final : ViewPaneCallbackBus::Handler
        {
            CustomPane() { BusConnect("Custom Pane"); }
            ~CustomPane() override { BusDisconnect(); }
            AZ::u64 CreateViewPaneWidget() override
            {
                widget = new QWidget;
                return widget->winId();
            }
            QPointer<QWidget> widget;
        };

        struct StartupEvents final
            : EditorEventsBus::Handler
            , AssetBrowserComponentNotificationBus::Handler
        {
            explicit StartupEvents(const QByteArray& stage)
            {
                if (stage == "A4")
                {
                    EditorEventsBus::Handler::BusConnect();
                }
                if (stage == "A3")
                {
                    AssetBrowserComponentNotificationBus::Handler::BusConnect();
                }
            }

            ~StartupEvents() override
            {
                AssetBrowserComponentNotificationBus::Handler::BusDisconnect();
                EditorEventsBus::Handler::BusDisconnect();
            }

            void NotifyRegisterViews() override
            {
                order += 'R';
                EditorRequests::Bus::BroadcastResult(atRegistration, &EditorRequests::GetMainWindow);
                if (qgetenv("CEE_LAYOUT_CASE") == "missing")
                {
                    return;
                }
                ViewPaneOptions options;
                if (qEnvironmentVariableIsSet("CEE_LAYOUT_CASE"))
                {
                    options.preferedDockingArea = Qt::RightDockWidgetArea;
                    options.canHaveMultipleInstances = true;
                }
                options.shortcut = QKeySequence("Ctrl+Alt+F8");
                options.optionalMenuText = "Test registered pane";
                options.showOnToolsToolbar = true;
                options.toolbarIcon = ":/Icons/Eye.svg";
                RegisterViewPane<QWidget>(ProbePane, "Tests", options, [this](QWidget* parent)
                {
                    ++factories;
                    content = new QWidget(parent);
                    return content.data();
                });
            }
            void NotifyCentralWidgetInitialized() override
            {
                order += 'C';
                auto* manager = atRegistration ? atRegistration->findChild<ads::CDockManager*>() : nullptr;
                centralFirst = manager && manager->centralWidget() && manager->dockWidgetsMap().size() == 1;
            }
            void NotifyMainWindowInitialized(QMainWindow* window) override
            {
                order += 'W';
                atInitialization = window;
                selectionReady = GizmoControlRequestBus::HasHandlers();
                auto* manager = window->findChild<ads::CDockManager*>();
                panelsReady = manager && manager->findDockWidget("InspectorDock") && manager->findDockWidget(ProbePane);
            }
            void OnAssetBrowserComponentReady() override { ++ready; }

            QWidget* atRegistration = nullptr;
            QMainWindow* atInitialization = nullptr;
            QPointer<QWidget> content;
            QByteArray order;
            bool centralFirst = false;
            bool selectionReady = false;
            bool panelsReady = false;
            int factories = 0;
            int ready = 0;
        };

        // Report independent gaps in one launch. A failed assertion must never be
        // confused with a desktop timeout or a successful shutdown.
        struct SandboxChecks
        {
            void Check(bool ok, const char* subject)
            {
                if (!ok)
                {
                    qCritical("Sandbox failure: %s", subject);
                    ++failures;
                }
            }

            void NormalizeWindow(EditorMainWindow& window)
            {
                auto* host = window.window();
                const QDir out(qEnvironmentVariable("CEE_TEST_OUTPUT"));
                Check(host->isMaximized(), "first start maximizes the editor");
                qInfo("Initial host %dx%d, work area %dx%d, Outliner %d Inspector %d assets %d", host->width(), host->height(),
                    host->screen()->availableGeometry().width(), host->screen()->availableGeometry().height(),
                    window.GetPaneRegistry().Dock("OutlinerDock")->width(), window.GetPaneRegistry().Dock("InspectorDock")->width(),
                    window.GetPaneRegistry().Dock("AssetBrowserDock")->dockAreaWidget()->height());
                const int screenWidth = host->screen()->geometry().width();
                if (screenWidth >= 1920)
                {
                    Check(window.GetPaneRegistry().Dock("OutlinerDock")->width() == 323 &&
                        window.GetPaneRegistry().Dock("InspectorDock")->width() == qMin(421, screenWidth / 5),
                        "Sandbox factory sidebars on maximized startup");
                }
                Check(host->grab().save(out.filePath("initial.png")), "initial screen");
                QEventLoop loop;
                host->showNormal();
                QTimer::singleShot(150, &loop, &QEventLoop::quit);
                loop.exec();
                host->setGeometry(24, 24, 1602, 933);
                QTimer::singleShot(350, &loop, &QEventLoop::quit);
                loop.exec();
                Check(window.size() == QSize(1600, 900), "normalize the comparison window");
                auto* manager = window.findChild<ads::CDockManager*>();
                Check(manager && window.GetPaneRegistry().Dock("InspectorDock")->width() >= manager->width() / 6 &&
                    window.GetPaneRegistry().Dock("OutlinerDock")->width() >= manager->width() / 8,
                    "normal-size sidebars retain usable proportions");
            }

            void CaptureLayout(EditorMainWindow& window)
            {
                const QDir out(qEnvironmentVariable("CEE_TEST_OUTPUT"));
                const bool restart = qgetenv("CEE_VISUAL_CASE") == "restart";
                auto* inspector = window.GetPaneRegistry().Dock("InspectorDock");
                if (!inspector)
                {
                    Check(false, "visual comparison needs Inspector");
                    return;
                }
                qInfo("Host %dx%d, content %dx%d, font %s, locale %s", window.window()->width(),
                    window.window()->height(), window.width(), window.height(), qPrintable(window.font().toString()),
                    qPrintable(window.locale().name()));
                qInfo("Menu font %s (%s), menu %d, status %d", qPrintable(window.menuBar()->font().toString()),
                    qPrintable(window.menuBar()->fontInfo().family()), window.menuBar()->height(), window.statusBar()->height());
                for (auto* item : window.menuBar()->actions())
                {
                    const auto geometry = window.menuBar()->actionGeometry(item);
                    qInfo("Menu %s x=%d width=%d", qPrintable(item->text()), geometry.x(), geometry.width());
                }
                for (auto name : { "MainToolBar", "ToolsToolBar", "PlayControlsToolBar", "ViewportHeaderBar" })
                {
                    auto* bar = window.findChild<QToolBar*>(name);
                    Check(bar && bar->isVisible() && bar->iconSize() == QSize(16, 16), name);
                    if (bar)
                    {
                        qInfo("%s (%d,%d) %dx%d", name, bar->x(), bar->y(), bar->width(), bar->height());
                        const bool viewport = bar->objectName() == "ViewportHeaderBar";
                        Check(bar->height() == (viewport ? 39 : 29), "compact toolbar height");
                        Check(!viewport || bar->width() >= window.width() / 2, "usable viewport after leaving maximized mode");
                    }
                }
                auto* styles = window.findChild<QWidget*>("GizmoStyleSwitch");
                Check(styles && styles->isVisible() && styles->height() >= 24, "visible gizmo style buttons");
                qInfo("Outliner %d Inspector %d assets %d", window.GetPaneRegistry().Dock("OutlinerDock")->width(),
                    inspector->width(), window.GetPaneRegistry().Dock("AssetBrowserDock")->dockAreaWidget()->height());
                Check(inspector->isInFloatingContainer() == restart, "Inspector floating state persists across restart");
                Check(window.size() == QSize(1600, 900), "preserve the 1600 x 900 comparison area after startup");
                if (!restart)
                {
                    inspector->setFloating();
                    auto* screen = QGuiApplication::screens().last();
                    const QRect target(screen->availableGeometry().center() - QPoint(200, 250), QSize(400, 500));
                    // Match a move followed by a resize. A single cross-screen
                    // setGeometry computes its frame using the old Windows DPI.
                    inspector->window()->move(target.topLeft());
                    inspector->window()->setGeometry(target);
                }
                QEventLoop loop;
                QTimer::singleShot(500, &loop, &QEventLoop::quit);
                loop.exec();
                auto* floating = inspector->window();
                Check(floating->size() == QSize(400, 500), "retain the requested Inspector client size");
                qInfo("Inspector %s DPR %.2f", qPrintable(floating->screen()->name()), floating->devicePixelRatioF());
                const auto frame = floating->frameGeometry();
                const auto visible = frame.intersected(floating->screen()->availableGeometry());
                qInfo("Inspector frame %d,%d %dx%d visible %dx%d displays=%d", frame.x(), frame.y(),
                    frame.width(), frame.height(), visible.width(), visible.height(), int(QGuiApplication::screens().size()));
                Check(visible.top() == frame.top() && visible.width() >= qMin(frame.width(), 160) && visible.height() >= 24,
                    "floating Inspector title remains reachable after layout restore");
                Check(floating != window.window() && floating->isVisible() && floating->grab().save(out.filePath("floating.png")),
                    "visible Inspector floating window");
                Check(window.window()->grab().save(out.filePath("detached.png")), "capture host with detached Inspector");
            }

            void DragHost(QWidget* host, QScreen* target)
            {
                auto hwnd = reinterpret_cast<HWND>(host->winId());
                const QSize before = host->size();
                const auto start = SystemInput::ScreenPoint(hwnd, QPoint(host->width() / 2, 16) * host->devicePixelRatioF());
                const auto work = target->availableGeometry();
                const auto origin = target->geometry().topLeft();
                const auto end = origin + (QPoint(work.center().x(), work.y() + 55) - origin) * target->devicePixelRatio();
                SystemInput::Request(hwnd, "caption", start.x, start.y, end.x(), end.y());
                QEventLoop loop;
                QTimer::singleShot(450, &loop, &QEventLoop::quit);
                loop.exec();
                qInfo("System caption to %s, Qt DPR %.2f, host %d,%d %dx%d",
                    qPrintable(host->screen()->name()), host->devicePixelRatioF(),
                    host->x(), host->y(), host->width(), host->height());
                Check(host->screen() == target && host->devicePixelRatioF() == target->devicePixelRatio() &&
                    work.contains(host->frameGeometry().center()), "title drag moved the host to the requested display");
                if (qEnvironmentVariableIsEmpty("QT_SCREEN_SCALE_FACTORS"))
                {
                    Check(qAbs(host->width() - before.width()) <= 1 && qAbs(host->height() - before.height()) <= 1,
                        "native DPI transition retains logical client size within rounding");
                }
            }

            void DockInput(EditorMainWindow& window, bool observeRemoval)
            {
                const auto settle = []()
                {
                    QEventLoop loop;
                    QTimer::singleShot(450, &loop, &QEventLoop::quit);
                    loop.exec();
                };
                auto* host = window.window();
                auto* inspector = window.GetPaneRegistry().Dock("InspectorDock");
                auto* outliner = window.GetPaneRegistry().Dock("OutlinerDock");
                QPointer<QScreen> source = QGuiApplication::primaryScreen();
                const auto screens = QGuiApplication::screens();
                const bool mixed = qEnvironmentVariableIntValue("CEE_MIXED_DPI") == 1;
                QPointer<QScreen> target = mixed ? screens.value(1) : source.data();
                if (!source || !target || !inspector || !outliner ||
                    (mixed && (source == target || (!observeRemoval && source->devicePixelRatio() == target->devicePixelRatio()))))
                {
                    Check(false, "requested displays and default tools available");
                    return;
                }
                const auto area = source->availableGeometry();
                host->showNormal();
                settle();
                host->setGeometry(QRect(area.topLeft() + QPoint(20, 40),
                    QSize(area.width() * 2 / 3, area.height() * 4 / 5)));
                settle();
                if (observeRemoval)
                {
                    inspector->setFloating();
                    inspector->window()->setGeometry(QRect(target->availableGeometry().center() - QPoint(180, 200), QSize(360, 400)));
                    settle();
                    if (!target || inspector->window()->screen() != target)
                    {
                        Check(false, "Inspector on removable screen");
                        return;
                    }
                    QEventLoop change;
                    bool removed = false;
                    QObject::connect(qGuiApp, &QGuiApplication::screenRemoved, &change, [&](QScreen* screen)
                    {
                        qInfo("Windows display removed %s", qPrintable(screen->name()));
                        if (screen == target)
                        {
                            removed = true;
                            change.quit();
                        }
                    });
                    qInfo("Waiting for real screen removal: %s", qPrintable(target->name()));
                    QTimer::singleShot(60000, &change, &QEventLoop::quit);
                    change.exec();
                    settle();
                    const auto remaining = QGuiApplication::screens();
                    Check(removed && remaining.size() < screens.size(), "actual display removed while editor running");
                    for (auto* top : {host, inspector->window()})
                    {
                        const auto frame = top->frameGeometry();
                        const auto visible = frame.intersected(top->screen()->availableGeometry());
                        qInfo("After topology change %s frame=%dx%d visible=%dx%d", qPrintable(top->screen()->name()),
                            frame.width(), frame.height(), visible.width(), visible.height());
                        Check(remaining.contains(top->screen()) && top->isVisible() && visible.top() == frame.top() &&
                            visible.width() >= 160 && visible.height() >= 24, "window reachable on remaining display");
                    }
                    return;
                }
                auto* tab = inspector->tabWidget();
                const auto dockWidth = inspector->width();
                const auto hwnd = reinterpret_cast<HWND>(host->winId());
                const auto point = SystemInput::ScreenPoint(hwnd, tab->mapTo(host, tab->rect().center()) * host->devicePixelRatioF());
                const auto work = target->availableGeometry();
                const auto local = work.topLeft() - target->geometry().topLeft() +
                    QPoint(mixed ? work.width() / 3 : work.width() * 4 / 5, work.height() / 5);
                // Qt's per-monitor coordinates keep the native screen origin.
                const auto end = target->geometry().topLeft() + local * target->devicePixelRatio();
                SystemInput::Request(hwnd, "undock", point.x, point.y, end.x(), end.y());
                settle();
                auto* floating = inspector->window();
                qInfo("System undock %s DPR %.2f to %s DPR %.2f floating=%d",
                    qPrintable(host->screen()->name()), host->devicePixelRatioF(),
                    qPrintable(floating->screen()->name()), floating->devicePixelRatioF(), inspector->isInFloatingContainer());
                if (!target || !inspector->isInFloatingContainer() || floating == host || floating->screen() != target ||
                    floating->devicePixelRatioF() != target->devicePixelRatio())
                {
                    Check(false, "system drag floats Inspector on requested display");
                    return;
                }
                const QDir out(qEnvironmentVariable("CEE_TEST_OUTPUT"));
                qInfo("System float width %d -> %d, frame %dx%d", dockWidth, floating->width(),
                    floating->frameGeometry().width(), floating->frameGeometry().height());
                Check(qAbs(floating->width() - dockWidth) <= 1 &&
                    target->availableGeometry().contains(floating->frameGeometry()), "floating tool keeps its logical width and fits");
                Check(floating->grab().save(out.filePath("undocked.png")), "capture detached tool");
                const auto frame = reinterpret_cast<HWND>(floating->winId());
                const auto client = SystemInput::ScreenPoint(frame, {});
                RECT bounds{};
                if (!GetWindowRect(frame, &bounds) || client.y <= bounds.top)
                {
                    Check(false, "Inspector has native draggable caption");
                    return;
                }
                auto* destination = outliner->dockAreaWidget();
                const auto center = SystemInput::ScreenPoint(hwnd,
                    destination->mapTo(host, destination->rect().center()) * host->devicePixelRatioF());
                // Avoid the caption buttons even on narrow tools. GetWindowRect
                // includes the resize border, so use the lower part of the caption.
                const auto grabX = bounds.left + (bounds.right - bounds.left) / 4;
                const auto grabY = client.y - (client.y - bounds.top) / 3;
                SystemInput::Request(frame, "dock", grabX, grabY, center.x, center.y);
                settle();
                const bool docked = inspector->window() == host && !inspector->isInFloatingContainer() &&
                    inspector->dockAreaWidget() == outliner->dockAreaWidget();
                qInfo("System redock on %s DPR %.2f in Outliner area=%d", qPrintable(host->screen()->name()),
                    host->devicePixelRatioF(), docked);
                Check(docked && inspector->isVisible(), "system drag docks Inspector into the Outliner group");
                Check(host->grab().save(out.filePath("redocked.png")), "capture redocked host");
            }

            void Resources(EditorMainWindow& window)
            {
                QFile manifest(":/CeeTests/resources.csv");
                Check(manifest.open(QFile::ReadOnly), "resource manifest");
                QSet<QByteArray> urls;
                int required = 0;
                int available = 0;
                manifest.readLine();
                while (!manifest.atEnd())
                {
                    // The frozen CSV has unquoted, comma-free fields.
                    const auto row = manifest.readLine().trimmed().split(',');
                    Check(row.size() == 5, "resource manifest columns");
                    const auto path = row.value(2);
                    const bool exists = QFile::exists(QString::fromUtf8(path));
                    if (!urls.contains(path))
                    {
                        urls.insert(path);
                        qInfo("Resource %d %s (%s)", exists, path.constData(), row.value(1).constData());
                    }
                    if (row.value(1) == "Style/resources.qrc" || row.value(1) == "MainWindow.qrc")
                    {
                        ++required;
                        QFile resource(QString::fromUtf8(path));
                        const bool readable = exists && resource.open(QIODevice::ReadOnly)
                            && resource.size() > 0 && resource.readAll().size() == resource.size()
                            && resource.error() == QFileDevice::NoError;
                        available += readable;
                        Check(readable, path.constData());
                    }
                }
                qInfo("Sandbox URLs %lld, first batch %d/%d", qlonglong(urls.size()), available, required);
                Check(urls.size() == 291 && required == 172, "frozen resource inventory");
                for (auto path : { ":/controls/img/cvar_dark.bmp", ":/WelcomeScreenDialog/DefaultProjectImage.png" })
                {
                    Check(!QPixmap(QString::fromUtf8(path)).isNull(), path);
                }
                QFile style(":/Assets/Editor/Style/Editor.qss");
                Check(style.open(QFile::ReadOnly) && !style.readAll().trimmed().isEmpty(), "read Editor.qss");
                Check(!window.styleSheet().isEmpty(), "main window style");
                Check(window.objectName() == "MainWindow" && window.styleSheet().contains("ComponentPaletteWidget"),
                    "Editor.qss installed on MainWindow");
                Check(QFile::exists(":/Cards/img/UI20/Cards/menu_ico.svg"), "nested Editor.qss menu icon");
                Check(!qApp->windowIcon().pixmap(32).isNull() && !window.windowIcon().pixmap(32).isNull(), "editor application icon");
                int assets = 0;
                QDirIterator disk(QCoreApplication::applicationDirPath() + "/Assets/Editor", QDir::Files, QDirIterator::Subdirectories);
                while (disk.hasNext())
                {
                    QFile file(disk.next());
                    Check(file.open(QFile::ReadOnly), qPrintable(file.fileName()));
                    ++assets;
                }
                qInfo("Deployed editor files %d", assets);
                Check(assets >= 452, "deployed Assets/Editor inventory");
                auto* app = static_cast<CrossEngineEditorApplication*>(QCoreApplication::instance());
                const auto transform = azrtti_typeid<AzToolsFramework::Components::TransformComponent>();
                const auto hidden = azrtti_typeid<AzToolsFramework::Components::EditorOnlyEntityComponent>();
                const auto icon = QString::fromUtf8(app->GetComponentTypeEditorIcon(transform).c_str());
                Check(icon.endsWith("Icons/Components/Transform.svg") && !QIcon(icon).pixmap(16).isNull(), "Transform editor icon");
                Check(app->GetComponentIconPath(transform, AZ::Edit::Attributes::ViewportIcon, nullptr).ends_with("Viewport/Transform.svg"),
                    "Transform viewport icon");
                Check(app->GetComponentTypeEditorIcon(hidden).empty(), "HideIcon on EditorOnlyEntityComponent");
                auto* docks = window.findChild<ads::CDockManager*>();
                QLabel* label = nullptr;
                if (docks)
                {
                    for (auto* tab : docks->findChildren<ads::CDockWidgetTab*>())
                    {
                        if (tab->isVisible() && tab->isActiveTab())
                        {
                            label = tab->findChild<QLabel*>("dockWidgetTabLabel");
                            break;
                        }
                    }
                }
                Check(label && label->isEnabled(), "visible active ADS tab label");
                if (label)
                {
                    const auto normal = label->palette().color(QPalette::Active, QPalette::WindowText);
                    const auto disabled = label->palette().color(QPalette::Disabled, QPalette::WindowText);
                    qInfo("Active ADS label: %s, disabled: %s", qPrintable(normal.name()), qPrintable(disabled.name()));
                    Check(normal == QColor("#ffffff") && disabled == QColor("#808080"), "ADS active and disabled tab colors");
                }
                for (const auto* path : { ":/Application/res/o3de_editor.ico", ":/Icons/Eye.svg" })
                {
                    QIcon icon(QString::fromUtf8(path));
                    for (const auto mode : { QIcon::Normal, QIcon::Disabled })
                    {
                        for (qreal dpr : { 1.0, 1.5, 2.0 })
                        {
                            Check(!icon.pixmap(QSize(16, 16), dpr, mode).isNull(), path);
                        }
                    }
                }
            }

            template<class Open, class Interact>
            void DrivePicker(const char* subject, bool accept, Open open, Interact interact)
            {
                bool shown = false;
                QTimer responder;
                QObject::connect(&responder, &QTimer::timeout, [&]()
                {
                    // The active modal window can be a WindowDecorationWrapper.
                    for (auto* widget : QApplication::allWidgets())
                    {
                        auto* dialog = qobject_cast<AssetPickerDialog*>(widget);
                        if (!dialog || !dialog->isVisible())
                        {
                            continue;
                        }
                        responder.stop();
                        shown = true;
                        auto* tree = dialog->findChild<AssetBrowserTreeView*>();
                        auto* search = dialog->findChild<QLineEdit*>("textSearch");
                        Check(search && dialog->window()->focusWidget() == search, "picker starts with search focus");
                        // Hidden desktops need not activate a modal top-level.
                        // Activate only the window, leaving its chosen focus child intact.
                        QApplication::setActiveWindow(dialog->window());
                        Check(search && search->hasFocus() && QApplication::focusWidget() == search,
                            "active picker delivers keyboard focus to its search field");
                        Check(tree && tree->model()->rowCount() == 3, "only three matching JSON files displayed");
                        if (tree)
                        {
                            interact(*tree);
                        }
                        auto* box = dialog->findChild<QDialogButtonBox*>();
                        auto* ok = box ? box->button(QDialogButtonBox::Ok) : nullptr;
                        if (!accept && search && search->hasFocus())
                        {
                            QKeyEvent key(QEvent::KeyPress, Qt::Key_S, Qt::NoModifier, "s");
                            QApplication::sendEvent(QApplication::focusWidget(), &key);
                            Check(search->text() == "s", "first key filters without clicking the search box");
                        }
                        if (accept && ok && ok->isEnabled())
                        {
                            ok->click();
                        }
                        else
                        {
                            dialog->close();
                        }
                        return;
                    }
                });
                responder.start(100);
                open();
                Check(shown, subject);
            }

            void Picker(EditorMainWindow& window, const StartupEvents& events)
            {
                auto* provider = AssetBrowserComponentRequestBus::FindFirstHandler();
                auto* model = provider ? provider->GetAssetBrowserModel() : nullptr;
                auto* busy = provider ? provider->GetStyledBusyLabel() : nullptr;
                Check(model && model->GetRootEntry(), "GetAssetBrowserModel root");
                Check(provider && provider->AreEntriesReady() && events.ready == 1, "AreEntriesReady / OnAssetBrowserComponentReady");
                Check(busy && busy->GetIsBusy(), "GetStyledBusyLabel");
                if (busy)
                {
                    QImage frame(24, 24, QImage::Format_ARGB32_Premultiplied);
                    frame.fill(Qt::transparent);
                    const auto empty = frame;
                    QPainter painter(&frame);
                    busy->DrawTo(&painter, QRectF(frame.rect()));
                    painter.end();
                    Check(frame != empty, "busy icon draws into a thumbnail without a top-level window");
                }
                const QString path = QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("Picker project/sample.json");
                auto* browser = window.DockContent("AssetBrowserDock");
                Check(browser && browser->inherits("AzAssetBrowserWindow"), "original asset browser in ADS");
                Check(browser && browser->findChild<QWidget*>("m_tableView") && browser->findChild<QWidget*>("m_thumbnailView")
                    && browser->findChild<QWidget*>("m_assetBrowserListViewWidget"), "asset browser view modes");
                if (auto* treeMode = browser ? browser->findChild<QToolButton*>("m_treeViewButton") : nullptr)
                {
                    treeMode->click();
                }
                auto* tree = window.findChild<AssetBrowserTreeView*>();
                auto* proxy = tree ? qobject_cast<QAbstractProxyModel*>(tree->model()) : nullptr;
                Check(proxy && proxy->sourceModel() == model, "dock proxy uses application model");
                auto* refresh = window.findChild<QToolButton*>("RefreshAssets");
                auto* favorites = AssetBrowserFavoriteRequestBus::FindFirstHandler();
                Check(refresh && favorites, "asset refresh and favorites");
                AssetCompleterModel completer;
                completer.RefreshAssetList();
                Check(completer.rowCount() == 0, "source-only project has no product suggestions");
                completer.SetFetchEntryType(AssetBrowserEntry::AssetEntryType::Source);
                completer.RefreshAssetList();
                Check(completer.rowCount() == 4 && !completer.GetAssetIdFromIndex(completer.index(0, 0)).IsValid(),
                    "source suggestions have no product IDs");
                int resets = 0;
                QObject observer;
                if (model)
                {
                    QObject::connect(model, &QAbstractItemModel::modelReset, &observer, [&]() { ++resets; });
                }
                // RegExpFilter requires a match spanning the entire display name.
                auto selection = AssetSelectionModel::SourceAssetTypeSelection(QRegularExpression(QStringLiteral(R"(^.*\.json$)")));
                selection.SetSelectedFilePath(path.toUtf8().constData());
                for (const bool accept : { true, false })
                {
                    DrivePicker(accept ? "PickAssets dialog" : "BrowseForAssets dialog", accept, [&]()
                    {
                        if (accept && provider)
                        {
                            provider->PickAssets(selection, &window);
                        }
                        else
                        {
                            EditorRequests::Bus::Broadcast(&EditorRequests::BrowseForAssets, selection);
                        }
                    }, [&](AssetBrowserTreeView& pickerTree)
                    {
                        auto* filter = qobject_cast<QAbstractProxyModel*>(pickerTree.model());
                        Check(filter && filter->sourceModel() == model, "picker shares application model");
                        Check(pickerTree.selectionMode() == QAbstractItemView::SingleSelection, "single selection mode");
                        if (accept && refresh)
                        {
                            const auto image = QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("picker.png");
                            auto* dialog = pickerTree.window()->findChild<AssetPickerDialog*>();
                            if (dialog)
                            {
                                qInfo("Picker client %dx%d, minimum %dx%d, hint %dx%d", dialog->width(), dialog->height(),
                                    dialog->minimumWidth(), dialog->minimumHeight(), dialog->sizeHint().width(), dialog->sizeHint().height());
                            }
                            Check(pickerTree.window()->grab().save(image), "picker screenshot");
                            QFile added(QFileInfo(path).dir().filePath("new.txt"));
                            Check(added.open(QFile::WriteOnly), "new file during picker");
                            added.close();
                            refresh->click();
                            refresh->click();
                            Check(resets == 0, "picker defers refresh");
                        }
                    });
                    if (accept)
                    {
                        const auto* entry = selection.GetResult();
                        Check(selection.GetResults().size() == 1 && entry &&
                            QFileInfo(QString::fromUtf8(entry->GetFullPath().c_str())) == QFileInfo(path), "picker returned sample.json");
                        Check(!resets, "selection survives until caller reads it");
                        if (entry && favorites)
                        {
                            favorites->AddFavoriteAsset(entry);
                        }
                        selection.GetResults().clear();
                        QApplication::processEvents();
                        Check(resets == 1 && events.ready == 1 && provider && provider->GetAssetBrowserModel() == model,
                            "one queued reset, no second ready signal");
                        Check(completer.rowCount() == 5, "source suggestions reloaded after reset");
                        if (tree && favorites)
                        {
                            tree->SelectFileAtPath(path.toUtf8().constData());
                            const auto selected = tree->GetSelectedAssets();
                            Check(selected.size() == 1 && favorites->GetIsFavoriteAsset(selected.front()),
                                "favorite resolves to current tree entry");
                            selection.GetResults() = selected; // A subsequent cancellation must clear this live result.
                        }
                    }
                    else
                    {
                        Check(selection.GetResults().empty(), "cancel clears prior selection");
                    }
                }
                selection.SetMultiselect(true);
                DrivePicker("multiple file picker", true, [&]()
                {
                    EditorRequests::Bus::Broadcast(&EditorRequests::BrowseForAssets, selection);
                }, [&](AssetBrowserTreeView& pickerTree)
                {
                    Check(pickerTree.selectionMode() == QAbstractItemView::ExtendedSelection, "multiple selection mode");
                    pickerTree.selectAll();
                });
                Check(selection.GetResults().size() == 3, "multiple selection returns all filtered files");
                qInfo("Asset picker resets=%d, ready=%d, selected=%d, source suggestions=%d",
                    resets, events.ready, int(selection.GetResults().size()), completer.rowCount());
                TestMaterialPicker(path, window);
                selection.GetResults().clear();
                if (browser && tree && refresh && favorites && model)
                {
                    BrowserViews(window, browser, tree, refresh, model, QFileInfo(path).dir());
                }
            }

            void BrowserViews(EditorMainWindow& window, QWidget* browser, AssetBrowserTreeView* tree,
                QToolButton* refresh, AssetBrowserModel* model, const QDir& project)
            {
                // Wait for the original debounced search and proxy model resets.
                const auto settle = []()
                {
                    QEventLoop loop;
                    QTimer::singleShot(350, &loop, &QEventLoop::quit);
                    loop.exec();
                };
                const auto entryAt = [](const QModelIndex& index)
                {
                    return index.data(AssetBrowserModel::Roles::EntryRole).value<const AssetBrowserEntry*>();
                };
                const auto find = [&](QAbstractItemView* view, const QString& name)
                {
                    auto* source = view->model();
                    for (int row = 0; row < source->rowCount(view->rootIndex()); ++row)
                    {
                        auto index = source->index(row, 0, view->rootIndex());
                        if (const auto* entry = entryAt(index); entry && entry->GetDisplayName() == name)
                        {
                            return index;
                        }
                    }
                    return QModelIndex{};
                };
                auto* search = browser->findChild<SearchWidget*>("m_searchWidget");
                auto* menu = browser->findChild<QAction*>("OpenAnotherAssetBrowser");
                auto* list = browser->findChild<QAbstractItemView*>("m_assetBrowserListViewWidget");
                auto* stackTable = browser->findChild<QWidget*>("m_tableView");
                auto* stackThumb = browser->findChild<QWidget*>("m_thumbnailView");
                auto* table = stackTable ? stackTable->findChild<QAbstractItemView*>() : nullptr;
                auto* thumb = stackThumb ? stackThumb->findChild<QAbstractItemView*>() : nullptr;
                auto* treeMode = browser->findChild<QToolButton*>("m_treeViewButton");
                auto* tableMode = browser->findChild<QToolButton*>("m_tableViewButton");
                auto* thumbMode = browser->findChild<QToolButton*>("m_thumbnailViewButton");
                const bool ready = search && menu && list && table && thumb && treeMode && tableMode && thumbMode;
                Check(ready, "original browser controls");
                if (!ready)
                {
                    return;
                }
                auto& panes = window.GetPaneRegistry();
                panes.Open("AssetBrowserDock");
                Check(project.mkpath("nested"), "create nested browser fixture");
                const auto material = project.filePath("nested/wood.material");
                QFile file(material);
                Check(file.open(QFile::WriteOnly) && file.write(R"({"m_schema":{"m_id":"test","m_groups":[]},"m_values":{}})") > 0,
                    "write nested test material");
                file.close();
                refresh->click();
                settle();
                Check(tree->isVisible() && find(tree, "sample.json").isValid() && find(tree, "nested").isValid(), "root tree entries");
                auto* selector = search->findChild<QToolButton*>("assetTypeSelector");
                Check(selector && selector->isVisible() && search->GetTypeFilterCount() > 0 &&
                    !refresh->icon().pixmap(16).isNull(), "source type selector and refresh icon");
                search->SetFilterState({}, "Material", true);
                settle();
                Check(find(tree, "nested").isValid() && !find(tree, "sample.json").isValid(),
                    "material filter keeps the nested match and excludes unrelated sources");
                search->SetFilterState({}, "JSON", true);
                settle();
                Check(find(tree, "nested").isValid() && find(tree, "sample.json").isValid() && !find(tree, "new.txt").isValid(),
                    "source types combine by union");
                search->ClearTypeFilter();
                settle();
                Check(find(tree, "new.txt").isValid(), "clearing source filters restores the full tree");
                tree->SelectFileAtPath(material.toUtf8().constData());
                const auto selected = tree->GetSelectedAssets();
                Check(selected.size() == 1 && selected.front()->GetDisplayPath() == "nested", "nested display path");
                refresh->click();
                settle();
                auto current = tree->GetSelectedAssets();
                Check(current.size() == 1 && current.front()->GetName() == "wood.material" && tree->isExpanded(find(tree, "nested")),
                    "restore tree selection and expansion on refresh");
                tree->clearSelection();
                thumbMode->click();
                settle();
                const auto sample = find(thumb, "sample.json");
                Check(browser->grab().save(project.absoluteFilePath("../thumbnails.png")), "thumbnail screenshot");
                qInfo("Thumbnail view %s visible=%d, size=%dx%d, root=%s, rows=%d, sample=%d, width=%d",
                    thumb->metaObject()->className(), thumb->isVisible(), thumb->width(), thumb->height(),
                    qPrintable(thumb->rootIndex().data().toString()), thumb->model()->rowCount(thumb->rootIndex()),
                    sample.row(), thumb->visualRect(sample).width());
                Check(thumb->isVisible() && sample.isValid() && !thumb->visualRect(sample).isEmpty(), "thumbnail renders a root file");
                search->SetFilterString("wood");
                settle();
                Check(browser->grab().save(project.absoluteFilePath("../thumbnail-search.png")), "thumbnail search screenshot");
                const auto nestedFolder = find(thumb, "nested");
                const auto nestedMatch = thumb->model()->index(0, 0, nestedFolder);
                qInfo("Filtered thumbnails: folder row=%d, child row=%d, width=%d", nestedFolder.row(),
                    nestedMatch.row(), thumb->visualRect(nestedMatch).width());
                Check(nestedFolder.isValid() && entryAt(nestedMatch) && entryAt(nestedMatch)->GetName() == "wood.material"
                    && !thumb->visualRect(nestedMatch).isEmpty(), "thumbnail search renders nested result");
                search->SetFilterString("");
                settle();
                tableMode->click();
                settle();
                Check(table->isVisible() && find(table, "sample.json").isValid(), "table renders a root file");
                tree->SelectFileAtPath(material.toUtf8().constData());
                settle();
                Check(find(table, "wood.material").isValid(), "table follows folder selection");
                search->SetFilterString("wood");
                settle();
                Check(table->isVisible() && find(table, "wood.material").isValid() && table->model()->rowCount() == 1,
                    "filtered table flattens nested matches");
                treeMode->click();
                settle();
                auto match = find(list, "wood.material");
                Check(list->isVisible() && match.isValid() && list->model()->rowCount() == 1 && list->model()->columnCount() == 2,
                    "flat list shows only the nested search result with path");
                if (match.isValid())
                {
                    list->selectionModel()->select(match, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
                    search->addFavoriteEntriesPressed();
                    std::unique_ptr<QMimeData> drag(list->model()->mimeData({ match }));
                    Check(drag && drag->hasUrls() && QFileInfo(drag->urls().front().toLocalFile()) == QFileInfo(material),
                        "asset drag carries local file for viewport");
                }
                menu->trigger();
                settle();
                auto* secondDock = panes.Dock("AssetBrowserDock", "2");
                QPointer<QWidget> second = secondDock ? secondDock->widget() : nullptr;
                auto* secondTree = second ? second->findChild<AssetBrowserTreeView*>() : nullptr;
                auto* secondProxy = secondTree ? qobject_cast<QAbstractProxyModel*>(secondTree->model()) : nullptr;
                auto* secondSearch = second ? second->findChild<SearchWidget*>() : nullptr;
                auto* secondMode = second ? second->findChild<QToolButton*>("m_treeViewButton") : nullptr;
                auto* secondList = second ? second->findChild<QAbstractItemView*>("m_assetBrowserListViewWidget") : nullptr;
                Check(second && second != browser && second->inherits("AzAssetBrowserWindow") && secondProxy
                    && secondProxy != tree->model() && secondProxy->sourceModel() == model && !model->GetFilterModel(),
                    "second ADS browser shares only the source model");
                if (secondSearch && secondMode && secondList)
                {
                    secondMode->click();
                    secondSearch->SetFilterString("alpha");
                    settle();
                    refresh->click();
                    settle();
                    match = find(list, "wood.material");
                    Check(find(secondList, "alpha.json").isValid() && secondList->model()->rowCount() == 1
                        && match.isValid() && list->model()->rowCount() == 1, "independent searches survive refresh");
                    auto* favorites = AssetBrowserFavoriteRequestBus::FindFirstHandler();
                    Check(match.isValid() && favorites->GetIsFavoriteAsset(entryAt(match)), "list favorite resolves after refresh");
                    Check(secondList->isVisible() && secondList->viewport()->height() > 0, "second list has usable space");
                    Check(window.grab().save(project.absoluteFilePath("../browsers.png")), "two browser screenshot");
                    secondSearch->SetFilterString("");
                    settle();
                    auto* favoriteView = second->findChild<QAbstractItemView*>("m_assetBrowserFavoritesWidget");
                    auto* items = favoriteView ? qobject_cast<AssetBrowserFavoritesModel*>(favoriteView->model()) : nullptr;
                    if (items)
                    {
                        const auto root = items->index(0, 0);
                        for (int row = 0; row < items->rowCount(root); ++row)
                        {
                            const auto favorite = items->index(row, 0, root);
                            if (favorite.data().toString() == "wood.material")
                            {
                                items->Select(favorite);
                                break;
                            }
                        }
                    }
                    settle();
                    const auto selection = secondTree->GetSelectedAssets();
                    Check(selection.size() == 1 && selection.front()->GetName() == "wood.material"
                        && find(list, "wood.material").isValid(), "favorite navigates only its own browser");
                }
                Check(panes.Close("AssetBrowserDock", "2"), "close second browser");
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                Check(!second, "second browser releases its proxies");
                menu->trigger();
                settle();
                Check(secondDock && panes.Dock("AssetBrowserDock", "2") == secondDock && secondDock->widget()
                    && !panes.Dock("AssetBrowserDock", "3"), "reopen reuses the second dock");
                panes.Close("AssetBrowserDock", "2");
                search->SetFilterString("sample");
                settle();
                Check(find(list, "sample.json").isValid() && list->model()->rowCount() == 1, "primary search after secondary closed");
                search->SetFilterString("");
                settle();
                // Null reads JSON. Register the same document factory for the fixture suffix
                // to exercise CEE's .material route without a native material SDK.
                auto* docs = AtomToolsDocumentSystemRequestBus::FindFirstHandler(k_ceeMaterialToolId);
                const auto folder = find(tree, "nested");
                const auto index = tree->model()->index(0, 0, folder);
                if (docs && folder.isValid() && entryAt(index) && entryAt(index)->GetName() == "wood.material")
                {
                    auto type = CeeMaterialDocument::BuildDocumentTypeInfo();
                    type.m_supportedExtensionsToOpen.emplace_back("Test material", "material");
                    docs->RegisterDocumentType(type);
                    Events events;
                    tree->doubleClicked(index);
                    Check(events.opened == 1 && docs->GetDocumentCount() == 1, "tree double-click opens one CEE material");
                    Check(docs->CloseAllDocuments(), "close test material");
                    panes.Open("AssetBrowserDock");
                    settle();
                    tree->clearSelection();
                    const auto destination = find(tree, "nested");
                    tree->selectionModel()->select(destination, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
                    settle();
                    auto* create = browser->findChild<QToolButton*>("m_createButton");
                    auto* popup = create ? create->menu() : nullptr;
                    const auto creator = [popup](const QString& id) -> QAction*
                    {
                        if (popup)
                        {
                            for (auto* item : popup->actions())
                            {
                                if (item->data().toString() == id) { return item; }
                            }
                        }
                        return nullptr;
                    };
                    QPointer<QAction> action = creator("cee.material");
                    qInfo("Create asset visible=%d selection=%zu directory=%s enabled=%d action=%s", tree->isVisible(),
                        tree->GetSelectedAssets().size(), entryAt(destination) ? entryAt(destination)->GetFullPath().c_str() : "",
                        create && create->isEnabled(), action ? qPrintable(action->text()) : "");
                    if (!action || !create->isEnabled() || action->text() != "New Material" || action->icon().pixmap(16).isNull())
                    {
                        Check(false, "selected source directory offers material creation");
                        return;
                    }
                    const auto target = project.absoluteFilePath("nested/Material.json");
                    const bool previous = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
                    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
                    for (bool accept : { false, true })
                    {
                        bool seen = false;
                        QObject lifetime;
                        QTimer::singleShot(150, &lifetime, [&]()
                        {
                            auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
                            seen = dialog && QFileInfo(dialog->selectedFiles().value(0)) == QFileInfo(target);
                            if (dialog && seen && accept)
                            {
                                QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
                            }
                            else if (dialog)
                            {
                                QMetaObject::invokeMethod(dialog, "reject", Qt::DirectConnection);
                            }
                        });
                        if (!action)
                        {
                            Check(false, "asset creator retained after cancel");
                            break;
                        }
                        action->trigger();
                        settle();
                        Check(seen && QFileInfo::exists(target) == accept && docs->GetDocumentCount() == unsigned(accept),
                            accept ? "create a material in the chosen source folder" : "cancel leaves folder and documents unchanged");
                    }
                    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, previous);
                    Check(docs->CloseAllDocuments(), "close browser-created material");
                    const auto refreshed = find(tree, "nested");
                    Check(refreshed.isValid() && tree->model()->rowCount(refreshed) == 2,
                        "browser refresh includes newly created material");
                    const auto reopened = docs->OpenDocument(target.toUtf8().constData());
                    Check(!reopened.IsNull() && docs->CloseDocument(reopened), "browser-created material reopens");
                    panes.Open("AssetBrowserDock");
                    tree->SelectFileAtPath(target.toUtf8().constData());
                    settle();
                    auto* folderAction = creator("Folder_Creator");
                    const auto files = tree->GetSelectedAssets();
                    if (!folderAction || !create->isEnabled() || files.size() != 1 || files.front()->GetName() != "Material.json")
                    {
                        Check(false, "file selection offers the folder creator");
                        return;
                    }
                    folderAction->trigger();
                    settle();
                    Check(QFileInfo(project.filePath("nested/New Folder")).isDir() && QFileInfo(target).isFile() &&
                        tree->model()->rowCount(find(tree, "nested")) == 3,
                        "new folder is a sibling of the selected source and refreshes the tree");
                }
                else
                {
                    Check(false, "nested material found after clearing search");
                }
            }

            void TestMaterialPicker(const QString& path, EditorMainWindow& window)
            {
                PropertyStringFilePathCtrl field(&window);
                AZ::AttributeData<AZStd::string> extension(AZStd::string("json"));
                PropertyAttributeReader reader(nullptr, &extension);
                field.ConsumeAttribute(AZ_CRC_CE("Extensions"), &reader);
                for (bool accept : { true, false })
                {
                    DrivePicker("material file picker", accept, [&]() { field.EditValue(); }, [&](AssetBrowserTreeView& tree)
                    {
                        if (accept)
                        {
                            tree.SelectFileAtPath(path.toUtf8().constData());
                        }
                        const auto selected = tree.GetSelectedAssets();
                        Check(selected.size() == 1 && selected.front()->GetName() == "sample.json",
                            "material file selection or preselection");
                        if (!accept)
                        {
                            const auto other = QFileInfo(path).dir().filePath("alpha.json");
                            tree.SelectFileAtPath(other.toUtf8().constData());
                            const auto changed = tree.GetSelectedAssets();
                            Check(changed.size() == 1 && changed.front()->GetName() == "alpha.json", "change before cancel");
                        }
                    });
                    Check(QFileInfo(QString::fromUtf8(GetPathWithoutAlias(field.GetValue()).c_str())) == QFileInfo(path),
                        accept ? "material field accepted path" : "cancel preserves material field");
                }
            }

            void Panes(EditorMainWindow& window, const StartupEvents& events)
            {
                qInfo("Startup notifications '%s' (register, central, main)", events.order.constData());
                Check(events.order == "RCW", "NotifyRegisterViews -> NotifyCentralWidgetInitialized -> NotifyMainWindowInitialized");
                Check(events.atRegistration == &window && events.atInitialization == &window, "published main window during startup");
                auto* docks = window.findChild<ads::CDockManager*>();
                auto dock = [this, docks](const char* key)
                {
                    auto* result = docks ? docks->findDockWidget(QString::fromUtf8(key)) : nullptr;
                    Check(result != nullptr, key);
                    return result;
                };
                Check(events.centralFirst && events.panelsReady, "central dock first, pane shells before main notification");
                Check(events.selectionReady && GizmoControlRequestBus::HasHandlers(), "CEE viewport selection installed after central notification");
                Check(!events.factories && !GetViewPaneWidget<QWidget>(ProbePane), "factory deferred until first open");
                auto* viewport = dock("ViewportDock");
                Check(docks && docks->centralWidget() == viewport, "central ViewportDock");
                auto* assets = dock("AssetBrowserDock");
                auto* console = dock("ConsoleDock");
                Check(assets && console && assets->dockAreaWidget() && assets->dockAreaWidget() == console->dockAreaWidget()
                    && assets->dockAreaWidget()->currentDockWidget() == assets, "Asset Browser active in Console tab group");
                for (const auto* key : { "OutlinerDock", "InspectorDock" })
                {
                    auto* pane = dock(key);
                    Check(pane && !pane->isClosed(), key);
                }
                for (const auto* key : { "MaterialInspectorDock", "MaterialPreviewDock" })
                {
                    auto* pane = dock(key);
                    Check(pane && pane->isClosed(), key);
                }
                OpenViewPane(ProbePane);
                OpenViewPane(ProbePane);
                qInfo("Test pane factory calls %d", events.factories);
                Check(events.factories == 1 && events.content && GetViewPaneWidget<QWidget>(ProbePane) == events.content,
                    "OpenViewPane twice and GetViewPaneWidget");
                CloseViewPane(ProbePane);
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                Check(!events.content && !GetViewPaneWidget<QWidget>(ProbePane), "deletable pane destroyed on close");
                OpenViewPane(ProbePane);
                Check(events.factories == 2 && events.content, "factory invoked again on reopen");
                auto* actions = AZ::Interface<ActionManagerInternalInterface>::Get();
                auto* menus = AZ::Interface<MenuManagerInternalInterface>::Get();
                auto* tools = menus->GetMenu(AZStd::string(EditorIdentifiers::ToolsMenuIdentifier));
                auto* view = menus->GetMenu(AZStd::string(EditorIdentifiers::ViewMenuIdentifier));
                auto* toolbar = window.findChild<QToolBar*>("ToolsToolBar");
                auto* open = actions->GetAction("cee.action.tools.open.CEE Sandbox Test Pane");
                auto* toggle = actions->GetAction("cee.action.view.panel.CEE Sandbox Test Pane");
                Check(open && tools && tools->actions().count(open) == 1 && open->text() == "Test registered pane" &&
                    open->shortcut() == QKeySequence("Ctrl+Alt+F8"), "Tools menu text and shortcut");
                Check(open && !open->icon().isNull() && toolbar && toolbar->actions().contains(open), "same Tools action and icon on toolbar");
                CloseViewPane(ProbePane);
                if (open && tools && tools->actions().contains(open))
                {
                    open->trigger();
                }
                Check(events.factories == 3 && toggle && toggle->isChecked(), "Tools opens once and updates View checkmark");
                CloseViewPane(ProbePane);
                QKeyEvent shortcut(QEvent::ShortcutOverride, Qt::Key_F8, Qt::ControlModifier | Qt::AltModifier);
                QApplication::sendEvent(&window, &shortcut);
                QKeyEvent press(QEvent::KeyPress, Qt::Key_F8, shortcut.modifiers());
                QApplication::sendEvent(&window, &press);
                Check(shortcut.isAccepted() && events.factories == 4 && window.IsPanelOpen(ProbePane), "pane hotkey opens once");
                if (open)
                {
                    // An extension can expose a context action on its widget too.
                    // Count the actual signal, since reopening the same pane is idempotent.
                    window.addAction(open);
                    int triggered = 0;
                    const auto connection = QObject::connect(open, &QAction::triggered, [&triggered] { ++triggered; });
                    // QApplication generates ShortcutOverride for this press.
                    QKeyEvent sharedPress(QEvent::KeyPress, Qt::Key_F8, shortcut.modifiers());
                    QApplication::sendEvent(&window, &sharedPress);
                    qInfo("Shared context/widget action triggers=%d repeat=%d", triggered, open->autoRepeat());
                    Check(triggered == 1 && !open->autoRepeat(), "one shortcut per shared action");
                    triggered = 0;
                    QShortcutEvent activated(open->shortcut());
                    QApplication::sendEvent(&window, &activated);
                    Check(triggered == 1, "shortcut event uses its own key sequence once");
                    QObject::disconnect(connection);
                    window.removeAction(open);
                }
                UnregisterViewPane(ProbePane);
                Check(open && toggle && !open->isEnabled() && !toggle->isEnabled() && open->shortcut().isEmpty() &&
                    !tools->actions().contains(open) && !view->actions().contains(toggle) && toolbar && !toolbar->actions().contains(open),
                    "unregistered pane actions detached and disabled");
                ViewPaneOptions replacement;
                replacement.showInMenu = false;
                replacement.shortcut = QKeySequence("Ctrl+Alt+F9");
                RegisterViewPane<QLabel>(ProbePane, "Tests", replacement);
                Check(open && open == actions->GetAction("cee.action.tools.open.CEE Sandbox Test Pane") && open->isEnabled() &&
                    open->shortcut() == replacement.shortcut && !tools->actions().contains(open) && !view->actions().contains(toggle),
                    "re-register hidden tool reuses action with new shortcut");
                if (open)
                {
                    open->trigger();
                }
                Check(qobject_cast<QLabel*>(GetViewPaneWidget<QWidget>(ProbePane)) && events.factories == 4,
                    "reused action resolves replacement factory");
                UnregisterViewPane(ProbePane);
                Check(!GetViewPaneWidget<QWidget>(ProbePane), "UnregisterViewPane");

                auto& registry = window.GetPaneRegistry();
                ViewPaneOptions options;
                options.preferedDockingArea = Qt::LeftDockWidgetArea;
                options.saveKeyName = "StableName";
                options.isDeletable = false;
                options.canHaveMultipleInstances = true;
                const auto factory = [](QWidget*) { return new VetoPane; };
                RegisterViewPane<QWidget>("Late", "Tests", options, factory);
                auto* late = actions->GetAction("cee.action.tools.open.Late");
                Check(late && tools && tools->actions().count(late) == 1, "late tool appears without global registration");
                Check(!registry.RegisterExtension("Late", "Tests", {}, factory) &&
                    !registry.RegisterExtension("Other", "Tests", options, factory), "reject duplicate name and duplicate ADS key");
                Check(!InstanceViewPane("Late") && !GetViewPaneWidget<QWidget>("Late"), "legacy InstanceViewPane has no side effects");
                OpenViewPane("Late");
                auto* first = static_cast<VetoPane*>(GetViewPaneWidget<QWidget>("Late"));
                auto* second = static_cast<VetoPane*>(registry.Open("Late", "two"));
                Check(first && second && first != second && registry.Open("Late", "two") == second &&
                    dock("StableName") && registry.Dock("Late")->widget() == first && registry.Dock("Late", "two")->widget() == second, "two stable instances");
                if (first && second)
                {
                    CloseViewPane("Late");
                    registry.Dock("Late")->requestCloseDockWidget();
                    UnregisterViewPane("Late");
                    QCloseEvent rejected;
                    QApplication::sendEvent(&window, &rejected);
                    Check(!rejected.isAccepted() && window.IsPanelOpen("Late") && first->isVisible(), "veto API, ADS, unregister and window close");
                    first->refuse = false;
                    second->refuse = false;
                    CloseViewPane("Late");
                    Check(!window.IsPanelOpen("Late") && GetViewPaneWidget<QWidget>("Late") == first &&
                        registry.Open("Late") == first, "non-deletable pane retains content");
                }
                UnregisterViewPane("Late");
                Check(!registry.Find("Late") && !docks->findDockWidget("StableName"), "unregister drops all instances");
                CustomPane custom;
                EditorRequests::Bus::Broadcast(&EditorRequests::RegisterCustomViewPane, "Custom Pane", "Tests", options);
                OpenViewPane("Custom Pane");
                Check(custom.widget && custom.widget == GetViewPaneWidget<QWidget>("Custom Pane"), "callback bus returns QWidget by WId");
                UnregisterViewPane("Custom Pane");
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                Check(!custom.widget && events.order == "RCW", "unregister releases content without repeating initialization");
            }

            void Layout(EditorMainWindow& window, const StartupEvents& events)
            {
                const QByteArray scenario = qgetenv("CEE_LAYOUT_CASE");
                auto& panes = window.GetPaneRegistry();
                auto* manager = window.findChild<ads::CDockManager*>();
                auto* assets = panes.Dock("AssetBrowserDock");
                auto* console = panes.Dock("ConsoleDock");
                auto* outliner = panes.Dock("OutlinerDock");
                auto* inspector = panes.Dock("InspectorDock");
                auto* viewport = manager->centralWidget();
                QSettings settings;
                auto factory = [&]
                {
                    Check(!outliner->isClosed() && !inspector->isClosed() && assets->dockAreaWidget() &&
                        assets->dockAreaWidget() == console->dockAreaWidget() && assets->dockAreaWidget()->currentDockWidget() == assets &&
                        !window.IsPanelOpen("MaterialPreviewDock") && !window.IsPanelOpen(ProbePane), "factory layout and active tab");
                };
                qInfo("Layout %s, outliner %d, inspector %d, assets %d, factories %d", scenario.constData(),
                    outliner->width(), inspector->width(), assets->height(), events.factories);
                if (scenario == "save")
                {
                    factory();
                    Check(assets->height() >= manager->height() / 5, "usable initial browser height");
                    if (manager->width() / 6 > 421)
                    {
                        Check(inspector->width() == 421 && outliner->width() == 323,
                            "wide factory layout matches the two Sandbox tool widths exactly");
                    }
                    else
                    {
                        Check(inspector->width() >= manager->width() / 6 && outliner->width() >= manager->width() / 8,
                            "usable initial proportions");
                    }
                    Check(outliner->mapTo(manager, QPoint{}).x() < viewport->mapTo(manager, QPoint{}).x() &&
                        viewport->mapTo(manager, QPoint{}).x() < inspector->mapTo(manager, QPoint{}).x() &&
                        assets->mapTo(manager, QPoint{}).y() > viewport->mapTo(manager, QPoint{}).y(), "left, center, right and bottom placement");

                    Check(assets->mapTo(manager, assets->rect().topRight()).x() < inspector->mapTo(manager, QPoint{}).x() &&
                        inspector->mapTo(manager, inspector->rect().bottomLeft()).y() > assets->mapTo(manager, QPoint{}).y(),
                        "Inspector owns the lower-right corner beside the bottom tabs");

                    window.SetPanelOpen("InspectorDock", false);
                    window.SaveWorkspace();
                    QDir root(qEnvironmentVariable("CEE_USER_ROOT"));
                    QSettings legacy(root.filePath("legacy.ini"), QSettings::IniFormat);
                    legacy.setValue("Session/geometry", window.saveGeometry());
                    legacy.setValue("Session/state", manager->saveState());
                    window.OpenViewPane("InspectorDock");
                    window.SetPanelOpen("OutlinerDock", false);
                    window.OpenViewPane("MaterialPreviewDock");
                    window.OpenViewPane(ProbePane);
                    panes.Open(ProbePane, "second");
                    auto* extraBrowser = panes.Open("AssetBrowserDock", "2");
                    Check(extraBrowser && extraBrowser->inherits("AzAssetBrowserWindow"), "empty project opens second asset browser");
                    if (auto* second = panes.Dock(ProbePane, "second"))
                    {
                        second->setFloating();
                        Check(second->isInFloatingContainer() && second->window() != window.window(), "detached second pane");
                        if (second->window() != window.window())
                        {
                            second->window()->setGeometry(-6000, -6000, 360, 280);
                        }
                    }
                    auto* owner = AZ::Interface<PrefabLevelIO::Ownership>::Get();
                    const auto rootEntity = owner->GetRootPrefabInstance()->get().GetContainerEntityId();
                    const auto count = manager->dockWidgetsMap().size();
                    window.OpenPinnedInspector({});
                    window.OpenPinnedInspector({ AZ::EntityId{} });
                    Check(manager->dockWidgetsMap().size() == count, "reject unresolved pin");
                    EditorRequests::Bus::Broadcast(&EditorRequests::OpenPinnedInspector, EntityIdSet{ rootEntity });
                    QPointer<EntityPropertyEditor> pinned;
                    for (auto* candidate : manager->dockWidgetsMap())
                    {
                        if (candidate->property("ceePane").toString() == "InspectorDock" && candidate != inspector)
                        {
                            pinned = qobject_cast<EntityPropertyEditor*>(candidate->widget());
                        }
                    }
                    Check(pinned && pinned->IsLockedToSpecificEntities(), "pinned inspector is a separate locked ADS instance");
                    if (pinned)
                    {
                        EditorRequests::Bus::Broadcast(&EditorRequests::ClosePinnedInspector, pinned.data());
                    }
                    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                    Check(!pinned && manager->dockWidgetsMap().size() == count, "closing a pin releases its instance");
                    window.OpenPinnedInspector({ rootEntity });
                    Check(manager->dockWidgetsMap().size() == count + 1, "pin remains open at session save");
                    console->setAsCurrentTab();
                    Check(events.factories == 2 && window.FindMaterialPreviewPanel(), "two instances and preview before save");
                    for (const char* fixture : { "damaged", "version", "missing", "geometry" })
                    {
                        QSettings bad(root.filePath(QString::fromUtf8(fixture) + ".ini"), QSettings::IniFormat);
                        for (const char* key : { "geometry", "state", "version", "instances" })
                        {
                            const auto suffix = QString::fromUtf8(key);
                            bad.setValue("Session/" + suffix, settings.value("Workspaces/Default/" + suffix));
                        }
                        if (QByteArray(fixture) == "damaged") { bad.setValue("Session/state", QByteArray("broken")); }
                        if (QByteArray(fixture) == "version") { bad.setValue("Session/version", 999); }
                        if (QByteArray(fixture) == "geometry") { bad.setValue("Session/geometry", QByteArray("broken")); }
                    }
                    Check(settings.contains("Workspaces/Default/instances") && settings.contains("Workspaces/Default/version"),
                        "workspace version and manifest saved");
                }
                else if (scenario == "restart")
                {
                    for (auto* candidate : manager->dockWidgetsMap())
                    {
                        Check(candidate == inspector || candidate->property("ceePane").toString() != "InspectorDock",
                            "no stale pin or empty pinned shell after restart");
                    }
                    auto* extraBrowser = panes.Dock("AssetBrowserDock", "2");
                    Check(extraBrowser && !extraBrowser->isClosed() && extraBrowser->widget() &&
                        extraBrowser->widget()->inherits("AzAssetBrowserWindow") && extraBrowser->widget() != assets->widget(),
                        "second asset browser content restored after restart");
                    auto* extra = panes.Dock(ProbePane, "second");
                    Check(events.factories == 2 && panes.Dock(ProbePane)->widget() && extra && extra->widget() &&
                        extra->widget() != panes.Dock(ProbePane)->widget(), "recreate both instance contents on restart");
                    Check(extra && extra->isInFloatingContainer() && extra->window()->isVisible() &&
                        QGuiApplication::screenAt(extra->window()->frameGeometry().center()), "floating tool recovered on screen");
                    Check(outliner->isClosed() && !inspector->isClosed() && console->dockAreaWidget() &&
                        console->dockAreaWidget()->currentDockWidget() == console && window.FindMaterialPreviewPanel(),
                        "session beats named Default and restores the active tab and material panel");
                    const auto original = settings.value("Workspaces/Default/state");
                    settings.setValue("Workspaces/Default/state", QByteArray("broken"));
                    window.RestoreWorkspace();
                    Check(outliner->isClosed() && window.IsPanelOpen(ProbePane) && extra && extra->isInFloatingContainer(),
                        "failed manual load leaves the current layout intact");
                    Check(settings.value("Workspaces/Default/state").toByteArray() == "broken",
                        "failed manual load preserves the damaged bytes");
                    settings.setValue("Workspaces/Default/state", original);
                    window.RestoreWorkspace();
                    Check(!outliner->isClosed() && inspector->isClosed() && !window.IsPanelOpen(ProbePane), "explicit named Default");
                    auto* reset = AZ::Interface<ActionManagerInternalInterface>::Get()->GetAction("o3de.action.layout.restoreDefault");
                    Check(reset, "factory reset action");
                    if (reset) { reset->trigger(); }
                    factory();
                    Check(settings.value("Workspaces/Default/state") == original, "factory reset preserves user Default");
                }
                else if (scenario == "legacy")
                {
                    Check(!outliner->isClosed() && inspector->isClosed(), "legacy session without version or manifest");
                }
                else
                {
                    factory();
                }
                Check(events.order == "RCW", "layout operations never repeat startup");
            }

            void HotKeySettings(EditorMainWindow& window)
            {
                const auto scenario = qgetenv("CEE_HOTKEY_CASE");
                QSettings settings;
                Check(settings.value("HotKeysVersion") == 2, "shortcut migration version");
                Check(settings.value("HotKeysBackup/v0/cee.action.file.newLevel") == "Ctrl+Alt+N" &&
                    settings.value("HotKeysBackup/v0/cee.action.file.openLevel") == "Ctrl+Alt+O" &&
                    settings.contains("HotKeysBackup/v0/cee.action.file.saveLevel"), "shortcut backup includes empty values");
                Check(settings.value("HotKeys/o3de.action.view.centerOnSelection") == "Ctrl+Alt+F9" &&
                    settings.value("HotKeysBackup/v0/cee.action.view.focusSelection") == "Ctrl+Alt+F9", "migrate focus shortcut");
                Check(!settings.contains("HotKeys/cee.action.file.newLevel") && !settings.contains("HotKeys/cee.action.file.openLevel")
                    && !settings.contains("HotKeys/cee.action.file.saveLevel") && !settings.contains("HotKeys/cee.action.edit.redo"),
                    "legacy keys removed");
                auto* actions = AZ::Interface<ActionManagerInternalInterface>::Get();
                auto* create = actions->GetAction("o3de.action.file.new");
                auto* open = actions->GetAction("o3de.action.file.open");
                auto* save = actions->GetAction("o3de.action.file.save");
                auto* undo = actions->GetAction("o3de.action.edit.undo");
                auto* redo = actions->GetAction("o3de.action.edit.redo");
                const bool edited = scenario == "verify";
                Check(create && create->shortcut() == QKeySequence(edited ? "Ctrl+Alt+U" : "Ctrl+Alt+N"), "migrated new binding");
                Check(open && open->shortcut() == QKeySequence(edited ? "Ctrl+O" : "Ctrl+Alt+F10"), "new binding wins or reset");
                Check(save && save->shortcut().isEmpty() && settings.contains("HotKeys/o3de.action.file.save"), "keep unbound save");
                Check(undo && undo->shortcut() == QKeySequence("Ctrl+Z") && redo && redo->shortcut().isEmpty()
                    && settings.value("HotKeys/o3de.action.edit.redo") == "Ctrl+Z", "conflict leaves default owner and preserves override");
                if (scenario != "edit" || !create || !open)
                {
                    return;
                }

                QTimer::singleShot(100, &window, [&, this]
                {
                    auto* dialog = window.findChild<QDialog*>("CeePreferencesDialog");
                    if (!dialog)
                    {
                        for (auto* widget : QApplication::allWidgets())
                        {
                            if (widget->objectName() == "CeePreferencesDialog")
                            {
                                dialog = qobject_cast<QDialog*>(widget);
                                break;
                            }
                        }
                    }
                    auto* table = dialog ? dialog->findChild<QTableWidget*>("ShortcutTable") : nullptr;
                    auto* reset = dialog ? dialog->findChild<QPushButton*>("ResetShortcut") : nullptr;
                    auto* categories = dialog ? dialog->findChild<QListWidget*>("PreferenceCategories") : nullptr;
                    Check(table && reset && categories, "preferences shortcut controls");
                    if (table && reset && categories)
                    {
                        categories->setCurrentRow(1);
                        auto rowFor = [table](QAction* action)
                        {
                            for (int row = 0; row < table->rowCount(); ++row)
                            {
                                if (table->item(row, 0)->data(Qt::UserRole).toString() == action->objectName())
                                {
                                    return row;
                                }
                            }
                            return -1;
                        };
                        Check(dialog->grab().save(QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("shortcuts.png")),
                            "shortcut preferences screenshot");
                        const auto openRow = rowFor(open);
                        const auto createRow = rowFor(create);
                        qInfo("Preferences: %d rows, new=%d, open=%d", table->rowCount(), createRow, openRow);
                        Check(openRow >= 0 && createRow >= 0, "canonical commands editable");
                        if (openRow >= 0 && createRow >= 0)
                        {
                            table->setCurrentCell(openRow, 1);
                            reset->click();
                            Check(open->shortcut() == QKeySequence("Ctrl+O") && create->shortcut() == QKeySequence("Ctrl+Alt+N")
                                && !QSettings().contains("HotKeys/o3de.action.file.open"), "restore affects selected command only");
                            const auto capture = [table, createRow](int key, Qt::KeyboardModifiers modifiers)
                            {
                                QTimer::singleShot(50, table, [key, modifiers]
                                {
                                    for (auto* widget : QApplication::allWidgets())
                                    {
                                        auto* capture = qobject_cast<QDialog*>(widget);
                                        if (capture && capture->isVisible() && capture->windowTitle() == "Press keys...")
                                        {
                                            QKeyEvent event(QEvent::KeyPress, key, modifiers);
                                            QApplication::sendEvent(capture, &event);
                                            break;
                                        }
                                    }
                                });
                                table->cellDoubleClicked(createRow, 1);
                            };
                            capture(Qt::Key_O, Qt::ControlModifier);
                            auto* message = dialog->findChild<QLabel*>("ShortcutStatus");
                            Check(create->shortcut() == QKeySequence("Ctrl+Alt+N") && message && !message->text().isEmpty(),
                                "preferences reject duplicate shortcut");
                            capture(Qt::Key_U, Qt::ControlModifier | Qt::AltModifier);
                            Check(create->shortcut() == QKeySequence("Ctrl+Alt+U"), "preferences apply new shortcut");
                            auto* search = dialog->findChild<QLineEdit*>("PreferencesSearch");
                            auto* apply = dialog->findChild<QPushButton*>("PreferencesApply");
                            Check(search && apply, "preferences search and apply");
                            if (search && apply)
                            {
                                search->setText("o3de.action.file.new");
                                Check(!table->isRowHidden(createRow) && table->isRowHidden(openRow), "filter commands by id");
                                search->clear();
                                apply->click();
                                table->setCurrentCell(createRow, 1);
                                reset->click();
                                Check(create->shortcut() == QKeySequence("Ctrl+N"), "preview reset before cancel");
                            }
                        }
                    }
                    if (dialog)
                    {
                        dialog->reject();
                        Check(create->shortcut() == QKeySequence("Ctrl+Alt+U"), "cancel restores last applied shortcut");
                    }
                });
                window.ShowPreferences();
            }

            void Actions(EditorMainWindow& window)
            {
                auto* manager = AZ::Interface<ActionManagerInterface>::Get();
                auto* internal = AZ::Interface<ActionManagerInternalInterface>::Get();
                Check(manager && internal, "ActionManager");
                if (!manager || !internal)
                {
                    return;
                }
                QFile inventory(":/CeeTests/actions-cee.csv");
                Check(inventory.open(QFile::ReadOnly), "CEE action inventory");
                inventory.readLine();
                QSet<QByteArray> remaining;
                int unavailable = 0;
                while (!inventory.atEnd())
                {
                    const auto row = inventory.readLine().trimmed().split(',');
                    const auto id = row.value(0);
                    const auto state = row.value(1);
                    const bool registered = manager->IsActionRegistered(id.constData());
                    Check(row.size() == 3 && !remaining.contains(id) &&
                        (state == "bound" || state == "disabled" || state == "unregistered") &&
                        registered == (state != "unregistered"), id.constData());
                    remaining.insert(id);
                    if (registered && state == "disabled")
                    {
                        auto* action = internal->GetAction(id.constData());
                        const auto reason = manager->GetActionDescription(id.constData());
                        Check(action && !action->isEnabled() && reason.IsSuccess() && !row.value(2).isEmpty() &&
                            row.value(2) == reason.GetValue().c_str(), id.constData());
                        qInfo("Unavailable %s %s", id.constData(), row.value(2).constData());
                        ++unavailable;
                    }
                }
                QFile manifest(":/CeeTests/actions.csv");
                Check(manifest.open(QFile::ReadOnly), "action manifest");
                manifest.readLine();
                int count = 0;
                int found = 0;
                while (!manifest.atEnd())
                {
                    const auto id = manifest.readLine().split(',').first();
                    const bool registered = manager->IsActionRegistered(id.constData());
                    Check(remaining.remove(id), id.constData());
                    qInfo("Action %d %s", registered, id.constData());
                    found += registered;
                    ++count;
                }
                qInfo("Sandbox action IDs %d/%d", found, count);
                Check(count == 44, "frozen menu inventory");
                Check(remaining.isEmpty() && unavailable == 14, "exact action rows and disabled reasons");
                auto* files = AZ::Interface<MenuManagerInternalInterface>::Get()->GetMenu(
                    AZStd::string(EditorIdentifiers::FileMenuIdentifier));
                const QString sample = QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("recent level.prefab");
                QSettings().setValue("Recent/files", QStringList{ sample });
                Check(files && QMetaObject::invokeMethod(files, "aboutToShow"), "refresh recent menu");
                auto* recent = manager->IsActionRegistered("o3de.action.file.recent.file1")
                    ? internal->GetAction("o3de.action.file.recent.file1") : nullptr;
                auto* clear = internal->GetAction("o3de.action.file.recent.clearAll");
                Check(recent && recent->isEnabled() && recent->text() == sample && clear && clear->isEnabled(),
                    "recent slot reflects active backend");
                if (clear)
                {
                    clear->trigger();
                    Check(!window.HasRecentFiles() && recent && !recent->isEnabled() && !clear->isEnabled(),
                        "clear recent removes stale callbacks");
                }
                Check(found == 43 && !manager->IsActionRegistered("o3de.action.help.documentation.gamelift"),
                    "all actions except the upstream unregistered GameLift link");
                {
                    using Asset = AzFramework::BenchmarkSettingsAsset;
                    window.OpenViewPane("Asset Editor");
                    auto* panel = window.DockContent("Asset Editor");
                    auto* editor = panel ? panel->findChild<AssetEditor::AssetEditorWidget*>() : nullptr;
                    Check(editor && editor->IsValidAssetType(azrtti_typeid<Asset>()), "generic reflected asset handler");
                    if (editor && editor->IsValidAssetType(azrtti_typeid<Asset>()))
                    {
                        editor->CreateAsset(azrtti_typeid<Asset>(), AZ::Uuid::CreateNull());
                        auto* tab = editor->findChild<AssetEditor::AssetEditorTab*>();
                        Check(tab && tab->IsDirty(), "new reflected asset starts unsaved");
                        const auto file = QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("性能.benchmarksettings");
                        const auto path = file.toUtf8();
                        const bool saved = editor->SaveAssetToPath(path.constData());
                        Check(saved && tab && !tab->IsDirty(), "generic asset committed");
                        if (saved)
                        {
                            AZStd::unique_ptr<Asset> loaded(AZ::Utils::LoadObjectFromFile<Asset>(path.constData()));
                            Check(loaded && loaded->m_primaryAssetByteSize == 1024, "generic asset independently deserialized");
                        }
                    }
                    window.GetPaneRegistry().Close("Asset Editor");
                    window.OpenViewPane("Asset Editor");
                    Check(window.DockContent("Asset Editor"), "reopen asset editor");
                    window.GetPaneRegistry().Close("Asset Editor");
                }
                window.OpenViewPane("Python Console");
                auto* python = window.DockContent("Python Console");
                auto* pythonInput = python ? python->findChild<QLineEdit*>("SCRIPT_INPUT") : nullptr;
                Check(pythonInput && (EditorPythonRunnerRequestBus::HasHandlers() ||
                    (!pythonInput->isEnabled() && !pythonInput->placeholderText().isEmpty())), "Python runner capability");
                window.GetPaneRegistry().Close("Python Console");
                window.OpenViewPane("Python Console");
                Check(window.DockContent("Python Console"), "reopen terminal");
                window.GetPaneRegistry().Close("Python Console");

                auto* brushes = GlobalPaintBrushSettingsRequestBus::FindFirstHandler();
                Check(brushes && brushes->GetSettingsPointerForPropertyEditor(), "paint brush provider");
                if (brushes && brushes->GetSettingsPointerForPropertyEditor())
                {
                    window.OpenViewPane("Paint Brush Settings");
                    auto* pane = window.DockContent("Paint Brush Settings");
                    Check(pane && pane->findChild<QWidget*>("PaintBrushSettingsPropertyEditor"), "stock paint brush property view");
                    struct BrushListener : GlobalPaintBrushSettingsNotificationBus::Handler
                    {
                        int count = 0;
                        void OnSettingsChanged(const GlobalPaintBrushSettings&) override { ++count; }
                    } listener;
                    listener.BusConnect();
                    const auto oldSize = brushes->GetSize();
                    const auto range = brushes->GetSizeRange();
                    const float next = oldSize == range.first ? range.second : range.first;
                    brushes->SetSize(next);
                    Check(brushes->GetSize() == next && listener.count == 1, "brush update sends one notification");
                    brushes->SetSize(oldSize);
                    listener.BusDisconnect();
                    window.GetPaneRegistry().Close("Paint Brush Settings");
                    window.OpenViewPane("Paint Brush Settings");
                    Check(window.DockContent("Paint Brush Settings"), "reopen brush settings");
                    window.GetPaneRegistry().Close("Paint Brush Settings");
                }
                auto* console = window.DockContent("ConsoleDock");
                auto* command = console ? console->findChild<QLineEdit*>("ConsoleInput") : nullptr;
                auto* service = AZ::Interface<AZ::IConsole>::Get();
                Check(command && command->isEnabled() && service, "AZ console command service");
                if (command && service)
                {
                    static int executed = 0;
                    executed = 0;
                    AZ::ConsoleFunctor<void, false> functor(*service, "cee_probe_command", "test command",
                        AZ::ConsoleFunctorFlags::Null, AZ::TypeId::CreateNull(), [](const AZ::ConsoleCommandContainer&) { ++executed; });
                    auto key = [command](int code)
                    {
                        QKeyEvent event(QEvent::KeyPress, code, Qt::NoModifier);
                        QApplication::sendEvent(command, &event);
                    };
                    command->setText("cee_probe_comm");
                    key(Qt::Key_Tab);
                    Check(command->text().trimmed() == "cee_probe_command", "command completion");
                    key(Qt::Key_Return);
                    key(Qt::Key_Up);
                    Check(executed == 1 && command->text() == "cee_probe_command", "execute once and read history");
                    key(Qt::Key_Down);
                    Check(command->text().isEmpty(), "history returns to draft");
                }
                {
                    AZ::ConsoleDataWrapper<int, ConsoleThreadSafety<int>> variable(7, nullptr, "cee_edit_probe_variable",
                        "Check console variable editing", AZ::ConsoleFunctorFlags::Null);
                    auto* variablesButton = console ? console->findChild<QToolButton*>("ConsoleVariablesButton") : nullptr;
                    Check(variablesButton && !variablesButton->icon().isNull(), "console variable command icon");
                    if (variablesButton)
                    {
                        variablesButton->click();
                    }
                    auto* variables = window.DockContent("ConsoleVariablesDock");
                    auto* search = variables ? variables->findChild<QLineEdit*>("ConsoleVariableFilter") : nullptr;
                    auto* table = variables ? variables->findChild<QTableView*>("ConsoleVariablesTable") : nullptr;
                    Check(table && search, "console variables pane");
                    if (table && search)
                    {
                        search->setText("cee_edit_probe_variable");
                        auto* model = table->model();
                        Check(model->rowCount() == 1 && model->setData(model->index(0, 1), "19") && variable == 19,
                            "filtered AZ console variable edit and readback");
                    }
                    window.GetPaneRegistry().Close("ConsoleVariablesDock");
                    window.OpenViewPane("ConsoleVariablesDock");
                    Check(window.DockContent("ConsoleVariablesDock"), "reopen console variables");
                }
                auto* reportAction = internal->GetAction("o3de.action.game.debugging.errorDialog");
                reportAction->trigger();
                auto* report = window.DockContent("ErrorReportDock");
                using namespace AzToolsFramework::LogPanel;
                auto* tab = report ? report->findChild<AZTracePrintFLogTab*>() : nullptr;
                auto* filter = report ? report->findChild<QLineEdit*>("LogFilter") : nullptr;
                Check(tab && filter, "report pane with live filter");
                if (tab && filter)
                {
                    tab->OnWarning("Test", "CEE warning one");
                    tab->OnWarning("Test", "CEE warning two");
                    QMetaObject::invokeMethod(tab, "DrainMessages", Qt::DirectConnection);
                    auto* view = tab->GetLogView();
                    int size = view->model()->rowCount();
                    filter->setText("warning TWO");
                    Check(size >= 2 && view->isRowHidden(size - 2) && !view->isRowHidden(size - 1), "report search");
                    filter->clear();
                    Check(size >= 2 && !view->isRowHidden(size - 2), "report search reset");
                    window.GetPaneRegistry().Dock("ErrorReportDock")->toggleView(false);
                    reportAction->trigger();
                    Check(window.DockContent("ErrorReportDock") == report, "report reopens");
                }
                auto* welcome = internal->GetAction("o3de.action.help.welcome");
                for (int attempt = 0; attempt < 2; ++attempt)
                {
                    bool seen = false;
                    QTimer responder;
                    QObject::connect(&responder, &QTimer::timeout, [&]
                    {
                        for (auto* widget : QApplication::allWidgets())
                        {
                            if (auto* box = qobject_cast<QMessageBox*>(widget); box && box->isVisible())
                            {
                                seen = !box->iconPixmap().isNull() && box->buttons().size() == 3;
                                box->reject();
                                return;
                            }
                        }
                    });
                    responder.start(25);
                    welcome->trigger();
                    Check(seen, "reopen welcome with startup actions");
                }
                auto* settingsManager = internal->GetAction("o3de.action.edit.editorSettingsManager");
                settingsManager->trigger();
                auto* settingsPane = window.DockContent("SettingsManagerDock");
                Check(settingsPane && settingsPane->findChildren<QPushButton*>().size() >= 2, "settings import and export buttons");
                window.GetPaneRegistry().Dock("SettingsManagerDock")->toggleView(false);
                settingsManager->trigger();
                Check(window.DockContent("SettingsManagerDock") == settingsPane, "settings manager reopens");
                auto* play = internal->GetAction("o3de.action.game.play");
                auto* playBar = window.findChild<QToolBar*>("PlayControlsToolBar");
                Check(play && !play->isEnabled() && !play->toolTip().isEmpty() && playBar && playBar->actions().count(play) == 1,
                    "disabled play action explains absent runtime");
                auto* cameraMenu = window.findChild<QToolButton*>("ViewportCameraMenu");
                auto* speed = window.findChild<QDoubleSpinBox*>("ViewportSpeed");
                auto* viewport = window.findChild<EditorViewportWidget*>();
                const auto cameraSave = internal->GetAction("o3de.action.view.bookmark[11].save");
                const auto cameraGo = internal->GetAction("o3de.action.view.bookmark[11].goTo");
                Check(cameraSave && cameraGo && cameraMenu && cameraMenu->menu() && viewport && speed, "camera controls");
                if (cameraSave && cameraGo && viewport && speed)
                {
                    Check(cameraSave->shortcut() == QKeySequence("Ctrl+F12") && cameraGo->shortcut() == QKeySequence("Shift+F12"),
                        "original bookmark shortcuts");
                    speed->setValue(12.5);
                    Check(QSettings().value("Viewport/CameraSpeed").toDouble() == 12.5, "camera speed persisted");
                    const auto previous = viewport->CameraTransform();
                    cameraSave->trigger();
                    viewport->SetCameraPosition(AZ::Vector3(57.0f, 11.0f, 2.0f));
                    Check(!viewport->CameraTransform().IsClose(previous), "camera moved before applying bookmark");
                    cameraGo->trigger();
                    Check(viewport->CameraTransform().IsClose(previous), "camera bookmark round trip");
                }
                auto* grid = internal->GetAction("o3de.action.edit.snap.toggleGridSnapping");
                auto* angle = internal->GetAction("o3de.action.edit.snap.toggleAngleSnapping");
                auto* header = window.findChild<QToolBar*>("ViewportHeaderBar");
                Check(grid && angle && header && header->actions().contains(grid) && header->actions().contains(angle),
                    "viewport and menu share snap actions");
                if (grid && angle)
                {
                    grid->trigger();
                    Check(grid->isChecked() && !angle->isChecked(), "independent grid snapping");
                    grid->trigger();
                    Check(!grid->isChecked(), "grid toggle restored");
                }
                struct Binding { const char* id; const char* oldId; const char* key; };
                const Binding bindings[] = {
                    { "o3de.action.file.new", "cee.action.file.newLevel", "Ctrl+N" },
                    { "o3de.action.file.open", "cee.action.file.openLevel", "Ctrl+O" },
                    { "o3de.action.file.save", "cee.action.file.saveLevel", "Ctrl+S" },
                    { "o3de.action.edit.undo", "cee.action.edit.undo", "Ctrl+Z" },
                    { "o3de.action.edit.redo", "cee.action.edit.redo", "Ctrl+Shift+Z" },
                };
                auto* toolbar = window.findChild<QToolBar*>("MainToolBar");
                auto* menus = AZ::Interface<MenuManagerInternalInterface>::Get();
                for (const auto& binding : bindings)
                {
                    auto* action = manager->IsActionRegistered(binding.id) ? internal->GetAction(binding.id) : nullptr;
                    Check(action && action->shortcut() == QKeySequence(QString::fromLatin1(binding.key)), binding.id);
                    Check(!manager->IsActionRegistered(binding.oldId), binding.oldId);
                    const auto menuId = QByteArray(binding.id).contains(".file.") ? EditorIdentifiers::FileMenuIdentifier
                                                                                  : EditorIdentifiers::EditMenuIdentifier;
                    auto* menu = menus->GetMenu(AZStd::string(menuId));
                    Check(action && toolbar && toolbar->actions().count(action) == 1 && menu && menu->actions().count(action) == 1,
                        "one shared action in menu and toolbar");
                }
                QLineEdit input(&window);
                input.show();
                // The isolated desktop has no foreground window until activated in Qt.
                QApplication::setActiveWindow(window.window());
                input.setFocus();
                Check(QApplication::focusWidget() == &input, "isolated editor owns text focus");
                input.insert("edit");
                QKeyEvent undo(QEvent::KeyPress, Qt::Key_Z, Qt::ControlModifier);
                QApplication::sendEvent(&input, &undo);
                Check(input.text().isEmpty() && input.isRedoAvailable(), "local text undo");
                auto* historyUndo = internal->GetAction("o3de.action.edit.undo");
                auto* historyRedo = internal->GetAction("o3de.action.edit.redo");
                Check(historyRedo->isEnabled() && !historyUndo->isEnabled(), "text history drives shared actions");
                historyRedo->trigger();
                Check(input.text() == "edit" && historyUndo->isEnabled(), "shared redo edits focused input");
                if (auto* button = toolbar ? toolbar->widgetForAction(historyUndo) : nullptr)
                {
                    button->setFocus();
                    historyUndo->trigger();
                    Check(input.text().isEmpty() && historyRedo->isEnabled(), "toolbar retains text target");
                }
                const auto click = [&](QWidget* widget, QPoint pos, QAction* action)
                {
                    int count = 0;
                    auto listener = QObject::connect(action, &QAction::triggered, [&count] { ++count; });
                    for (auto type : { QEvent::MouseButtonPress, QEvent::MouseButtonRelease })
                    {
                        if (qEnvironmentVariableIntValue("CEE_WINDOWS_INPUT") == 1)
                        {
                            auto* top = widget->window();
                            WindowsMouse(top->windowHandle(), type, widget->mapTo(top, pos), Qt::LeftButton);
                            continue;
                        }
                        QMouseEvent event(type, pos, widget->mapToGlobal(pos), Qt::LeftButton,
                            type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
                        QApplication::sendEvent(widget, &event);
                    }
                    QObject::disconnect(listener);
                    Check(count == 1, "exactly one shared QAction triggered by click");
                };
                input.setFocus();
                auto* button = toolbar ? toolbar->widgetForAction(historyRedo) : nullptr;
                Check(button && button->isVisible(), "visible redo tool button");
                if (button)
                {
                    click(button, button->rect().center(), historyRedo);
                    Check(input.text() == "edit", "toolbar click redoes focused text");
                }
                auto* edit = menus->GetMenu(AZStd::string(EditorIdentifiers::EditMenuIdentifier));
                if (edit)
                {
                    edit->popup(window.mapToGlobal(QPoint(50, 50)));
                    QApplication::processEvents();
                    click(edit, edit->actionGeometry(historyUndo).center(), historyUndo);
                    edit->hide();
                    Check(input.text().isEmpty(), "menu click undoes focused text");
                    // No OS foreground activation follows a popup on the hidden desktop.
                    QApplication::setActiveWindow(window.window());
                }
                window.setFocus();
                Check(QApplication::focusWidget() == &window, "return focus to the scene");
                Check(!historyUndo->isEnabled() && !historyRedo->isEnabled(), "scene cannot consume other document history");
            }

            void CheckViewportPicks(EditorViewportWidget& viewport, QWindow& surface)
            {
                // Observe the physical pixel used by selection after all Qt and
                // viewport conversions. Do not intercept or consume the event.
                struct Picks final : EditorInteractionSystemViewportSelectionRequestBus::Router
                {
                    Picks() { BusRouterConnect(); }
                    ~Picks() override { BusRouterDisconnect(); }
                    const EditorVisibleEntityDataCacheInterface* GetEntityDataCache() const override { return nullptr; }
                    void SetHandler(const ViewportSelectionRequestsBuilderFn&) override {}
                    void SetDefaultHandler() override {}
                    bool InternalHandleMouseManipulatorInteraction(const ViewportInteraction::MouseInteractionEvent& e) override
                    {
                        if (e.m_mouseEvent == ViewportInteraction::MouseEvent::Down)
                        {
                            const auto p = e.m_mouseInteraction.m_mousePick.m_screenCoordinates;
                            last = QPoint(p.m_x, p.m_y);
                            ++count;
                        }
                        return false;
                    }
                    QPoint last;
                    int count{};
                } picks;
                const auto hwnd = reinterpret_cast<HWND>(surface.winId());
                RECT client{};
                const auto pixels = surface.size() * surface.devicePixelRatio();
                const auto camera = viewport.GetCameraState().m_viewportSize;
                Check(GetClientRect(hwnd, &client) && qAbs(client.right - pixels.width()) <= 1 &&
                    qAbs(client.bottom - pixels.height()) <= 1 && camera.m_width == pixels.width() &&
                    camera.m_height == pixels.height() && viewport.DeviceScalingFactor() == surface.devicePixelRatio(),
                    "native client, camera, surface and pick scale agree");
                const QRect inner = QRect(QPoint(), pixels).adjusted(13, 13, -13, -13);
                for (const QPoint point : {inner.center(), inner.topLeft(), inner.topRight(), inner.bottomRight(), inner.bottomLeft()})
                {
                    const int previous = picks.count;
                    const auto pos = SystemInput::ScreenPoint(hwnd, point);
                    SystemInput::Request(hwnd, "click", pos.x, pos.y);
                    const bool focused = QGuiApplication::focusWindow() == &surface;
                    qInfo("System pick %s DPR %.2f client %ldx%ld sent %d,%d received %d,%d presses %d focus %d",
                        qPrintable(surface.screen()->name()), surface.devicePixelRatio(), client.right, client.bottom,
                        point.x(), point.y(), picks.last.x(), picks.last.y(), picks.count - previous, focused);
                    Check(picks.count == previous + 1 && picks.last == point && focused, "one pixel-exact pick with viewport focus");
                    EntityIdList selected;
                    ToolsApplicationRequestBus::BroadcastResult(selected, &ToolsApplicationRequests::GetSelectedEntities);
                    Check(selected.size() == (point == inner.center() ? 1 : 0), "empty corners and populated center");
                }
            }

            void ViewportInput(EditorMainWindow& window, AZ::EntityId root)
            {
                auto* viewport = window.findChild<EditorViewportWidget*>();
                auto* container = viewport ? viewport->findChild<EngineViewport*>() : nullptr;
                auto* surface = container ? container->SurfaceWindow() : nullptr;
                Check(surface && surface->isExposed(), "exposed native viewport surface");
                if (!surface)
                {
                    return;
                }
                const auto frame = []()
                {
                    QEventLoop loop;
                    QTimer::singleShot(110, &loop, &QEventLoop::quit);
                    loop.exec();
                };
                const auto mouse = [surface](QEvent::Type type, const QPointF& point, Qt::MouseButton button)
                {
                    if (qEnvironmentVariableIntValue("CEE_WINDOWS_INPUT") == 1)
                    {
                        WindowsMouse(surface, type, point, button);
                        return;
                    }
                    QMouseEvent input(type, point, surface->mapToGlobal(point),
                        type == QEvent::MouseMove ? Qt::NoButton : button,
                        type == QEvent::MouseButtonRelease ? Qt::NoButton : button, Qt::NoModifier);
                    QCoreApplication::sendEvent(surface, &input);
                };
                const auto screen = [viewport, surface](const AZ::Vector3& position)
                {
                    const auto pixel = viewport->ViewportWorldToScreen(position);
                    return QPointF(pixel.m_x, pixel.m_y) / surface->devicePixelRatio();
                };
                const bool windowsInput = qEnvironmentVariableIntValue("CEE_WINDOWS_INPUT") == 1;
                const auto clickAction = [&](const char* toolbar, const QString& text)
                {
                    auto* bar = window.findChild<QToolBar*>(toolbar);
                    QAction* action = nullptr;
                    if (bar)
                    {
                        for (auto* item : bar->actions())
                        {
                            if (item->text().remove('&') == text)
                            {
                                action = item;
                                break;
                            }
                        }
                    }
                    auto* button = action ? bar->widgetForAction(action) : nullptr;
                    if (!button)
                    {
                        Check(false, qPrintable(QStringLiteral("missing toolbar button ") + text));
                        return;
                    }
                    int count = 0;
                    const auto listener = QObject::connect(action, &QAction::triggered, [&count] { ++count; });
                    const bool sent = ClickOnDesktop(button, button->rect().center());
                    QObject::disconnect(listener);
                    qInfo("Windows toolbar %s count=%d", qPrintable(text), count);
                    Check(sent && count == 1, "one action per viewport toolbar click");
                };
                const auto mode = [&](GizmoMode value)
                {
                    if (windowsInput)
                    {
                        clickAction("ViewportHeaderBar", value == GizmoMode::Select ? "Select" : value == GizmoMode::Move ? "Move" :
                            value == GizmoMode::Rotate ? "Rotate" : "Scale");
                    }
                    else
                    {
                        GizmoControlRequestBus::Broadcast(&GizmoControlRequests::SetGizmoMode, value);
                    }
                };
                const auto snap = [&](GizmoControlRequests::SnapFlag flag)
                {
                    if (windowsInput)
                    {
                        clickAction("ViewportHeaderBar", flag == &GizmoSnapSettings::m_gridSnapEnabled ? "Grid snapping" :
                            flag == &GizmoSnapSettings::m_angleSnapEnabled ? "Angle snapping" : "Scale snapping");
                    }
                    else
                    {
                        GizmoControlRequestBus::Broadcast(&GizmoControlRequests::ToggleSnap, flag);
                    }
                };
                const auto saved = viewport->CameraTransform();
                const bool wasDirty = window.IsSceneDirty();
                const auto camera = AZ::Transform::CreateTranslation(AZ::Vector3(0.f, -10.f, 0.f));
                viewport->RestoreCamera(camera);
                mode(GizmoMode::Select);
                ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities, EntityIdList{});
                frame();
                const auto center = screen(AZ::Vector3::CreateZero());
                if (SystemInput::Enabled() && qEnvironmentVariableIntValue("CEE_MIXED_DPI") == 1)
                {
                    CheckViewportPicks(*viewport, *surface);
                }
                {
                    EditorVisibleEntityDataCache cache;
                    const AzFramework::ViewportInfo info{ static_cast<int>(viewport->GetViewportId()) };
                    cache.CalculateVisibleEntityDatas(info);
                    const EditorVisibleEntityDataCacheInterface& visible = cache;
                    const auto bounds = CalculateEditorEntitySelectionBounds(root, info);
                    Check(bounds.IsValid() && visible.VisibleEntityDataCount() == 1 &&
                        visible.GetVisibleEntityId(0) == root && visible.IsVisibleEntityVisible(0) &&
                        visible.IsVisibleEntityIndividuallySelectableInViewport(0), "native node visible in editor model");
                }
                mouse(QEvent::MouseButtonPress, center, Qt::LeftButton);
                mouse(QEvent::MouseButtonRelease, center, Qt::LeftButton);
                frame();
                EntityIdList picked;
                ToolsApplicationRequestBus::BroadcastResult(picked, &ToolsApplicationRequests::GetSelectedEntities);
                Check(picked.size() == 1 && picked.front() == root, "left mouse picks native Luban root");

                mode(GizmoMode::Move);
                GizmoControlRequestBus::Broadcast(&GizmoControlRequests::SetGizmoStyle, GizmoStyle::Unreal);
                GizmoControlRequestBus::Broadcast(&GizmoControlRequests::SetGizmoSpace, GizmoSpace::World);
                bool grid = false;
                GizmoControlRequestBus::BroadcastResult(grid, &GizmoControlRequests::IsSnapEnabled, &GizmoSnapSettings::m_gridSnapEnabled);
                if (!grid)
                {
                    snap(&GizmoSnapSettings::m_gridSnapEnabled);
                }
                frame();
                UndoSystem::UndoStack* snapshots = nullptr;
                ToolsApplicationRequestBus::BroadcastResult(snapshots, &ToolsApplicationRequests::GetUndoStack);
                auto* beforeDrag = snapshots ? snapshots->GetTop() : nullptr;
                const float scale = CalculateScreenToWorldMultiplier(AZ::Vector3::CreateZero(), viewport->GetCameraState());
                const auto axis = screen(AZ::Vector3(0.8f * scale, 0.f, 0.f));
                const auto end = screen(AZ::Vector3(0.8f * scale + 1.23f, 0.f, 0.f));
                const auto initial = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror().CaptureScene();
                mouse(QEvent::MouseButtonPress, axis, Qt::LeftButton);
                mouse(QEvent::MouseMove, end, Qt::LeftButton);
                frame();
                Check(AZ::Interface<IEngineBackend>::Get()->GetEntityMirror().CaptureScene() != initial,
                    "drag previews a native transform before release");
                if (qEnvironmentVariableIntValue("CEE_WINDOWS_INPUT") == 1)
                {
                    WindowsKey(reinterpret_cast<HWND>(surface->winId()), VK_ESCAPE);
                }
                else
                {
                    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
                    QCoreApplication::sendEvent(surface, &escape);
                }
                mouse(QEvent::MouseButtonRelease, end, Qt::LeftButton);
                frame();
                Check(AZ::Interface<IEngineBackend>::Get()->GetEntityMirror().CaptureScene() == initial &&
                    !window.CanEditHistory(false) && window.IsSceneDirty() == wasDirty, "Escape cancels a live drag without history");
                mouse(QEvent::MouseButtonPress, axis, Qt::LeftButton);
                mouse(QEvent::MouseMove, (axis + end) * 0.5, Qt::LeftButton);
                frame();
                mouse(QEvent::MouseMove, end, Qt::LeftButton);
                frame();
                mouse(QEvent::MouseButtonRelease, end, Qt::LeftButton);
                frame();
                AZ::Vector3 world = AZ::Vector3::CreateZero();
                AZ::TransformBus::EventResult(world, root, &AZ::TransformBus::Events::GetWorldTranslation);
                qInfo("Viewport picked=%zu x=[%.1f, %.1f, %.1f] position=[%.3f, %.3f, %.3f]",
                    picked.size(), center.x(), axis.x(), end.x(), world.GetX(), world.GetY(), world.GetZ());
                Check(world.GetX() > 1.f && world.GetX() < 1.5f &&
                    AZ::IsClose(world.GetX() * 10.f, std::round(world.GetX() * 10.f), 0.001f) &&
                    AZ::IsClose(world.GetY(), 0.f, 0.001f) && AZ::IsClose(world.GetZ(), 0.f, 0.001f),
                    "mouse drag constrained to X and snapped to grid");
                Check(window.CanEditHistory(false) && window.IsSceneDirty(), "mouse drag committed");
                Check(snapshots && snapshots->GetTop() == beforeDrag, "no duplicate AZ entity snapshot for a native drag");
                if (qEnvironmentVariableIntValue("CEE_LUBAN_STRESS") == 1)
                {
                    auto* backend = AZ::Interface<IEngineBackend>::Get();
                    const auto changed = backend->GetEntityMirror().CaptureScene();
                    const auto screens = QGuiApplication::screens();
                    auto* inspector = window.GetPaneRegistry().Dock("InspectorDock");
                    Check(screens.size() >= 2 && inspector, "surface stress needs two screens and an inspector");
                    if (screens.size() >= 2 && inspector)
                    {
                        qInfo("Luban stress screens %s DPR %.2f and %s DPR %.2f",
                            qPrintable(screens[0]->name()), screens[0]->devicePixelRatio(),
                            qPrintable(screens[1]->name()), screens[1]->devicePixelRatio());
                        inspector->setFloating();
                        frame();
                        auto* floating = inspector->window();
                        auto* host = window.window();
                        Check(floating && floating != host && inspector->isInFloatingContainer(), "floating Inspector");
                        mode(GizmoMode::Select);
                        for (int cycle = 0; cycle < 20 && floating && floating != host; ++cycle)
                        {
                            auto* screenTarget = screens[floating->screen() == screens[0] ? 1 : 0];
                            floating->setGeometry(QRect(screenTarget->availableGeometry().center() - QPoint(140, 180), QSize(280, 360)));
                            frame();
                            Check(floating->screen() == screenTarget, "Inspector moved to target display");
                            host->showMinimized();
                            frame();
                            Check(host->isMinimized(), "host minimized");
                            host->showNormal();
                            frame();
                            auto& renderer = backend->GetSceneRenderer();
                            surface->destroy();
                            Check(!renderer.IsSurfaceReady(), "swap chain released before surface recreation");
                            surface->create();
                            surface->show();
                            frame();
                            Check(surface->isExposed() && renderer.IsSurfaceReady(), "recreated viewport ready");
                            const auto checkState = [&]()
                            {
                                EntityIdList current;
                                ToolsApplicationRequestBus::BroadcastResult(current, &ToolsApplicationRequests::GetSelectedEntities);
                                return current.size() == 1 && current.front() == root && window.IsSceneDirty() &&
                                    window.CanEditHistory(false) && changed == backend->GetEntityMirror().CaptureScene();
                            };
                            Check(checkState(), "dirty native edit, selection and undo survived surface recreation");
                            // A fresh pick proves that input still maps to the moved node.
                            ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities, EntityIdList{});
                            const auto target = screen(world);
                            mouse(QEvent::MouseButtonPress, target, Qt::LeftButton);
                            mouse(QEvent::MouseButtonRelease, target, Qt::LeftButton);
                            Check(checkState(), "pick after surface recreation");
                            qInfo("Luban viewport cycle %d, failures=%d", cycle + 1, failures);
                        }
                    }
                }
                window.EditHistory(false);
                Check(!window.CanEditHistory(false) && window.CanEditHistory(true) && window.IsSceneDirty() == wasDirty,
                    "one undo for all drag frames");
                if (!grid)
                {
                    snap(&GizmoSnapSettings::m_gridSnapEnabled);
                }
                for (const bool rotate : { false, true })
                {
                    auto& bridge = MirrorRefreshProbe::Bridge(window);
                    const auto id = bridge.FirstSelectedMirrorId();
                    Check(id.IsValid(), "undo retains the gizmo target");
                    const auto flag = rotate ? &GizmoSnapSettings::m_angleSnapEnabled : &GizmoSnapSettings::m_scaleSnapEnabled;
                    bool enabled = false;
                    GizmoControlRequestBus::BroadcastResult(enabled, &GizmoControlRequests::IsSnapEnabled, flag);
                    if (!enabled)
                    {
                        snap(flag);
                    }
                    mode(rotate ? GizmoMode::Rotate : GizmoMode::Scale);
                    frame();
                    auto* beforeGesture = snapshots ? snapshots->GetTop() : nullptr;
                    // Floating the Inspector and restoring the host can change
                    // both the drawable size and the projected handle positions.
                    const float handleScale = CalculateScreenToWorldMultiplier(AZ::Vector3::CreateZero(), viewport->GetCameraState());
                    const auto start = screen(rotate ? AZ::Vector3(1.05f * handleScale, 0.f, 1.05f * handleScale)
                                                     : AZ::Vector3(0.8f * handleScale, 0.f, 0.f));
                    const auto finish = screen(rotate ? AZ::Vector3(0.25f * handleScale, 0.f, 1.46f * handleScale)
                                                      : AZ::Vector3(0.8f * handleScale + 1.23f, 0.f, 0.f));
                    mouse(QEvent::MouseMove, start, Qt::NoButton);
                    frame();
                    mouse(QEvent::MouseButtonPress, start, Qt::LeftButton);
                    mouse(QEvent::MouseMove, (start + finish) * 0.5, Qt::LeftButton);
                    frame();
                    mouse(QEvent::MouseMove, finish, Qt::LeftButton);
                    frame();
                    mouse(QEvent::MouseButtonRelease, finish, Qt::LeftButton);
                    frame();
                    AZ::Transform local = AZ::Transform::CreateIdentity();
                    AZ::TransformBus::EventResult(local, id, &AZ::TransformBus::Events::GetLocalTM);
                    const auto value = rotate ? AZ::RadToDeg(local.GetRotation().GetAngle()) : local.GetUniformScale();
                    const float steps = rotate ? value / 10.f : value / 0.1f;
                    qInfo("Snapped %s = %.4f, undo=%d, extra AZ command=%s", rotate ? "angle" : "scale", value,
                        window.CanEditHistory(false), snapshots && snapshots->GetTop() != beforeGesture && snapshots->GetTop()
                            ? snapshots->GetTop()->GetName().c_str() : "none");
                    Check(value > 1.01f && AZ::IsClose(steps, std::round(steps), 0.001f) &&
                        window.CanEditHistory(false) && snapshots && snapshots->GetTop() == beforeGesture,
                        rotate ? "angle snap with a single native command" : "scale snap with a single native command");
                    window.EditHistory(false);
                    Check(!window.CanEditHistory(false) && window.CanEditHistory(true) && window.IsSceneDirty() == wasDirty &&
                        AZ::Interface<IEngineBackend>::Get()->GetEntityMirror().CaptureScene() == initial,
                        "one undo restores original product after snapped drag");
                    if (!enabled)
                    {
                        snap(flag);
                    }
                }
                const auto prior = viewport->CameraTransform();
                const auto panOrigin = screen(AZ::Vector3::CreateZero());
                mouse(QEvent::MouseMove, panOrigin, Qt::NoButton);
                frame();
                mouse(QEvent::MouseButtonPress, panOrigin, Qt::MiddleButton);
                mouse(QEvent::MouseMove, panOrigin + QPointF(15, 12), Qt::MiddleButton);
                frame();
                mouse(QEvent::MouseMove, panOrigin + QPointF(54, 36), Qt::MiddleButton);
                frame();
                mouse(QEvent::MouseButtonRelease, panOrigin + QPointF(54, 36), Qt::MiddleButton);
                frame();
                Check(!viewport->CameraTransform().IsClose(prior), "mouse pan changes viewport camera");
                viewport->RestoreCamera(saved);
            }

            void MeasureLuban(EditorMainWindow& window)
            {
                auto& bridge = MirrorRefreshProbe::Bridge(window);
                auto& native = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
                const int count = qEnvironmentVariableIntValue("CEE_BENCHMARK_NODES");
                const auto memory = []() -> qint64
                {
                    PROCESS_MEMORY_COUNTERS_EX stats{};
                    return K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&stats),
                        sizeof(stats)) ? static_cast<qint64>(stats.PrivateUsage) : 0;
                };
                AzToolsFramework::EntityList entities;
                EditorEntityContextRequestBus::Broadcast(&EditorEntityContextRequestBus::Events::GetLooseEditorEntities, entities);
                AZ::EntityId target;
                int mirrors = 0;
                for (auto* entity : entities)
                {
                    if (entity->FindComponent<EngineNodeComponent>())
                    {
                        ++mirrors;
                        target = entity->GetId();
                    }
                }
                const auto key = bridge.Key(target);
                if (!key || mirrors != count || window.IsSceneDirty())
                {
                    Check(false, "expected clean benchmark scene and mirror count");
                    return;
                }
                entities.clear();
                ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities, EntityIdList{target});
                qInfo("Benchmark start nodes=%d private=%lld", count, memory());
                QElapsedTimer timer;
                timer.start();
                const auto start = memory();
                for (int edit = 1; edit <= 100; ++edit)
                {
                    ScopedUndoBatch batch("Measure transform");
                    AZ::TransformBus::Event(target, &AZ::TransformBus::Events::SetLocalTM,
                        AZ::Transform::CreateTranslation(AZ::Vector3(float(edit), 0, 0)));
                }
                const auto duration = timer.nsecsElapsed();
                const auto end = memory();
                Check(start && end && window.IsSceneDirty() && bridge.CanReplay(false), "benchmark recorded native edits");
                qInfo("Benchmark edits=100 private_delta=%lld edits_ms=%.3f", end - start, duration / 1.e6);
                timer.start();
                {
                    ScopedUndoBatch batch("Measure drag");
                    for (int frame = 1; frame <= 10; ++frame)
                    {
                        AZ::TransformBus::Event(target, &AZ::TransformBus::Events::SetLocalTM,
                            AZ::Transform::CreateTranslation(AZ::Vector3(100.f + frame, 0, 0)));
                    }
                }
                qInfo("Benchmark drag10_ms=%.3f", timer.nsecsElapsed() / 1.e6);
                const auto dragged = native.CaptureScene();
                const auto verify = [&](float x)
                {
                    const auto id = bridge.Resolve(*key);
                    AZ::Transform local = AZ::Transform::CreateIdentity();
                    AZ::TransformBus::EventResult(local, id, &AZ::TransformBus::Events::GetLocalTM);
                    return id.IsValid() && local.GetTranslation().IsClose(AZ::Vector3(x, 0, 0));
                };
                timer.start();
                const bool undone = bridge.Replay(false);
                qInfo("Benchmark undo_ms=%.3f", timer.nsecsElapsed() / 1.e6);
                Check(undone && verify(100.f), "one undo for ten samples");
                Check(bridge.Resolve(*key) == target, "transform undo keeps live mirrors");
                timer.start();
                const bool redone = bridge.Replay(true);
                qInfo("Benchmark redo_ms=%.3f", timer.nsecsElapsed() / 1.e6);
                Check(redone && verify(110.f) && native.CaptureScene() == dragged, "benchmark redo bytes and key");
                Check(bridge.Resolve(*key) == target, "transform redo keeps live mirrors");
                timer.start();
                bridge.RefreshFromEngine();
                qInfo("Benchmark rebuild_ms=%.3f private=%lld", timer.nsecsElapsed() / 1.e6, memory());
                Check(verify(110.f) && native.CaptureScene() == dragged, "benchmark rebind after rebuild");
                Check(bridge.Resolve(*key) != target, "explicit rebuild replaces mirror entities");
            }

            void Clipboard(EditorMainWindow& window)
            {
                wchar_t name[256]{};
                DWORD length{};
                if (!GetUserObjectInformationW(GetProcessWindowStation(), UOI_NAME, name, sizeof(name), &length) ||
                    !_wcsicmp(name, L"WinSta0") || !qEnvironmentVariableIsSet("CEE_TEST_PRIVATE_CLIPBOARD"))
                {
                    Check(false, "refuse to replace the interactive clipboard");
                    return;
                }
                auto& bridge = MirrorRefreshProbe::Bridge(window);
                auto& native = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
                const auto before = native.CaptureScene();
                AzToolsFramework::EntityList entities;
                EditorEntityContextRequestBus::Broadcast(&EditorEntityContextRequestBus::Events::GetLooseEditorEntities, entities);
                for (auto* entity : entities)
                {
                    if (entity->GetName() == "Node")
                    {
                        ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities, EntityIdList{ entity->GetId() });
                    }
                }
                const auto key = bridge.Key(bridge.FirstSelectedMirrorId());
                Check(key.has_value(), "clipboard source");
                auto* actions = AZ::Interface<ActionManagerInternalInterface>::Get();
                const auto shortcut = [&](const char* actionId, Qt::Key letter)
                {
                    auto* action = actions->GetAction(actionId);
                    int count = 0;
                    auto listener = QObject::connect(action, &QAction::triggered, [&count] { ++count; });
                    QApplication::setActiveWindow(window.window());
                    window.setFocus();
                    WindowsKey(reinterpret_cast<HWND>(window.window()->winId()), letter, true);
                    QObject::disconnect(listener);
                    qInfo("Shortcut %s triggered %d", actionId, count);
                    Check(count == 1, actionId);
                };
                const auto serial = GetClipboardSequenceNumber();
                bool hasSequence = false;
                if (serial != qEnvironmentVariable("CEE_CLIPBOARD_SEQUENCE").toUInt(&hasSequence) || !hasSequence ||
                    GetClipboardOwner())
                {
                    Check(false, "clipboard ownership changed before copy");
                    return;
                }
                shortcut("cee.action.entity.copy", Qt::Key_C);
                const auto copied = GetClipboardSequenceNumber();
                Check(EditorMainWindow::HasNodeClipboard() && copied != serial &&
                    native.CaptureScene() == before && !window.CanEditHistory(false), "Windows clipboard copy changes no scene data");
                if (failures || !QGuiApplication::clipboard()->ownsClipboard())
                {
                    Check(false, "copy owns the Windows clipboard");
                    return;
                }
                shortcut("cee.action.entity.paste", Qt::Key_V);
                const auto pasted = native.CaptureScene();
                const auto pastedKey = bridge.Key(bridge.FirstSelectedMirrorId());
                AZ::EntityId parent;
                AZ::TransformBus::EventResult(parent, bridge.FirstSelectedMirrorId(), &AZ::TransformBus::Events::GetParentId);
                Check(pasted != before && pastedKey && pastedKey != key && bridge.Key(parent) == key,
                    "clipboard paste selects new child");
                if (failures || GetClipboardSequenceNumber() != copied || !QGuiApplication::clipboard()->ownsClipboard())
                {
                    Check(false, "cut requires an unchanged clipboard and successful paste");
                    return;
                }
                shortcut("cee.action.entity.cut", Qt::Key_X);
                Check(native.CaptureScene() == before && EditorMainWindow::HasNodeClipboard() &&
                    GetClipboardSequenceNumber() != copied, "cut replaces the clipboard and removes only the copy");
                shortcut("o3de.action.edit.undo", Qt::Key_Z);
                Check(native.CaptureScene() == pasted && bridge.Key(bridge.FirstSelectedMirrorId()) == pastedKey,
                    "one undo for cut restores the selected copy");
                shortcut("o3de.action.edit.undo", Qt::Key_Z);
                Check(native.CaptureScene() == before && !window.IsSceneDirty() && !window.CanEditHistory(false),
                    "one undo for paste reaches clean document");
                if (failures || !QGuiApplication::clipboard()->ownsClipboard() || !key ||
                    bridge.Key(bridge.FirstSelectedMirrorId()) != key)
                {
                    Check(false, "original leaf selected and private clipboard still owned before branching");
                    return;
                }
                shortcut("cee.action.entity.cut", Qt::Key_X);
                Check(!bridge.Resolve(*key).IsValid() && !bridge.FirstSelectedMirrorId().IsValid() &&
                    window.IsSceneDirty() && !bridge.CanReplay(true) && QString::fromUtf8(bridge.ReplayName(false)) == "Cut",
                    "cut the original leaf and replace the paste branch");
                const QDir out(qEnvironmentVariable("CEE_TEST_OUTPUT"));
                shortcut("o3de.action.file.save", Qt::Key_S);
                Check(!window.IsSceneDirty() && QFile::copy(out.filePath("scene.lbp"), out.filePath("cut.lbp")),
                    "archive the saved cut");
                shortcut("o3de.action.edit.undo", Qt::Key_Z);
                Check(window.IsSceneDirty() && !bridge.CanReplay(false) && bridge.CanReplay(true) &&
                    bridge.Key(bridge.FirstSelectedMirrorId()) == key && native.CaptureScene() == before,
                    "undo the saved cut restores the exact original and its selection");
                shortcut("o3de.action.file.save", Qt::Key_S);
                Check(!window.IsSceneDirty() && native.CaptureScene() == before, "resave the restored original");
            }

            void Luban(EditorMainWindow& window, bool readBack)
            {
                if (readBack)
                {
                    CeeMaterialToolbar toolbar;
                    for (auto name : { "MaterialNew", "MaterialOpen" })
                    {
                        auto* button = toolbar.findChild<QToolButton*>(name);
                        Check(button && !button->isEnabled() && !button->toolTip().isEmpty(),
                            "no material commands without a backend material type");
                    }
                    AzToolsFramework::AssetBrowser::SourceFileCreatorList creators;
                    AzToolsFramework::AssetBrowser::AssetBrowserInteractionNotificationBus::Broadcast(
                        &AzToolsFramework::AssetBrowser::AssetBrowserInteractionNotificationBus::Events::AddSourceFileCreators,
                        QDir::tempPath().toUtf8().constData(), AZ::Uuid::CreateNull(), creators);
                    Check(std::none_of(creators.begin(), creators.end(), [](const auto& creator)
                    {
                        return creator.m_identifier == "cee.material";
                    }), "no material creator for Luban");
                }
                const auto selected = []()
                {
                    EntityIdList ids;
                    ToolsApplicationRequestBus::BroadcastResult(ids, &ToolsApplicationRequests::GetSelectedEntities);
                    return ids.size() == 1 ? ids.front() : AZ::EntityId{};
                };
                const auto nodes = []()
                {
                    AzToolsFramework::EntityList entities;
                    EditorEntityContextRequestBus::Broadcast(
                        &EditorEntityContextRequestBus::Events::GetLooseEditorEntities, entities);
                    AZStd::vector<EngineNodeComponent*> result;
                    for (auto* entity : entities)
                    {
                        if (auto* node = entity->FindComponent<EngineNodeComponent>())
                        {
                            result.push_back(node);
                        }
                    }
                    return result;
                };
                const auto find = [&nodes](AZ::u64 key)
                {
                    for (auto* node : nodes())
                    {
                        if (node->GetNodeHandle() == key)
                        {
                            return node;
                        }
                    }
                    return static_cast<EngineNodeComponent*>(nullptr);
                };
                const auto parent = [](AZ::EntityId id)
                {
                    AZ::EntityId result;
                    AZ::TransformBus::EventResult(result, id, &AZ::TransformBus::Events::GetParentId);
                    return result;
                };
                const auto tm = [](AZ::EntityId id)
                {
                    auto result = AZ::Transform::CreateIdentity();
                    AZ::TransformBus::EventResult(result, id, &AZ::TransformBus::Events::GetLocalTM);
                    return result;
                };
                QSettings data(qEnvironmentVariable("CEE_TEST_OUTPUT") + "/keys.ini", QSettings::IniFormat);
                const auto expected = AZ::Vector3(3.0f, -4.0f, 5.0f);
                Check(!window.IsSceneDirty(), "Luban starts clean");
                if (!readBack)
                {
                    Check(nodes().size() == 3, "three-node Luban fixture");
                    AZ::EntityId source;
                    AZ::u64 sourceKey = 0;
                    for (auto* node : nodes())
                    {
                        if (node->GetEntity()->GetName() == "Parent")
                        {
                            source = node->GetEntityId();
                            sourceKey = node->GetNodeHandle();
                        }
                    }
                    Check(source.IsValid(), "fixture parent");
                    if (!source.IsValid())
                    {
                        return;
                    }
                    const bool desktop = qEnvironmentVariableIntValue("CEE_WINDOWS_INPUT") == 1;
                    auto* actions = AZ::Interface<ActionManagerInternalInterface>::Get();
                    const auto command = [&](QAction* action, UINT key = 0, QMenu* menu = nullptr)
                    {
                        if (!action || !action->isEnabled())
                        {
                            Check(false, "command must be enabled before input");
                            return false;
                        }
                        if (!desktop)
                        {
                            action->trigger();
                            return true;
                        }
                        int count = 0;
                        QApplication::setActiveWindow(window.window());
                        window.setFocus();
                        QApplication::processEvents();
                        auto listener = QObject::connect(action, &QAction::triggered, [&count] { ++count; });
                        if (menu)
                        {
                            menu->popup(window.mapToGlobal(QPoint(50, 50)));
                            QApplication::processEvents();
                            const auto item = menu->actionGeometry(action);
                            if (key == VK_RETURN)
                            {
                                const auto handle = reinterpret_cast<HWND>(menu->winId());
                                for (int i = 0; i < menu->actions().size() && menu->activeAction() != action; ++i)
                                {
                                    WindowsKey(handle, VK_DOWN);
                                }
                                if (menu->activeAction() == action)
                                {
                                    WindowsKey(handle, key);
                                }
                            }
                            else
                            {
                                Check(!item.isEmpty() && ClickOnDesktop(menu, item.center()), "click visible menu item");
                            }
                            menu->hide();
                            QApplication::setActiveWindow(window.window());
                        }
                        else if (key)
                        {
                            WindowsKey(reinterpret_cast<HWND>(window.window()->winId()), key, key != VK_DELETE);
                        }
                        else
                        {
                            auto* toolbar = window.findChild<QToolBar*>("MainToolBar");
                            auto* button = toolbar ? toolbar->widgetForAction(action) : nullptr;
                            Check(button && ClickOnDesktop(button, button->rect().center()), "click visible scene tool");
                        }
                        QObject::disconnect(listener);
                        qInfo("Windows %s %s count=%d", key ? "key" : menu ? "menu" : "toolbar", qPrintable(action->text()), count);
                        Check(count == 1, "one native action per input");
                        return count == 1;
                    };
                    const auto clickNode = [&](AZ::EntityId entity)
                    {
                        QApplication::setActiveWindow(window.window());
                        auto* dock = window.GetPaneRegistry().Dock("OutlinerDock");
                        auto* tree = dock ? dock->findChild<QTreeView*>("m_objectTree") : nullptr;
                        if (!tree)
                        {
                            return false;
                        }
                        auto* model = tree->model();
                        // Resolve the current proxy row after any mirror rebuild.
                        tree->expandAll();
                        QApplication::processEvents();
                        const auto index = model->match(model->index(0, 0), EntityOutlinerListModel::EntityIdRole,
                            QVariant::fromValue(static_cast<AZ::u64>(entity)), 1, Qt::MatchExactly | Qt::MatchRecursive).value(0);
                        if (!index.isValid())
                        {
                            qInfo("No Outliner row for %llu", static_cast<unsigned long long>(entity));
                            return false;
                        }
                        tree->scrollTo(index);
                        QApplication::processEvents();
                        auto* view = tree->viewport();
                        const QRect row = tree->visualRect(index).intersected(view->rect());
                        const QPoint point = row.center();
                        const bool hit = !row.isEmpty() && tree->indexAt(point) == index;
                        const bool sent = hit && ClickOnDesktop(view, point);
                        qInfo("Outliner click %s at (%d,%d), hit=%d sent=%d selected=%d", qPrintable(index.data().toString()),
                            point.x(), point.y(), hit, sent, selected() == entity);
                        return sent && selected() == entity;
                    };
                    if (qgetenv("CEE_SANDBOX_STAGE") == "Reparent")
                    {
                        auto* tree = window.GetPaneRegistry().Dock("OutlinerDock")->findChild<QTreeView*>("m_objectTree");
                        auto& bridge = MirrorRefreshProbe::Bridge(window);
                        auto& mirror = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
                        const auto root = parent(source);
                        AZ::u64 leaf = 0;
                        for (auto* node : nodes())
                        {
                            if (parent(node->GetEntityId()) == source)
                            {
                                leaf = node->GetNodeHandle();
                            }
                        }
                        if (!SystemInput::Enabled() || !tree || !leaf || !clickNode(find(leaf)->GetEntityId()))
                        {
                            Check(false, "select the original Node with the system mouse");
                            return;
                        }
                        auto row = [tree](AZ::EntityId id)
                        {
                            auto* model = tree->model();
                            return model->match(model->index(0, 0), EntityOutlinerListModel::EntityIdRole,
                                QVariant::fromValue(static_cast<AZ::u64>(id)), 1, Qt::MatchExactly | Qt::MatchRecursive).value(0);
                        };
                        const auto inspect = [&](const char* step, const QString& owner)
                        {
                            QEventLoop loop;
                            QTimer::singleShot(350, &loop, &QEventLoop::quit);
                            loop.exec();
                            auto* node = find(leaf);
                            const auto index = node ? row(node->GetEntityId()) : QModelIndex{};
                            const auto label = index.data().toString();
                            const auto group = index.parent().data().toString();
                            const bool same = bridge.Key(selected()) == leaf;
                            qInfo("Reparent %s nodes=%zu row=%s parent=%s selected=%d visible=%d", step, nodes().size(),
                                qPrintable(label), qPrintable(group), same, !tree->visualRect(index).isEmpty());
                            const QDir out(qEnvironmentVariable("CEE_TEST_OUTPUT"));
                            Check(tree->grab().save(out.filePath(QString::fromLatin1(step) + ".png")), "capture visible tree");
                            Check(nodes().size() == 3 && node && node->GetEntity()->GetName() == "Manual" &&
                                label == "Manual" && group == owner && same && !tree->visualRect(index).isEmpty(), step);
                        };
                        const auto hwnd = reinterpret_cast<HWND>(window.window()->winId());
                        const auto original = mirror.CaptureScene();
                        WindowsKey(hwnd, VK_F2);
                        QPointer<QLineEdit> editLine = qobject_cast<QLineEdit*>(QApplication::focusWidget());
                        if (!editLine || !tree->isAncestorOf(editLine))
                        {
                            Check(false, "F2 opens the original Node");
                            return;
                        }
                        Check(!actions->GetAction("cee.action.entity.delete")->isEnabled() &&
                            !actions->GetAction("cee.action.entity.cut")->isEnabled(),
                            "destructive scene actions stay disabled during inline editing");
                        WindowsKey(hwnd, 'A', true);
                        WindowsKey(hwnd, VK_DELETE);
                        if (!editLine || !editLine->text().isEmpty() || mirror.CaptureScene() != original)
                        {
                            Check(false, "Delete clears only the selected text");
                            return;
                        }
                        WindowsKey(hwnd, 'Z', true);
                        Check(editLine && editLine->text() == "Node" && mirror.CaptureScene() == original,
                            "Ctrl+Z restores text without any scene command");
                        WindowsKey(hwnd, VK_ESCAPE);
                        WindowsKey(hwnd, VK_F2);
                        auto* line = qobject_cast<QLineEdit*>(QApplication::focusWidget());
                        if (!line || !tree->isAncestorOf(line))
                        {
                            Check(false, "F2 opened a tree editor");
                            return;
                        }
                        WindowsKey(hwnd, 'A', true);
                        for (char letter : QByteArray("Manual"))
                        {
                            WindowsKey(hwnd, letter >= 'a' ? letter - 'a' + 'A' : letter, false, letter);
                        }
                        Check(line->text() == "Manual", "complete the Manual rename");
                        WindowsKey(hwnd, VK_RETURN);
                        inspect("rename", "Parent");
                        const auto renamed = mirror.CaptureScene();
                        Check(SystemInput::Drag(*tree, row(selected()), row(root)), "drop original leaf onto Scene");
                        inspect("drop", "Scene");
                        const auto moved = mirror.CaptureScene();
                        Check(moved != renamed, "parent change reached Luban");
                        Check(actions->GetAction("o3de.action.edit.undo")->toolTip().contains("Reparent"),
                            "scene undo identifies the actual drop command");
                        // Do not reset focus between the drop and the keyboard shortcut.
                        WindowsKey(hwnd, 'Z', true);
                        inspect("undo", "Parent");
                        Check(mirror.CaptureScene() == renamed, "single Ctrl+Z restores the named node");
                        Check(command(actions->GetAction("o3de.action.edit.redo")), "toolbar redo");
                        inspect("redo", "Scene");
                        Check(mirror.CaptureScene() == moved, "toolbar redo retains the named node");
                        auto* edit = AZ::Interface<MenuManagerInternalInterface>::Get()->GetMenu(
                            AZStd::string(EditorIdentifiers::EditMenuIdentifier));
                        Check(edit && command(actions->GetAction("o3de.action.edit.undo"), 0, edit), "Edit menu undo");
                        inspect("menu-undo", "Parent");
                        Check(mirror.CaptureScene() == renamed, "menu undo restores exactly the rename");
                        WindowsKey(hwnd, VK_DELETE);
                        Check(!find(leaf) && nodes().size() == 2, "Delete outside text editing removes the selected leaf");
                        Check(actions->GetAction("o3de.action.edit.undo")->toolTip().contains("Delete"),
                            "scene undo identifies the removal");
                        WindowsKey(hwnd, 'S', true);
                        const QDir out(qEnvironmentVariable("CEE_TEST_OUTPUT"));
                        Check(!window.IsSceneDirty() && QFile::copy(out.filePath("scene.lbp"), out.filePath("deleted.lbp")),
                            "archive a deliberate two-node save for comparison");
                        WindowsKey(hwnd, 'Z', true);
                        inspect("restore-deleted", "Parent");
                        Check(window.IsSceneDirty() && mirror.CaptureScene() == renamed,
                            "undo after saving a deletion restores the same persistent node");
                        WindowsKey(hwnd, 'S', true);
                        Check(!window.IsSceneDirty(), "resave the restored leaf");

                        // A rejected move must leave the previous command at the cursor.
                        // Re-resolve the IDs after replay rebuilt the mirror.
                        auto* restored = find(leaf);
                        if (!restored || !clickNode(parent(restored->GetEntityId())))
                        {
                            Check(false, "select the parent of the restored leaf");
                            return;
                        }
                        const auto ancestor = selected();
                        Check(SystemInput::Drag(*tree, row(ancestor), row(restored->GetEntityId()), SystemInput::DropOutcome::Rejected),
                            "reject dropping Parent onto its own descendant");
                        Check(mirror.CaptureScene() == renamed && !window.IsSceneDirty() && selected() == ancestor &&
                            bridge.CanReplay(true) && actions->GetAction("o3de.action.edit.undo")->toolTip().contains("Rename"),
                            "a rejected drag keeps the selection, save point, rename and redo branch");
                        WindowsKey(hwnd, 'Z', true);
                        Check(mirror.CaptureScene() == original && find(leaf) && find(leaf)->GetEntity()->GetName() == "Node" &&
                            nodes().size() == 3 && window.IsSceneDirty(), "after a rejected drag Ctrl+Z only undoes the rename");
                        Check(command(actions->GetAction("o3de.action.edit.redo")), "redo the rename");
                        Check(!window.IsSceneDirty() && mirror.CaptureScene() == renamed, "return to saved three-node state");

                        // Outliner supports dragging an unselected row. The previous
                        // selection belongs to the before-state of the command.
                        const auto rootKey = bridge.Key(parent(bridge.Resolve(sourceKey)));
                        if (!rootKey || !clickNode(bridge.Resolve(sourceKey)) ||
                            !SystemInput::Drag(*tree, row(bridge.Resolve(leaf)), row(bridge.Resolve(*rootKey))))
                        {
                            Check(false, "drag the unselected leaf away from the selected parent");
                            return;
                        }
                        inspect("unselected-drop", "Scene");
                        Check(mirror.CaptureScene() == moved && window.IsSceneDirty() && !bridge.CanReplay(true) &&
                            actions->GetAction("o3de.action.edit.undo")->toolTip().contains("Reparent"),
                            "unselected row reparent writes Luban and branches exactly once");
                        WindowsKey(hwnd, 'Z', true);
                        Check(bridge.Key(selected()) == sourceKey && !window.IsSceneDirty() &&
                            bridge.Key(parent(bridge.Resolve(leaf))) == sourceKey && mirror.CaptureScene() == renamed,
                            "undo unselected drop restores Parent selection and saved hierarchy");
                        if (failures)
                        {
                            return;
                        }
                        auto* undoAction = actions->GetAction("o3de.action.edit.undo");
                        auto* redoAction = actions->GetAction("o3de.action.edit.redo");
                        const auto state = [&](const char* step, const IEntityMirror::Snapshot& expectedScene,
                            AZ::u64 owner, AZ::u64 selection, const char* label, bool dirty, const char* undo, const char* redo)
                        {
                            QApplication::processEvents();
                            const auto id = bridge.Resolve(leaf);
                            const auto index = row(id);
                            const auto selectedIndex = row(selected());
                            const auto parentKey = bridge.Key(parent(id)).value_or(0);
                            const auto selectedKey = bridge.Key(selected()).value_or(0);
                            qInfo("History %s nodes=%zu leaf=%llu name=%s parent=%llu selection=%llu undo=[%s] redo=[%s] dirty=%d",
                                step, nodes().size(), leaf, qPrintable(index.data().toString()), parentKey, selectedKey,
                                bridge.ReplayName(false), bridge.ReplayName(true), window.IsSceneDirty());
                            Check(nodes().size() == 3 && id.IsValid() && index.data().toString() == label &&
                                parentKey == owner && index.parent() == row(bridge.Resolve(owner)) &&
                                selectedKey == selection && selectedIndex.isValid() && tree->selectionModel()->isSelected(selectedIndex) &&
                                bridge.CanReplay(false) == bool(*undo) && bridge.CanReplay(true) == bool(*redo) &&
                                QString::fromUtf8(bridge.ReplayName(false)).startsWith(undo) &&
                                QString::fromUtf8(bridge.ReplayName(true)).startsWith(redo) &&
                                window.IsSceneDirty() == dirty && mirror.CaptureScene() == expectedScene, step);
                        };
                        const auto burst = [&](bool redo, int presses, int expectedCount)
                        {
                            int count = 0;
                            auto listener = QObject::connect(redo ? redoAction : undoAction, &QAction::triggered, [&count] { ++count; });
                            SystemInput::Request(hwnd, redo ? "redo-burst" : "undo-burst", presses, 0);
                            QObject::disconnect(listener);
                            qInfo("History burst redo=%d presses=%d commands=%d", redo, presses, count);
                            Check(count == expectedCount, "history shortcut count bounded by available commands");
                        };
                        state("unselected-undo", renamed, sourceKey, sourceKey, "Manual", false, "Rename", "Reparent");
                        burst(true, 2, 1);
                        state("redo-end", moved, *rootKey, leaf, "Manual", true, "Reparent", "");
                        WindowsKey(hwnd, 'S', true);
                        Check(!window.IsSceneDirty() && QFile::copy(out.filePath("scene.lbp"), out.filePath("moved.lbp")),
                            "archive the moved node with native sibling order");
                        burst(false, 3, 2);
                        state("undo-start", original, sourceKey, leaf, "Node", true, "", "Rename");
                        burst(true, 2, 2);
                        state("redo-saved", moved, *rootKey, leaf, "Manual", false, "Reparent", "");
                        burst(false, 1, 1);
                        state("undo-moved", renamed, sourceKey, sourceKey, "Manual", true, "Rename", "Reparent");
                        WindowsKey(hwnd, 'S', true);
                        auto* search = window.GetPaneRegistry().Dock("OutlinerDock")->findChild<QLineEdit*>("textSearch");
                        if (!search || !ClickOnDesktop(search, search->rect().center()) || !search->hasFocus())
                        {
                            Check(false, "focus the Outliner search field");
                            return;
                        }
                        WindowsKey(hwnd, 'M');
                        WindowsKey(hwnd, 'Z', true);
                        Check(search->text().isEmpty() && search->hasFocus() && !actions->GetAction("cee.action.entity.delete")->isEnabled(),
                            "search consumes local undo and blocks scene deletion");
                        Check(clickNode(bridge.Resolve(leaf)), "return focus to the original leaf");
                        state("after-search", renamed, sourceKey, leaf, "Manual", false, "Rename", "Reparent");
                        {
                            SystemInput::UndoDelivery delivery;
                            Check(SystemInput::Drag(*tree, row(bridge.Resolve(leaf)), row(bridge.Resolve(*rootKey)),
                                SystemInput::DropOutcome::SimultaneousUndo), "mouse release and Ctrl+Z in one SendInput batch");
                            qInfo("Simultaneous Ctrl+Z native=%d Qt=%d", delivery.nativeUndo, delivery.qtUndo);
                            if (!delivery.nativeUndo && !delivery.qtUndo)
                            {
                                state("release-only", moved, *rootKey, leaf, "Manual", true, "Reparent", "");
                                burst(false, 1, 1);
                            }
                            state("simultaneous-end", renamed, sourceKey, leaf, "Manual", false, "Rename", "Reparent");
                        }
                        SystemInput::UndoDelivery delivery;
                        Check(SystemInput::Drag(*tree, row(bridge.Resolve(leaf)), row(bridge.Resolve(*rootKey)),
                            SystemInput::DropOutcome::ImmediateUndo) && delivery.nativeUndo && delivery.qtUndo,
                            "Ctrl+Z delivered immediately after drop returns");
                        state("immediate-undo", renamed, sourceKey, leaf, "Manual", false, "Rename", "Reparent");
                        burst(true, 1, 1);
                        state("immediate-redo", moved, *rootKey, leaf, "Manual", true, "Reparent", "");
                        Check(clickNode(bridge.Resolve(sourceKey)), "select former parent after moving its child");
                        WindowsKey(hwnd, VK_DELETE);
                        Check(nodes().size() == 2 && !bridge.Resolve(sourceKey).IsValid() && bridge.Resolve(leaf).IsValid() &&
                            bridge.Key(parent(bridge.Resolve(leaf))) == rootKey && !selected().IsValid() &&
                            window.IsSceneDirty() && !bridge.CanReplay(true), "deleting the old parent keeps the moved leaf");
                        burst(false, 1, 1);
                        state("restore-parent", moved, *rootKey, sourceKey, "Manual", true, "Reparent", "Delete");
                        burst(false, 1, 1);
                        state("finish", renamed, sourceKey, leaf, "Manual", false, "Rename", "Reparent");
                        return;
                    }
                    if (desktop)
                    {
                        Check(clickNode(source), "Windows click selects the Outliner parent");
                    }
                    else
                    {
                        ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities, EntityIdList{ source });
                    }
                    AZ::EntityId invalid;
                    EditorRequests::Bus::BroadcastResult(invalid, &EditorRequests::CreateNewEntityAsChild, AZ::EntityId(1234567));
                    const auto* count = window.findChild<QLabel*>("SceneSelectionCount");
                    Check(count && count->text().startsWith("1 "), "native selection count");
                    Check(!invalid.IsValid() && !window.IsSceneDirty() && selected() == source, "bad parent leaves Luban unchanged");
                    auto* create = actions->GetAction("cee.action.entity.create");
                    Check(create && create->isEnabled(), "Luban menu creation enabled");
                    if (!create)
                    {
                        return;
                    }
                    auto& native = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
                    const auto initialScene = native.CaptureScene();
                    auto* createMenu = AZ::Interface<MenuManagerInternalInterface>::Get()->GetMenu(
                        AZStd::string(EditorIdentifiers::EntityCreationMenuIdentifier));
                    if (!createMenu || !command(create, 0, createMenu))
                    {
                        Check(false, "create command in entity menu");
                        return;
                    }
                    const auto firstScene = native.CaptureScene();
                    auto* current = find(sourceKey);
                    const auto first = selected();
                    qInfo("Luban create: nodes=%zu, pending=%d, dirty=%d, parent key=%llu, status=%s",
                        nodes().size(), window.HasPendingCreate(), window.IsSceneDirty(),
                        static_cast<unsigned long long>(sourceKey), qPrintable(window.statusBar()->currentMessage()));
                    Check(nodes().size() == 4 && first.IsValid() && current && parent(first) == current->GetEntityId() &&
                        window.IsSceneDirty(), "menu creates and selects a child under the remapped parent");
                    if (!first.IsValid())
                    {
                        return;
                    }
                    AZ::EntityId second;
                    if (desktop)
                    {
                        if (!command(create, VK_RETURN, createMenu))
                        {
                            return;
                        }
                        second = selected();
                    }
                    else
                    {
                        EditorRequests::Bus::BroadcastResult(second, &EditorRequests::CreateNewEntityAsChild, first);
                    }
                    Check(second.IsValid() && selected() == second && nodes().size() == 5, "explicit child returns current mirror id");
                    if (!second.IsValid())
                    {
                        return;
                    }
                    const auto secondScene = native.CaptureScene();
                    auto* node = static_cast<EngineNodeComponent*>(nullptr);
                    for (auto* entry : nodes())
                    {
                        if (entry->GetEntityId() == second)
                        {
                            node = entry;
                        }
                        if (entry->GetEntityId() == parent(second))
                        {
                            data.setValue("parent", qulonglong(entry->GetNodeHandle()));
                        }
                    }
                    if (!node)
                    {
                        Check(false, "resolve selected object");
                        return;
                    }
                    data.setValue("child", qulonglong(node->GetNodeHandle()));
                    auto* name = azrtti_cast<EnginePropertyString*>(node->FindProperty("Name"));
                    auto* disabled = azrtti_cast<EnginePropertyBool*>(node->FindProperty("Disabled"));
                    Check(name && disabled, "native reflected fields");
                    if (!name || !disabled)
                    {
                        return;
                    }
                    auto named = secondScene;
                    auto propertyScene = secondScene;
                    IEntityMirror::Snapshot afterX;
                    IEntityMirror::Snapshot afterY;
                    if (desktop)
                    {
                        const auto handle = reinterpret_cast<HWND>(window.window()->winId());
                        if (!clickNode(parent(second)) || !clickNode(second))
                        {
                            Check(false, "select the new child in the Outliner");
                            return;
                        }
                        WindowsKey(handle, VK_F2);
                        auto* input = qobject_cast<QLineEdit*>(QApplication::focusWidget());
                        if (!input || !window.GetPaneRegistry().Dock("OutlinerDock")->isAncestorOf(input))
                        {
                            Check(false, "rename the new child in the Outliner");
                            return;
                        }
                        WindowsKey(handle, 'A', true);
                        for (char letter : QByteArray("CEE child"))
                        {
                            WindowsKey(handle, letter >= 'a' && letter <= 'z' ? letter - 'a' + 'A' : letter, false, letter);
                        }
                        Check(input->text() == "CEE child", "type mixed-case text into the Outliner");
                        WindowsKey(handle, VK_RETURN);
                        // QAbstractItemDelegate queues commitData for Enter.
                        // Snapshot the committed model, not the in-place editor.
                        QElapsedTimer rename;
                        rename.start();
                        while (name->m_value != "CEE child" && rename.elapsed() < 1500)
                        {
                            QEventLoop loop;
                            QTimer::singleShot(10, &loop, &QEventLoop::quit);
                            loop.exec();
                        }
                        qInfo("Windows native name '%s'", name->m_value.c_str());
                        named = native.CaptureScene();
                        Check(name->m_value == "CEE child" && named != secondScene, "Outliner rename changes the native scene");

                        auto* inspector = window.GetPaneRegistry().Dock("InspectorDock");
                        auto propertyFields = [inspector]<typename T>(const QString& text, qsizetype required)
                        {
                            // Selection changes rebuild the Inspector asynchronously.
                            // Wait for the requested row to finish layout before
                            // sending the one click. Never repeat an edit on timeout.
                            QElapsedTimer deadline;
                            deadline.start();
                            do
                            {
                                QEventLoop settle;
                                QTimer::singleShot(25, &settle, &QEventLoop::quit);
                                settle.exec();
                                for (auto* label : inspector->findChildren<QLabel*>())
                                {
                                    if (!label->isVisible() || label->text() != text)
                                    {
                                        continue;
                                    }
                                    // DPE reparents columns to a shared scroll surface.
                                    QList<T*> fields;
                                    const QRect row(label->mapTo(inspector, QPoint()), label->size());
                                    for (auto* field : inspector->findChildren<T*>())
                                    {
                                        const auto y = field->mapTo(inspector, field->rect().center()).y();
                                        if (field->isVisible() && field->isEnabled() && row.top() <= y && y <= row.bottom())
                                        {
                                            fields.push_back(field);
                                        }
                                    }
                                    if (fields.size() == required)
                                    {
                                        qInfo("Windows Inspector %s ready in %lld ms", qPrintable(text), deadline.elapsed());
                                        return fields;
                                    }
                                }
                            } while (deadline.elapsed() < 2500);
                            return QList<T*>{};
                        };
                        auto expose = [](QWidget* widget)
                        {
                            for (auto* p = widget->parentWidget(); p; p = p->parentWidget())
                            {
                                if (auto* scroll = qobject_cast<QScrollArea*>(p))
                                {
                                    scroll->ensureWidgetVisible(widget);
                                }
                            }
                            QApplication::processEvents();
                        };
                        QPointer<QCheckBox> box = propertyFields.operator()<QCheckBox>("Disabled", 1).value(0);
                        if (box)
                        {
                            expose(box);
                        }
                        const auto inspectorImage = QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("scene-inspector.png");
                        qInfo("Disabled control: found=%d enabled=%d checked=%d mirrored=%d", bool(box), box && box->isEnabled(),
                            box && box->isChecked(), disabled->m_value);
                        int toggles = 0;
                        QMetaObject::Connection listener;
                        if (box)
                        {
                            listener = QObject::connect(box, &QCheckBox::toggled, [&toggles](bool checked)
                            {
                                ++toggles;
                                qInfo("Disabled toggled %d", checked);
                            });
                        }
                        const bool clicked = box && !box->isChecked() && ClickOnDesktop(box, { 8, box->rect().center().y() });
                        QEventLoop update;
                        QTimer::singleShot(150, &update, &QEventLoop::quit);
                        update.exec();
                        QObject::disconnect(listener);
                        qInfo("Windows Disabled click=%d changes=%d checked=%d mirrored=%d name='%s'", clicked, toggles,
                            box && box->isChecked(), disabled->m_value, name->m_value.c_str());
                        Check(inspector->grab().save(inspectorImage), "record the reflected native fields");
                        if (!clicked || toggles != 1 || !disabled->m_value)
                        {
                            Check(false, "toggle Disabled in the native scene Inspector");
                            return;
                        }
                        propertyScene = native.CaptureScene();
                        Check(propertyScene != named, "Inspector toggle changes the native scene");
                        for (int axis = 0; axis < 3; ++axis)
                        {
                            const auto fields = propertyFields.operator()<QDoubleSpinBox>("Translate", 3);
                            if (fields.size() != 3)
                            {
                                Check(false, "Inspector exposes three translation coordinates");
                                return;
                            }
                            QPointer<QDoubleSpinBox> spin = fields[axis];
                            expose(spin);
                            if (!spin || !ClickOnDesktop(spin, spin->rect().center()))
                            {
                                Check(false, "focus a visible translation field");
                                return;
                            }
                            WindowsKey(handle, 'A', true);
                            if (axis == 1)
                            {
                                WindowsKey(handle, VK_OEM_MINUS);
                            }
                            WindowsKey(handle, '3' + axis);
                            WindowsKey(handle, VK_RETURN);
                            const auto position = tm(second).GetTranslation();
                            qInfo("Windows Translate %d -> (%f,%f,%f)", axis,
                                position.GetX(), position.GetY(), position.GetZ());
                            Check(position.GetElement(axis) == expected.GetElement(axis), "commit one coordinate in the Inspector");
                            if (axis == 0)
                            {
                                afterX = native.CaptureScene();
                            }
                            else if (axis == 1)
                            {
                                afterY = native.CaptureScene();
                            }
                        }
                        Check(tm(second).GetTranslation().IsClose(expected), "three typed translation coordinates");
                    }
                    else
                    {
                        name->m_value = "CEE child";
                        disabled->m_value = true;
                        PropertyEditorEntityChangeNotificationBus::Event(second,
                            &PropertyEditorEntityChangeNotificationBus::Events::OnEntityComponentPropertyChanged, node->GetId());
                        propertyScene = native.CaptureScene();
                        AZ::TransformBus::Event(second, &AZ::TransformBus::Events::SetLocalTM, AZ::Transform::CreateTranslation(expected));
                    }
                    const auto target = QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("scene.lbp");
                    const auto contents = [](const QString& path)
                    {
                        QFile file(path);
                        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
                    };
                    const auto originalBytes = contents(target);
                    const auto title = window.windowTitle();
                    auto* timer = window.findChild<QTimer*>("SceneAutosave");
                    Check(timer && QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection), "native recovery timer");
                    QDirIterator copies(QDir(qEnvironmentVariable("CEE_USER_ROOT")).filePath("Recovery"),
                        { QStringLiteral("*.lbp") }, QDir::Files, QDirIterator::Subdirectories);
                    const auto recoveryPath = copies.hasNext() ? copies.next() : QString{};
                    const auto recovered = contents(recoveryPath);
                    Check(!originalBytes.isEmpty() && !recovered.isEmpty() && recovered != originalBytes && !copies.hasNext() &&
                        window.IsSceneDirty() && window.windowTitle() == title && contents(target) == originalBytes,
                        "recovery writes a separate product and preserves the manual save point");
                    const auto unsaved = native.CaptureScene();
                    const auto unsupported = QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("unsupported.lbp");
                    const auto protectedBytes = contents(unsupported);
                    const auto unsupportedPath = unsupported.toUtf8();
                    Check(!protectedBytes.isEmpty() && !native.OpenScene(unsupportedPath.constData()) &&
                        !native.SaveScene(unsupportedPath.constData()) && contents(unsupported) == protectedBytes &&
                        native.CaptureScene() == unsaved && selected() == second && window.IsSceneDirty() &&
                        window.windowTitle() == title && window.CanEditHistory(false) && !window.CanEditHistory(true),
                        "unsupported Luban load and overwrite preserve the product and live edits");
                    const auto copy = QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("manual-copy.lbp");
                    Check(native.SaveScene(copy.toUtf8().constData()) && contents(copy) == recovered &&
                        contents(target) == originalBytes && window.IsSceneDirty() && window.windowTitle() == title &&
                        selected() == second && window.CanEditHistory(false) && !window.CanEditHistory(true),
                        "manual copy preserves the original document and unsaved edits");
                    Check(timer && QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection) &&
                        contents(recoveryPath) == recovered && contents(target) == originalBytes &&
                        native.CaptureScene() == unsaved && window.IsSceneDirty(), "repeat recovery uses the same product");
                    const auto cancelClose = [&]
                    {
                        QList<QMessageBox::StandardButton> answers{ QMessageBox::Cancel };
                        QTimer responder;
                        AnswerDocumentDialogs(responder, answers);
                        if (desktop)
                        {
                            // The platform queues the close event. Keep the
                            // responder alive until the modal dialog returns.
                            QEventLoop loop;
                            QObject::connect(&responder, &QTimer::timeout, &loop, [&]
                            {
                                if (answers.isEmpty())
                                {
                                    loop.quit();
                                }
                            });
                            QTimer::singleShot(3000, &loop, &QEventLoop::quit);
                            PostMessageW(reinterpret_cast<HWND>(window.window()->winId()), WM_CLOSE, 0, 0);
                            loop.exec();
                        }
                        else
                        {
                            QCloseEvent close;
                            QApplication::sendEvent(&window, &close);
                            Check(!close.isAccepted(), "closing a dirty scene was rejected");
                        }
                        window.setFocus();
                        Check(answers.isEmpty() && window.isVisible() && window.IsSceneDirty(),
                            "cancel closing an edited Luban scene");
                    };
                    cancelClose();
                    Check(selected() == second && native.CaptureScene() == unsaved && contents(target) == originalBytes &&
                        contents(recoveryPath) == recovered && window.CanEditHistory(false) && !window.CanEditHistory(true),
                        "close cancellation keeps scene, selection, history and both files");
                    window.setFocus();
                    const auto failedSave = [&]
                    {
                        QList<QMessageBox::StandardButton> answers{ QMessageBox::Ok };
                        QTimer responder;
                        AnswerDocumentDialogs(responder, answers);
                        const bool result = desktop ? command(actions->GetAction("o3de.action.file.save"), 'S') : !window.SaveLevel();
                        return result && answers.isEmpty() && window.IsSceneDirty();
                    };
                    for (auto fault : { LubanFaults::Save::ShortWrite, LubanFaults::Save::InterruptCommit })
                    {
                        LubanFaults::nextSave = fault;
                        const bool failed = failedSave();
                        window.setFocus();
                        Check(failed && LubanFaults::nextSave == LubanFaults::Save::Normal &&
                            contents(target) == originalBytes && contents(recoveryPath) == recovered &&
                            window.IsSceneDirty() && window.windowTitle() == title && selected() == second &&
                            native.CaptureScene() == unsaved && window.CanEditHistory(false) && !window.CanEditHistory(true),
                            fault == LubanFaults::Save::ShortWrite ? "short write preserves files and live state"
                                : "commit interruption preserves files and live state");
                    }
                    const auto path = target.toStdWString();
                    const DWORD attributes = GetFileAttributesW(path.c_str());
                    if (attributes != INVALID_FILE_ATTRIBUTES &&
                        SetFileAttributesW(path.c_str(), attributes | FILE_ATTRIBUTE_READONLY))
                    {
                        const bool failed = failedSave();
                        const bool restored = SetFileAttributesW(path.c_str(), attributes) != 0;
                        Check(failed && restored && contents(target) == originalBytes && contents(copy) == recovered &&
                            contents(recoveryPath) == recovered && native.CaptureScene() == unsaved &&
                            window.IsSceneDirty() && selected() == second && window.windowTitle() == title &&
                            window.CanEditHistory(false) && !window.CanEditHistory(true),
                            "read-only scene preserves original, copies, history and selection");
                    }
                    else
                    {
                        Check(false, "mark the disposable scene read-only");
                    }
                    // The Windows CRT opens without delete sharing. The temporary
                    // product can be written, but the final replacement must fail.
                    FILE* locked = nullptr;
                    if (_wfopen_s(&locked, target.toStdWString().c_str(), L"rb") == 0)
                    {
                        const bool failed = failedSave();
                        std::fclose(locked);
                        Check(failed && contents(target) == originalBytes && window.IsSceneDirty() && window.windowTitle() == title,
                            "blocked native commit preserves the original bytes and dirty state");
                    }
                    else
                    {
                        Check(false, "lock the disposable scene for a commit failure");
                    }
                    const bool saved = desktop ? command(actions->GetAction("o3de.action.file.save"), 'S') : window.SaveLevel();
                    Check(saved && !window.IsSceneDirty() && contents(target) == recovered,
                        "manual save after unlocking writes the recovery values to the original path");
                    qInfo("Luban after save name='%s' disabled=%d scene matches=%d", name->m_value.c_str(),
                        disabled->m_value, native.CaptureScene() == unsaved);
                    PropertyEditorEntityChangeNotificationBus::Event(second,
                        &PropertyEditorEntityChangeNotificationBus::Events::OnEntityComponentPropertyChanged, node->GetId());
                    Check(!window.IsSceneDirty() && native.CaptureScene() == unsaved, "same values preserve save point");

                    QApplication::setActiveWindow(window.window());
                    window.setFocus();
                    auto* undo = actions->GetAction("o3de.action.edit.undo");
                    auto* redo = actions->GetAction("o3de.action.edit.redo");
                    const auto key = node->GetNodeHandle();
                    Check(undo->isEnabled() && !redo->isEnabled(), "Luban history enabled at save point");
                    auto replay = [&](QAction* action)
                    {
                        window.setFocus();
                        Check(action->isEnabled(), "expected a native undo or redo entry");
                        command(action);
                    };
                    // Continue the same history across a manual save. Every replay can
                    // rebuild the mirror, so use stable keys and resolve fresh entity IDs.
                    auto& historyBridge = MirrorRefreshProbe::Bridge(window);
                    auto* destination = find(sourceKey);
                    if (!destination || historyBridge.Key(selected()) != key)
                    {
                        Check(false, "resolve the round trip reparent endpoints");
                        return;
                    }
                    if (desktop)
                    {
                        auto* dock = window.GetPaneRegistry().Dock("OutlinerDock");
                        auto* tree = dock ? dock->findChild<QTreeView*>("m_objectTree") : nullptr;
                        if (!tree || !tree->isVisible())
                        {
                            Check(false, "visible Outliner for Windows drop");
                            return;
                        }
                        tree->expandAll();
                        QApplication::processEvents();
                        const auto row = [tree](AZ::EntityId id)
                        {
                            auto* model = tree->model();
                            return model->match(model->index(0, 0), EntityOutlinerListModel::EntityIdRole,
                                QVariant::fromValue(static_cast<AZ::u64>(id)), 1, Qt::MatchExactly | Qt::MatchRecursive).value(0);
                        };
                        const auto from = row(selected());
                        const auto to = row(destination->GetEntityId());
                        if (!(SystemInput::Enabled() ? SystemInput::Drag(*tree, from, to) : DropOnOutliner(*tree, from, to)))
                        {
                            Check(false, "Windows OLE target accepts the Outliner model data");
                            return;
                        }
                    }
                    else
                    {
                        ScopedUndoBatch batch("Round trip reparent");
                        AZ::TransformBus::Event(selected(), &AZ::TransformBus::Events::SetParentRelative, destination->GetEntityId());
                    }
                    const auto reparented = native.CaptureScene();
                    Check(reparented != unsaved && historyBridge.Key(parent(selected())) == sourceKey,
                        "reparent changed the native parent");
                    if (!command(actions->GetAction("cee.action.entity.duplicate"), 'D'))
                    {
                        return;
                    }
                    const auto duplicate = historyBridge.Key(selected());
                    const auto duplicated = native.CaptureScene();
                    if (!duplicate || duplicate == key || nodes().size() != 6 || duplicated == reparented)
                    {
                        Check(false, "duplicate the moved child before replay");
                        return;
                    }
                    if (!command(actions->GetAction("cee.action.entity.delete"), VK_DELETE))
                    {
                        return;
                    }
                    const auto deleted = native.CaptureScene();
                    Check(!find(*duplicate) && nodes().size() == 5 && deleted != duplicated, "delete only the duplicate");
                    replay(undo);
                    Check(native.CaptureScene() == duplicated && historyBridge.Key(selected()) == duplicate,
                        "undo delete restores the selected duplicate");
                    replay(undo);
                    Check(native.CaptureScene() == reparented && historyBridge.Key(selected()) == key,
                        "undo duplicate restores the reparented child");
                    replay(undo);
                    Check(native.CaptureScene() == unsaved && !window.IsSceneDirty(), "undo reparent reaches the manual save");
                    if (desktop)
                    {
                        replay(undo);
                        Check(native.CaptureScene() == afterY, "undo only Z");
                        replay(undo);
                        Check(native.CaptureScene() == afterX, "undo only Y");
                    }
                    replay(undo);
                    auto* previous = find(key);
                    Check(native.CaptureScene() == propertyScene && window.IsSceneDirty() && previous &&
                        tm(previous->GetEntityId()).GetTranslation().IsZero() &&
                        previous->GetEntity()->GetName() == "CEE child", "undo local transform only");
                    if (desktop)
                    {
                        replay(undo);
                        Check(native.CaptureScene() == named, "undo only the Inspector toggle");
                    }
                    replay(undo);
                    previous = find(key);
                    Check(native.CaptureScene() == secondScene && previous && previous->GetEntity()->GetName() == "Node",
                        "undo reflected fields");
                    replay(undo);
                    Check(native.CaptureScene() == firstScene && !find(key) && nodes().size() == 4, "undo second child creation");
                    replay(undo);
                    Check(native.CaptureScene() == initialScene && !undo->isEnabled() && nodes().size() == 3,
                        "one command per create and edit");
                    int step = 0;
                    // The UI commits the name, checkbox and each axis separately.
                    // The API fixture commits two grouped edits instead.
                    const AZStd::vector<const IEntityMirror::Snapshot*> steps = {
                        &firstScene, &secondScene, desktop ? &named : nullptr, &propertyScene,
                        desktop ? &afterX : nullptr, desktop ? &afterY : nullptr, &unsaved, &reparented, &duplicated, &deleted };
                    for (const auto* state : steps)
                    {
                        if (!state)
                        {
                            continue;
                        }
                        replay(redo);
                        ++step;
                        qInfo("Luban round trip redo %d, dirty=%d", step, window.IsSceneDirty());
                        Check(native.CaptureScene() == *state && window.IsSceneDirty() == (state != &unsaved),
                            "redo restores exact native bytes and crosses the save point only once");
                    }
                    Check(step == (desktop ? 10 : 7) && !redo->isEnabled() && !find(*duplicate),
                        "each committed edit consumes exactly one redo entry");
                    cancelClose();
                    Check(native.CaptureScene() == deleted && contents(target) == recovered && undo->isEnabled(),
                        "cancel after replay preserves current edits and the saved scene");
                    replay(undo);
                    replay(undo);
                    replay(undo);
                    Check(!window.IsSceneDirty() && native.CaptureScene() == unsaved && find(key), "return to the saved point");
                    if (!find(key))
                    {
                        return;
                    }
                    const auto restoredId = find(key)->GetEntityId();
                    ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities, EntityIdList{ restoredId });
                    {
                        ScopedUndoBatch drag("Move");
                        for (int step = 1; step <= 4; ++step)
                        {
                            AZ::TransformBus::Event(restoredId, &AZ::TransformBus::Events::SetLocalTM,
                                AZ::Transform::CreateTranslation(expected * static_cast<float>(step + 1)));
                        }
                    }
                    replay(undo);
                    Check(!window.IsSceneDirty() && find(key) && tm(find(key)->GetEntityId()).GetTranslation().IsClose(expected),
                        "one batch for four drag updates");
                    if (!find(key))
                    {
                        return;
                    }
                    const auto cancelId = find(key)->GetEntityId();
                    {
                        ScopedUndoBatch gesture("Cancelled move");
                        const auto original = tm(cancelId);
                        AZ::TransformBus::Event(cancelId, &AZ::TransformBus::Events::SetLocalTranslation, AZ::Vector3::CreateAxisX());
                        AZ::TransformBus::Event(cancelId, &AZ::TransformBus::Events::SetLocalTM, original);
                    }
                    Check(!window.IsSceneDirty() && redo->isEnabled(), "cancel keeps save point and redo");
                    if (desktop)
                    {
                        const auto handle = reinterpret_cast<HWND>(window.window()->winId());
                        // A second click on an already selected row starts Qt's
                        // delayed SelectedClicked editor. Exercise F2 separately
                        // by switching the selection before typing.
                        Check(find(sourceKey) && clickNode(find(sourceKey)->GetEntityId()), "return to the parent");
                        Check(clickNode(find(key)->GetEntityId()), "select the visible child for renaming");
                        WindowsKey(handle, VK_F2);
                        auto* line = qobject_cast<QLineEdit*>(QApplication::focusWidget());
                        if (!line || !window.GetPaneRegistry().Dock("OutlinerDock")->isAncestorOf(line))
                        {
                            Check(false, "F2 enters the Outliner name editor");
                            return;
                        }
                        const auto text = line->text();
                        const auto beforeTyping = native.CaptureScene();
                        WindowsKey(handle, 'A', true);
                        WindowsKey(handle, 'X');
                        Check(line->text() == "x", "Outliner receives text with scene history available");
                        WindowsKey(handle, 'Z', true);
                        Check(QApplication::focusWidget() == line && line->text() == text &&
                            native.CaptureScene() == beforeTyping && !window.IsSceneDirty(),
                            "Ctrl+Z in the Outliner text editor does not undo a scene command");
                        WindowsKey(handle, 'A', true);
                        for (const auto letter : QByteArray("RENAMED"))
                        {
                            WindowsKey(handle, letter);
                        }
                        qInfo("Outliner input %s", qPrintable(line->text()));
                        WindowsKey(handle, VK_RETURN);
                        QApplication::processEvents();
                        Check(find(key) && find(key)->GetEntity()->GetName() == "renamed", "commit typed Outliner name");
                    }
                    else
                    {
                        find(key)->GetEntity()->SetName("Renamed");
                    }
                    Check(window.IsSceneDirty() && !redo->isEnabled(), "rename branches after undo");
                    replay(undo);
                    Check(!window.IsSceneDirty() && find(key) && find(key)->GetEntity()->GetName() == "CEE child",
                        "rename undo reaches clean point");
                    if (!find(key))
                    {
                        return;
                    }
                    const auto toRemove = find(key)->GetEntityId();
                    ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities,
                        EntityIdList{ parent(toRemove), toRemove });
                    window.DeleteSelection();
                    Check(nodes().size() == 3 && !find(key), "selected subtree removed once");
                    replay(undo);
                    Check(!window.IsSceneDirty() && find(key) && nodes().size() == 5, "restore subtree and original key");
                    replay(redo);
                    Check(!find(key) && nodes().size() == 3, "repeat native subtree delete");
                    replay(undo);
                    const auto ownerKey = data.value("parent").toULongLong();
                    auto choose = [&](AZ::u64 id)
                    {
                        auto* target = find(id);
                        if (!target)
                        {
                            Check(false, "resolve native selection after replay");
                            return false;
                        }
                        ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities,
                            EntityIdList{ target->GetEntityId() });
                        return true;
                    };
                    if (!choose(key) || !find(sourceKey))
                    {
                        return;
                    }
                    for (bool dragSelected : { true, false })
                    {
                        auto* dock = window.GetPaneRegistry().Dock("OutlinerDock");
                        auto* tree = dock ? dock->findChild<QTreeView*>("m_objectTree") : nullptr;
                        Check(tree && tree->isVisible(), "visible Outliner tree");
                        if (tree)
                        {
                            tree->expandAll();
                            QApplication::processEvents();
                            auto* model = tree->model();
                            const auto lookup = [&](AZ::EntityId id)
                            {
                                return model->match(model->index(0, 0), EntityOutlinerListModel::EntityIdRole,
                                    QVariant::fromValue(static_cast<AZ::u64>(id)), 1, Qt::MatchExactly | Qt::MatchRecursive).value(0);
                            };
                            const auto from = lookup(selected());
                            const auto to = lookup(find(sourceKey)->GetEntityId());
                            Check(from.isValid() && to.isValid(), "Outliner drag source and destination");
                            if (from.isValid() && to.isValid())
                            {
                                tree->scrollTo(to);
                                const auto pt = tree->visualRect(to).center();
                                std::unique_ptr<QMimeData> mime(model->mimeData({from}));
                                // A drag from an unselected row must work even
                                // when the old parent is the current selection.
                                if (!dragSelected)
                                {
                                    Check(choose(ownerKey), "select the old parent before dropping its child");
                                }
                                QDragEnterEvent enter(pt, tree->defaultDropAction(), mime.get(), Qt::LeftButton, Qt::NoModifier);
                                QDragMoveEvent move(pt, tree->defaultDropAction(), mime.get(), Qt::LeftButton, Qt::NoModifier);
                                QDropEvent drop(pt, tree->defaultDropAction(), mime.get(), Qt::LeftButton, Qt::NoModifier);
                                QApplication::sendEvent(tree->viewport(), &enter);
                                QApplication::sendEvent(tree->viewport(), &move);
                                QApplication::sendEvent(tree->viewport(), &drop);
                                QApplication::processEvents();
                                qInfo("Outliner enter=%d move=%d drop=%d", enter.isAccepted(), move.isAccepted(), drop.isAccepted());
                                Check(drop.isAccepted() && window.IsSceneDirty() && find(key) && selected() == find(key)->GetEntityId() &&
                                    parent(selected()) == find(sourceKey)->GetEntityId(),
                                    "Outliner drop reparents a native child");
                                if (window.IsSceneDirty())
                                {
                                    replay(undo);
                                }
                                Check(!window.IsSceneDirty() && find(key) && find(ownerKey) &&
                                    selected() == find(dragSelected ? key : ownerKey)->GetEntityId() &&
                                    parent(find(key)->GetEntityId()) == find(ownerKey)->GetEntityId(),
                                    "one undo restores the dropped child and selection");
                                if (!choose(key))
                                {
                                    return;
                                }
                            }
                        }
                    }
                    {
                        ScopedUndoBatch batch("Reparent");
                        AZ::TransformBus::Event(selected(), &AZ::TransformBus::Events::SetParentRelative, find(sourceKey)->GetEntityId());
                    }
                    Check(window.IsSceneDirty() && parent(selected()) == find(sourceKey)->GetEntityId() &&
                        tm(selected()).GetTranslation().IsClose(expected), "reparent keeps local transform");
                    replay(undo);
                    Check(!window.IsSceneDirty() && find(ownerKey) && parent(selected()) == find(ownerKey)->GetEntityId(),
                        "undo reparent restores the original parent and selection");
                    replay(redo);
                    Check(find(sourceKey) && parent(selected()) == find(sourceKey)->GetEntityId(), "redo reparent");
                    replay(undo);
                    if (!choose(ownerKey))
                    {
                        return;
                    }
                    // Duplicate traverses the same serializer and paste path without
                    // overwriting the Windows user's system clipboard.
                    window.DuplicateSelection();
                    AZ::u64 copyKey = 0;
                    for (auto* entry : nodes())
                    {
                        if (entry->GetEntityId() == selected())
                        {
                            copyKey = entry->GetNodeHandle();
                        }
                    }
                    Check(copyKey && copyKey != ownerKey && nodes().size() == 7 && find(sourceKey) &&
                        parent(selected()) == find(sourceKey)->GetEntityId(), "new sibling subtree with distinct identities");
                    int children = 0;
                    for (auto* entry : nodes())
                    {
                        if (parent(entry->GetEntityId()) == selected())
                        {
                            ++children;
                            auto* flag = azrtti_cast<EnginePropertyBool*>(entry->FindProperty("Disabled"));
                            Check(entry->GetNodeHandle() != key && entry->GetEntity()->GetName() == "CEE child" && flag &&
                                flag->m_value && tm(entry->GetEntityId()).GetTranslation().IsClose(expected), "copied native values");
                        }
                    }
                    Check(children == 1, "exactly one child in copied subtree");
                    replay(undo);
                    Check(!window.IsSceneDirty() && nodes().size() == 5 && find(ownerKey) &&
                        selected() == find(ownerKey)->GetEntityId(), "undo copy restores original selection");
                    replay(redo);
                    Check(find(copyKey) && selected() == find(copyKey)->GetEntityId(), "redo copy preserves generated keys");
                    replay(undo);
                    auto* backend = AZ::Interface<IEngineBackend>::Get();
                    const auto before = backend->GetEntityMirror().CaptureScene();
                    AZStd::vector<AZ::u8> malformed{ '{', '}' };
                    Check(!backend->InvokeCustom("PasteNodes", { selected().ToString() }, malformed) &&
                        backend->GetEntityMirror().CaptureScene() == before, "invalid paste leaves native scene intact");
                    Check(window.SaveLevel(), "save restored subtree for a second process");
                }
                auto* child = find(data.value("child").toULongLong());
                auto* owner = find(data.value("parent").toULongLong());
                Check(nodes().size() == 5 && child && owner && parent(child->GetEntityId()) == owner->GetEntityId(),
                    "persistent keys and parent after save");
                if (child)
                {
                    auto* disabled = azrtti_cast<EnginePropertyBool*>(child->FindProperty("Disabled"));
                    Check(child->GetEntity()->GetName() == "CEE child" && disabled && disabled->m_value &&
                        tm(child->GetEntityId()).GetTranslation().IsClose(expected), "native name, disabled and local transform");
                }
                if (readBack && qEnvironmentVariableIntValue("CEE_MIXED_DPI") == 1)
                {
                    auto* inspector = window.GetPaneRegistry().Dock("InspectorDock");
                    auto* primary = QGuiApplication::primaryScreen();
                    Check(inspector && inspector->isInFloatingContainer() && inspector->window()->isVisible() &&
                        inspector->window()->screen() == primary && window.window()->screen() == primary,
                        "restart restores both recovered windows on primary");
                }
                if (!readBack && !window.IsSceneDirty())
                {
                    window.NewLevel();
                    Check(nodes().size() == 1 && !window.CanEditHistory(false) && !window.CanEditHistory(true),
                        "new Luban scene invalidates document history");

                    auto& mirror = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
                    const auto empty = mirror.CaptureScene();
                    if (nodes().size() == 1)
                    {
                        const bool dragHost = SystemInput::Enabled() && qEnvironmentVariableIntValue("CEE_MIXED_DPI") == 1;
                        if (dragHost)
                        {
                            SystemInput::Request(reinterpret_cast<HWND>(window.window()->winId()), "pause", 0, 0);
                        }
                        ViewportInput(window, nodes().front()->GetEntityId());
                        Check(mirror.CaptureScene() == empty, "mouse undo restores native scene");
                        if (qEnvironmentVariableIntValue("CEE_MIXED_DPI") == 1)
                        {
                            const auto screens = QGuiApplication::screens();
                            auto* host = window.window();
                            auto* inspector = window.GetPaneRegistry().Dock("InspectorDock");
                            auto* manager = inspector ? inspector->dockManager() : nullptr;
                            if (screens.size() < 2 || !manager || !inspector || screens[0]->devicePixelRatio() == screens[1]->devicePixelRatio())
                            {
                                Check(false, "mixed DPI requires two distinct displays");
                                return;
                            }
                            auto settle = []()
                            {
                                QEventLoop loop;
                                QTimer::singleShot(500, &loop, &QEventLoop::quit);
                                loop.exec();
                            };
                            host->showNormal();
                            if (dragHost)
                            {
                                settle();
                                host->setGeometry(QRect(screens[0]->availableGeometry().topLeft() + QPoint(40, 40), QSize(1602, 933)));
                                settle();
                                DragHost(host, screens[1]);
                            }
                            else
                            {
                                host->setGeometry(QRect(QPoint(), QSize(1500, 850)).translated(
                                    screens[1]->availableGeometry().center() - QPoint(750, 425)));
                            }
                            settle();
                            QApplication::setActiveWindow(host);
                            window.setFocus();
                            auto* viewport = window.findChild<EngineViewport*>();
                            auto* surface = viewport ? viewport->SurfaceWindow() : nullptr;
                            if (!surface)
                            {
                                Check(false, "second screen viewport");
                                return;
                            }
                            qInfo("Mixed DPI host %s actual DPR %.2f, surface %.2f",
                                qPrintable(host->screen()->name()), host->devicePixelRatioF(), surface->devicePixelRatio());
                            Check(host->screen() == screens[1] && surface->devicePixelRatio() == screens[1]->devicePixelRatio() &&
                                QApplication::focusWidget() == &window, "viewport and focus track the target screen");
                            ViewportInput(window, nodes().front()->GetEntityId());
                            Check(mirror.CaptureScene() == empty, "second screen picks and undoes snapped mouse drags");
                            if (dragHost)
                            {
                                DragHost(host, screens[0]);
                            }
                            inspector->setFloating();
                            settle();
                            auto* floating = inspector->window();
                            Check(floating != host && inspector->isInFloatingContainer(), "Inspector floats on second screen");
                            floating->setGeometry(QRect(screens[1]->availableGeometry().center() - QPoint(180, 160), QSize(360, 320)));
                            settle();
                            Check(floating->screen() == screens[1], "Inspector on secondary before simulated removal");
                            const auto primaryWork = screens[0]->availableGeometry();
                            PaneLayout::EnsureReachable(*manager, screens[1]);
                            settle();
                            for (auto* top : {host, floating})
                            {
                                const auto frame = top->frameGeometry();
                                const auto visible = frame.intersected(screens[0]->availableGeometry());
                                Check(top->screen() == screens[0] && visible.top() == frame.top() && visible.width() >= 48 &&
                                    visible.height() >= 24, "host and floating title reachable after simulated screen loss");
                            }
                            // A second recovery with only the right-hand buttons visible.
                            floating->move(primaryWork.left() + 64 - floating->frameGeometry().width(), primaryWork.center().y());
                            settle();
                            const auto strip = floating->frameGeometry().intersected(primaryWork);
                            qInfo("Inspector before recovery: %d pixels of the caption visible", strip.width());
                            Check(strip.width() >= 48 && strip.width() < 100, "reproduce clipped floating caption");
                            PaneLayout::EnsureReachable(*manager, screens[1]);
                            settle();
                            QApplication::setActiveWindow(host);
                            window.setFocus();
                            Check(surface->devicePixelRatio() == screens[0]->devicePixelRatio() && QApplication::focusWidget() == &window,
                                "focus and input mapping return to primary");
                            const auto frame = floating->frameGeometry();
                            Check(primaryWork.contains(frame.center()), "recovered floating content on remaining screen");
                            const auto surfaceHandle = reinterpret_cast<HWND>(surface->winId());
                            RECT client{};
                            const auto pixels = surface->size() * surface->devicePixelRatio();
                            Check(GetClientRect(surfaceHandle, &client) && qAbs(client.right - pixels.width()) <= 1 &&
                                qAbs(client.bottom - pixels.height()) <= 1, "recovered HWND matches the viewport physical extent");
                            qInfo("Recovered %s DPR %.2f surface %ldx%ld, float %d,%d %dx%d",
                                qPrintable(host->screen()->name()), surface->devicePixelRatio(), client.right, client.bottom,
                                frame.x(), frame.y(), frame.width(), frame.height());
                            ViewportInput(window, nodes().front()->GetEntityId());
                            Check(mirror.CaptureScene() == empty, "post-recovery picking, dragging and undo on primary");
                            Check(host->grab().save(QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("recovered.png")),
                                "capture recovered host");
                        }
                    }
                    if (nodes().empty())
                    {
                        return;
                    }
                    const auto deferredRoot = nodes().front()->GetEntityId();
                    MirrorRefreshProbe::Delay(window);
                    const auto deferred = window.CreateEngineEntity(deferredRoot);
                    const auto pending = mirror.CaptureScene();
                    Check(!deferred.IsValid() && pending != empty && window.HasPendingCreate() &&
                        window.IsSceneDirty() && !window.CanCreateEntity() && !window.CanEditHistory(false),
                        "native change stays dirty and blocks edits when refresh is delayed");
                    Check(!window.CreateEngineEntity(deferredRoot).IsValid() && mirror.CaptureScene() == pending,
                        "a pending creation cannot be submitted twice");
                    window.RetryPendingCreate();
                    Check(window.HasPendingCreate() && mirror.CaptureScene() == pending && window.IsSceneDirty(),
                        "failed synchronization preserves the original native edit");
                    MirrorRefreshProbe::Resume(window);
                    window.RetryPendingCreate();
                    Check(!window.HasPendingCreate() && nodes().size() == 2 && parent(selected()).IsValid() &&
                        window.IsSceneDirty() && window.CanCreateEntity() && mirror.CaptureScene() == pending,
                        "delayed child selected after successful retry without a duplicate");

                    // The scene changes out of band between recording and replay.
                    // A stale undo must not replace the actual scene with an old snapshot.
                    Check(window.CreateEngineEntity().IsValid() && window.CanEditHistory(false), "record a new edit after retry");
                    Check(mirror.RestoreScene(pending), "replace native scene outside history");
                    window.EditHistory(false);
                    Check(!window.CanEditHistory(false) && !window.CanEditHistory(true) &&
                        window.IsSceneDirty() && nodes().size() == 2 && mirror.CaptureScene() == pending, "reject stale native replay and clear unsafe history");

                    // Force a failure *after* native Load. The selected mirror still
                    // exists in the editor while the older product lacks its key.
                    auto& bridge = MirrorRefreshProbe::Bridge(window);
                    const auto added = window.CreateEngineEntity();
                    const auto addedKey = bridge.Key(added);
                    const auto complete = mirror.CaptureScene();
                    Check(addedKey && selected() == added && complete != pending, "partial replay fixture selects the new node");
                    Check(mirror.RestoreScene(pending), "simulate a missing native selection before a batch");
                    bridge.BeforeEdit("Unresolvable selection");
                    Check(mirror.RestoreScene(complete), "restore all nodes for the end of the batch");
                    bridge.CommitEdit(true);
                    Check(window.CanEditHistory(false), "partial replay fixture recorded");
                    // The user can change selection again before pressing Undo.
                    AZ::EntityId other;
                    for (auto* node : nodes())
                    {
                        if (node->GetEntityId() != added)
                        {
                            other = node->GetEntityId();
                            break;
                        }
                    }
                    const auto otherKey = bridge.Key(other);
                    ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities, EntityIdList{ other });
                    Check(otherKey && otherKey != addedKey && selected() == other, "selection changed after the batch");
                    window.EditHistory(false);
                    Check(!window.CanEditHistory(false) && !window.CanEditHistory(true) && window.IsSceneDirty() &&
                        nodes().size() == 3 && mirror.CaptureScene() == complete, "failed selection replay rolls back the native product");
                    Check(otherKey && selected().IsValid() && selected() != other && bridge.Key(selected()) == otherKey,
                        "failed selection replay restores selection by stable key");

                    // Load succeeds, selection cannot be resolved and the second
                    // native Load (rollback) fails. Only surviving keys are valid.
                    ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities, EntityIdList{ bridge.Resolve(*addedKey) });
                    Check(mirror.RestoreScene(pending), "prepare rollback rejection");
                    bridge.BeforeEdit("Reject rollback");
                    Check(mirror.RestoreScene(complete), "record full scene before rollback rejection");
                    bridge.CommitEdit(true);
                    ToolsApplicationRequestBus::Broadcast(&ToolsApplicationRequests::SetSelectedEntities, EntityIdList{ bridge.Resolve(*otherKey) });
                    LubanFaults::rejectRestoreOnCall = 2;
                    window.EditHistory(false);
                    Check(!LubanFaults::rejectRestoreOnCall && !window.CanEditHistory(false) && !window.CanEditHistory(true) &&
                        window.IsSceneDirty() && nodes().size() == 2 && mirror.CaptureScene() == pending &&
                        !bridge.Resolve(*addedKey).IsValid(), "rollback rejection rebuilds the actual scene and invalidates both stacks");
                    Check(bridge.Key(selected()) == otherKey, "rollback rejection retains the surviving selection");
                    Check(window.CreateEngineEntity().IsValid() && window.CanEditHistory(false), "edit again after failed rollback");
                    window.EditHistory(false);
                    Check(mirror.CaptureScene() == pending && window.IsSceneDirty() && window.CanEditHistory(true),
                        "retry undo uses the actual unsaved scene");
                }
            }

            void Rejection(EditorMainWindow& window)
            {
                Check(!window.IsSceneDirty(), "new scene starts clean");
                auto* create = AZ::Interface<ActionManagerInternalInterface>::Get()->GetAction("cee.action.entity.create");
                Check(create && !create->isEnabled(), "Null creation is disabled");
                auto& mirror = AZ::Interface<IEngineBackend>::Get()->GetEntityMirror();
                Check(mirror.OnEditorPropertyChanged(AZ::EntityId{}) == EditResult::Rejected &&
                    mirror.OnEditorTransformChanged(AZ::EntityId{}, AZ::Transform::CreateIdentity()) == EditResult::Rejected &&
                    mirror.DestroyObject(AZ::EntityId{}) == EditResult::Rejected, "Null rejects all native writes");
                const auto rejected = mirror.CreateObject(ObjectSpec{});
                Check(rejected.m_status == CreateStatus::Rejected && !rejected.m_entity.IsValid() && !rejected.m_error.empty(),
                    "Null backend supplies a rejection reason");
                for (bool dirty : { false, true })
                {
                    if (dirty)
                    {
                        window.MarkSceneDirty();
                    }
                    const auto title = window.windowTitle();
                    AZ::EntityId entity;
                    EditorRequests::Bus::BroadcastResult(entity, &EditorRequests::CreateNewEntity, AZ::EntityId{});
                    qInfo("Null create valid=%d dirty=%d -> %d", entity.IsValid(), dirty, window.IsSceneDirty());
                    Check(!entity.IsValid(), "Null rejects entity creation");
                    const AZ::EntityId missing(1234567);
                    EditorRequests::Bus::BroadcastResult(entity, &EditorRequests::CreateNewEntityAsChild, missing);
                    Check(!entity.IsValid(), "missing native parent rejected");
                    EditorRequests::Bus::BroadcastResult(entity, &EditorRequests::CreateNewEntityAtPosition,
                        AZ::Vector3::CreateAxisX(), missing);
                    Check(!entity.IsValid(), "missing positioned parent rejected");
                    window.DeleteSelection();
                    window.CutSelection();
                    window.DuplicateSelection();
                    Check(!window.HasPendingCreate(), "no retry after rejection");
                    Check(window.IsSceneDirty() == dirty && title == window.windowTitle(), "rejected creation preserves dirty and title");
                }
                window.ClearSceneDirty(); // Allow the external close even on the broken baseline.
            }

            int failures = 0;
        };
    }

    std::function<void()> PrepareEditorTests()
    {
        const QByteArray stage = qgetenv("CEE_SANDBOX_STAGE");
        const auto args = QCoreApplication::arguments();
        const auto work = qEnvironmentVariable("CEE_TEST_OUTPUT");
        const bool godotTest = (stage == "Godot" || stage == "GodotRead") && !work.isEmpty() &&
            args.contains(QStringLiteral("--engine=godot")) && args.contains(QStringLiteral("--project=") + work);
        const bool lubanTest = (stage == "Luban" || stage == "LubanRead" || stage == "Clipboard" ||
            stage == "Reparent" || stage == "Benchmark") && !work.isEmpty() &&
            args.contains(QStringLiteral("--engine=luban")) && args.contains(QStringLiteral("--project=") + work) &&
            args.contains(QStringLiteral("--scene=scene.lbp"));
        if ((!qEnvironmentVariableIsSet("CEE_RUN_DOCUMENT_TESTS") && stage.isEmpty()) ||
            (!args.contains(QStringLiteral("--engine=null")) && !lubanTest && !godotTest))
        {
            return {};
        }
        if (stage.isEmpty())
        {
            return []()
            {
                if (TestDocuments())
                {
                    qInfo("CEE document tests passed");
                }
            };
        }
        return [stage, events = std::make_shared<StartupEvents>(stage)]()
        {
            SandboxChecks checks;
            QWidget* main = nullptr;
            EditorRequests::Bus::BroadcastResult(main, &EditorRequests::GetMainWindow);
            auto* window = qobject_cast<EditorMainWindow*>(main);
            checks.Check(window && window->isVisible(), "visible EditorRequests::GetMainWindow");
            if (window)
            {
                qInfo("Qt %s, DPR %.2f, settings %s", qVersion(), window->devicePixelRatioF(), qPrintable(QSettings().fileName()));
                if (qgetenv("CEE_VISUAL_CASE") == "first" && (stage == "A2" || stage == "Godot" || stage == "GodotRead"))
                {
                    checks.NormalizeWindow(*window);
                }
                if (stage == "A1")
                {
                    checks.Check(TestPaths(*window), "A1 user, project and recovery paths");
                    window->ClearSceneDirty();
                }
                else if (stage == "A2")
                {
                    const auto output = QDir(qEnvironmentVariable("CEE_TEST_OUTPUT")).filePath("window.png");
                    checks.Check(window->window()->grab().save(output), "window screenshot");
                    qInfo("Screenshot %s", qPrintable(output));
                    checks.Resources(*window);
                    const bool observeRemoval = qEnvironmentVariableIntValue("CEE_OBSERVE_REMOVAL") == 1;
                    if (observeRemoval || SystemInput::Enabled())
                    {
                        checks.DockInput(*window, observeRemoval);
                    }
                    if (qEnvironmentVariableIsSet("CEE_VISUAL_CASE"))
                    {
                        checks.CaptureLayout(*window);
                    }
                }
                else if (stage == "A3") { checks.Picker(*window, *events); }
                else if (stage == "A4" && qEnvironmentVariableIsSet("CEE_LAYOUT_CASE")) { checks.Layout(*window, *events); }
                else if (stage == "A4") { checks.Panes(*window, *events); }
                else if (stage == "A5" && qEnvironmentVariableIsSet("CEE_HOTKEY_CASE")) { checks.HotKeySettings(*window); }
                else if (stage == "A5") { checks.Actions(*window); }
                else if (stage == "A6") { checks.Rejection(*window); }
                else if (stage == "Godot" || stage == "GodotRead")
                {
                    checks.Check(TestGodotMaterial(*window, stage == "GodotRead"), "native Godot material and preview");
                }
                else if (stage == "Benchmark")
                {
                    checks.MeasureLuban(*window);
                    window->ClearSceneDirty();
                }
                else if (stage == "Clipboard")
                {
                    checks.Clipboard(*window);
                    window->ClearSceneDirty();
                    QTimer::singleShot(1500, window->window(), &QWidget::close);
                }
                else if (stage == "Luban" || stage == "LubanRead" || stage == "Reparent")
                {
                    checks.Luban(*window, stage == "LubanRead");
                    window->ClearSceneDirty();
                }
                else { checks.Check(false, "unknown stage"); }
            }
            if (checks.failures == 0)
            {
                qInfo("CEE Sandbox %s passed", stage.constData());
            }
            qInfo("CEE Sandbox %s finished (%d failures)", stage.constData(), checks.failures);
        };
    }
}
