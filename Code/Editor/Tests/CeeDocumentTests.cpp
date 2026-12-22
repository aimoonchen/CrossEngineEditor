// SPDX-License-Identifier: Apache-2.0 OR MIT
#include <Application/CrossEngineEditorApplication.h>
#include <Application/PrefabLevelIO.h>
#include <AzCore/Debug/TraceMessageBus.h>
#include <AzCore/Utils/Utils.h>
#include <QFile>
#include <Window/EditorMainWindow.h>
#include <MaterialEditor/CeeMaterialToolbar.h>
#include <QCloseEvent>
#include <BackendAPI/IEngineBackend.h>
#include <BackendAPI/IMaterialSource.h>
#include <MaterialEditor/CeeMaterialDocument.h>
#include <MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentSystemRequestBus.h>
#include <MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentNotificationBus.h>
#include <QDir>
#include <QAbstractButton>
#include <QApplication>
#include <QMessageBox>
#include <QTemporaryDir>
#include <QTimer>

namespace CrossEngineEditor
{
    namespace
    {
        using namespace AtomToolsFramework;

        // Only intercept the expected write failure for the deliberately blocked destination.
        struct ExpectedFailure final : AZ::Debug::TraceMessageBus::Handler
        {
            bool OnPreError(const char* window, const char*, int, const char*, const char* message) override
            {
                if (AZStd::string_view(window) == "AtomToolsDocumentSystem" &&
                    AZStd::string_view(message).find("b.json") != AZStd::string_view::npos)
                {
                    ++count;
                    return true;
                }
                return false;
            }
            int count = 0;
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
            QTemporaryDir dir(QCoreApplication::applicationDirPath() + QStringLiteral("/cee-docs-XXXXXX"));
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
                    if (box->standardButtons().testFlag(QMessageBox::Save) && !answers.isEmpty())
                    {
                        box->button(answers.takeFirst())->click();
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
            auto* toolbar = window->findChild<CeeMaterialToolbar*>();
            CEE_CHECK(toolbar && toolbar->CurrentDocumentId() == b);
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
            const auto reopened = docs->OpenDocument(pathA);
            CEE_CHECK(!reopened.IsNull() && events.opened == 3);
            auto* loaded = static_cast<CeeMaterialDocument*>(AtomToolsDocumentRequestBus::FindFirstHandler(reopened));
            CEE_CHECK(loaded && loaded->GetCurrentValues().at("metallic") == MaterialPropertyValue(0.75f));
            CEE_CHECK(docs->CloseDocument(reopened));
            return true;
        }

#undef CEE_CHECK

        void ScheduleDocumentTests()
        {
            if (qEnvironmentVariableIsSet("CEE_RUN_DOCUMENT_TESTS"))
            {
                QTimer::singleShot(1000, []()
                {
                    if (QCoreApplication::arguments().contains(QStringLiteral("--engine=null")) && TestDocuments())
                    {
                        qInfo("CEE document tests passed");
                    }
                });
            }
        }
        Q_COREAPP_STARTUP_FUNCTION(ScheduleDocumentTests)
    }
}
