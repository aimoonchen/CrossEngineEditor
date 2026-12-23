/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <BackendAPI/EngineSession.h>
#include <Application/CrossEngineEditorApplication.h>
#include <Application/PrefabLevelIO.h>
#include <Application/EditorPaths.h>
#include <Application/CeeAssetBrowserService.h>
#include <BackendAPI/IEntityMirror.h>
#include <Application/EntityMirrorBridge.h>
#include <AzCore/Component/TransformBus.h>
#include <Framework/EngineNodeComponent.h>
#include <Backends/NullBackend.h>
#if defined(CEE_HAVE_LUBAN)
#include <Backends/LubanBackend.h>
#endif
#if defined(CEE_HAVE_DILIGENT)
#include <Backends/DiligentBackend.h>
#endif
#if defined(CEE_HAVE_RBFX)
#include <Backends/RbfxBackend.h>
#endif
#if defined(CEE_HAVE_GODOT)
#include <Backends/GodotBackend.h>
#endif
#if defined(CEE_HAVE_FILAMENT)
#include <Backends/FilamentBackend.h>
#endif
#include <BackendAPI/IEngineBackend.h>
#include <BackendAPI/IMaterialSource.h>
#include <BackendAPI/IViewportTick.h>
#include <Viewport/CrossEngineViewportSelection.h>
#include <Window/EditorMainWindow.h>

#include <AzCore/Component/Entity.h>
#include <AzCore/Interface/Interface.h>
#include <AzCore/RTTI/AttributeReader.h>
#include <AzCore/Utils/Utils.h>
#include <AzCore/Serialization/EditContext.h>
#include <AzCore/IO/Path/Path.h>
#include <AzCore/Settings/SettingsRegistry.h>
#include <AzCore/Settings/SettingsRegistryMergeUtils.h>

#include <AzToolsFramework/ActionManager/ActionManagerSystemComponent.h>
#include <AzToolsFramework/ActionManager/Action/ActionManagerInterface.h>
#include <AzToolsFramework/Editor/ActionManagerIdentifiers/EditorContextIdentifiers.h>
#include <Window/CeePreferences.h>
#include <AzToolsFramework/Entity/EditorEntityContextBus.h>
#include <AzToolsFramework/Entity/PrefabEditorEntityOwnershipInterface.h>
#include <AzToolsFramework/Prefab/PrefabFocusPublicInterface.h>
#include <AzToolsFramework/Viewport/ViewportMessages.h>
#include <AzToolsFramework/ViewportSelection/EditorInteractionSystemViewportSelectionRequestBus.h>

#include <Window/CeeActionsHandler.h>
#include <MaterialEditor/CeeMaterialDocument.h>
#include <MaterialEditor/CeeMaterialPreviewPanel.h>

// Vendor: AtomToolsFramework Core types for material editor stack
#include "MaterialEditor/Vendor/AtomToolsFramework/Document/AtomToolsDocumentSystem.h"
#include "MaterialEditor/Vendor/AtomToolsFramework/Inspector/InspectorWidget.h"
#include "MaterialEditor/Vendor/AtomToolsFramework/Inspector/PropertyWidgets/PropertyStringBrowseEditCtrl.h"

#include <AzCore/std/smart_ptr/unique_ptr.h>
#include <AzCore/std/string/conversions.h>

#include <AzQtComponents/Components/GlobalEventFilter.h>
#include <AzQtComponents/Components/StyleManager.h>
#include <AzQtComponents/Components/WindowDecorationWrapper.h>

AZ_PUSH_DISABLE_WARNING(4251 4800, "-Wunknown-warning-option")
#include <QIcon>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QTimer>
AZ_POP_DISABLE_WARNING

#include <chrono>

#include <Profiling/CrossEngineProfiler.h>

namespace CrossEngineEditor
{
    namespace
    {
        AZStd::string ReadArgValue(const QStringList& args, const char* key)
        {
            const QString option = QString::fromUtf8(key);
            for (qsizetype i = 1; i < args.size(); ++i)
            {
                if (args[i].startsWith(option + QLatin1Char('=')))
                {
                    return args[i].mid(option.size() + 1).toUtf8().constData();
                }
                if (args[i] == option && i + 1 < args.size() && !args[i + 1].startsWith(QStringLiteral("--")))
                {
                    return args[i + 1].toUtf8().constData();
                }
            }
            return {};
        }
    } // namespace

    CrossEngineEditorApplication::CrossEngineEditorApplication(int* argc, char*** argv)
        : AzQtComponents::AzQtApplication(*argc, *argv)
        , AzToolsFramework::ToolsApplication(argc, argv)
    {
        setOrganizationName(QStringLiteral("CrossEngineEditor"));
        setApplicationName(QStringLiteral("CrossEngineEditor"));
        setWindowIcon(QIcon(QStringLiteral(":/Application/res/o3de_editor.ico")));

        AZ::SettingsRegistryMergeUtils::MergeSettingsToRegistry_AddBuildSystemTargetSpecialization(
            *AZ::SettingsRegistry::Get(), GetCurrentConfigurationName());

        installEventFilter(new AzQtComponents::GlobalEventFilter(this));

        AZ::IO::FixedMaxPath engineRootPath;
        if (auto* settingsRegistry = AZ::SettingsRegistry::Get())
        {
            settingsRegistry->Get(engineRootPath.Native(), AZ::SettingsRegistryMergeUtils::FilePathKey_EngineRootFolder);
        }
        m_styleManager = AZStd::make_unique<AzQtComponents::StyleManager>(this);
        m_styleManager->initialize(this, engineRootPath);
    }

    CrossEngineEditorApplication::~CrossEngineEditorApplication()
    {
        if (AzToolsFramework::EditorRequests::Bus::Handler::BusIsConnected())
        {
            AzToolsFramework::EditorRequests::Bus::Handler::BusDisconnect();
        }
        if (AzToolsFramework::EditorWindowRequestBus::Handler::BusIsConnected())
        {
            AzToolsFramework::EditorWindowRequestBus::Handler::BusDisconnect();
        }
        m_styleManager.reset();
    }

    const char* CrossEngineEditorApplication::GetCurrentConfigurationName() const
    {
        return "CrossEngineEditor";
    }

    void CrossEngineEditorApplication::Reflect(AZ::ReflectContext* context)
    {
        ToolsApplication::Reflect(context);
        // Reflect AtomToolsFramework.Core types (DynamicProperty, InspectorWidget, etc.)
        // that the material editor stack needs. These are vendored copies in MaterialEditor/Vendor/.
        AtomToolsFramework::AtomToolsDocument::Reflect(context);
        AtomToolsFramework::AtomToolsDocumentSystem::Reflect(context);
        AtomToolsFramework::DynamicProperty::Reflect(context);
        AtomToolsFramework::DynamicPropertyGroup::Reflect(context);
        AtomToolsFramework::InspectorWidget::Reflect(context);

        // EngineNodeComponent is NOT reflected here: RegisterComponentDescriptor (in StartCommon)
        // reflects it through the descriptor's own entry point. Reflecting it here as well would be
        // a second, independent reflection entry for the same types, so EngineProperty et al. would
        // be registered twice and SerializeContext asserts on the duplicated Uuid.
        // CeePreferences is a plain reflected value type (no descriptor), so it registers here -
        // the Preferences dialog's ReflectedPropertyEditor resolves it through the serialize
        // context (editor_polish.md P2 / D9).
        CeePreferences::Reflect(context);
    }

    void CrossEngineEditorApplication::CreateReflectionManager()
    {
        ToolsApplication::CreateReflectionManager();
        // EditContext drives the reflection-based Inspector (Plan §B4, Unity SerializedObject equivalent).
        GetSerializeContext()->CreateEditContext();
    }

    void CrossEngineEditorApplication::StartCommon(AZ::Entity* systemEntity)
    {
        ToolsApplication::StartCommon(systemEntity);

        // Register the mirror component descriptor so it can be added to mirror entities and
        // shown in the Inspector (Plan §B4). The descriptor drives reflection (its
        // Reflect() runs via the standard descriptor path, not a manual call).
        RegisterComponentDescriptor(EngineNodeComponent::CreateDescriptor());

        // Intercept general editor requests (required-component creation, asset browsing,
        // main-window parenting) before any entity/level is created.
        AzToolsFramework::EditorRequests::Bus::Handler::BusConnect();

        // Publish exactly one successfully initialized backend, before creating any panes.
        m_backend = CreateBackendFromCommandLine();
        if (!m_backend)
        {
            return;
        }
        if (!EngineSession::Select(m_backendName.c_str()))
        {
            m_backend.reset();
            return;
        }
        const QStringList startupArgs = arguments();
        BackendInitParams initParams;
        initParams.m_projectPath = ReadArgValue(startupArgs, "--project");
        initParams.m_scenePath = ReadArgValue(startupArgs, "--scene");
        if (initParams.m_projectPath.empty() &&
            (startupArgs.contains("--project") || startupArgs.contains("--project=")))
        {
            qCritical("An explicit --project requires a directory.");
            m_backend.reset();
            EngineSession::Finish();
            return;
        }
        if (auto result = m_backend->Initialize(initParams); !result)
        {
            qCritical("Cannot initialize engine '%s' (error %d).", m_backendName.c_str(), static_cast<int>(result.error()));
            m_backend->Shutdown();
            m_backend.reset();
            EngineSession::Finish();
            return;
        }
        if (AzToolsFramework::AssetBrowser::AssetBrowserComponentRequestBus::HasHandlers())
        {
            qCritical("Another asset browser provider is already registered.");
            m_backend->Shutdown();
            m_backend.reset();
            EngineSession::Finish();
            return;
        }
        AZ::Interface<IEngineBackend>::Register(m_backend.get());
        EditorPaths::SetWorkingProject(QString::fromUtf8(initParams.m_projectPath.c_str()), QString::fromUtf8(m_backendName.c_str()));
        qInfo("CrossEngineEditor engine=%s", m_backendName.c_str());

        // Bridge editor edits back to the engine object model and pull engine objects in
        // (Plan §B4 / A6 C6). Connects to the standard transform/property buses.
        m_mirrorBridge = AZStd::make_unique<EntityMirrorBridge>();

        // Register the action contexts BEFORE the main window and its child widgets are constructed.
        // Framework controls (EntityPropertyEditor, AssetBrowserTreeView, ConsoleTextEdit) self-assign
        // to their context in their constructors (AssignWidgetToActionContextHelper), which requires
        // the context to already exist (HotKeyManager.cpp:41-47: watcher lookup fails silently
        // otherwise). The full CeeActionsHandler registration (including AssignWidgetToActionContext
        // for the main window) still runs later via TriggerRegistrationNotifications.
        {
            auto* actionManager = AZ::Interface<AzToolsFramework::ActionManagerInterface>::Get();
            if (actionManager)
            {
                for (const AZStd::string_view contextId :
                     { EditorIdentifiers::MainWindowActionContextIdentifier,
                       EditorIdentifiers::EditorAssetBrowserActionContextIdentifier,
                       EditorIdentifiers::EditorConsoleActionContextIdentifier,
                       EditorIdentifiers::EditorEntityPropertyEditorActionContextIdentifier })
                {
                    AzToolsFramework::ActionContextProperties contextProperties;
                    contextProperties.m_name = "Cross-Engine Editor";
                    actionManager->RegisterActionContext(AZStd::string(contextId), contextProperties);
                }
            }
        }

        m_assetBrowser = AZStd::make_unique<CeeAssetBrowserService>(m_backend->GetAssetSource());
        m_mainWindow = new EditorMainWindow(m_mirrorBridge.get());

        // Wrap the main window like the native O3DE editor does (CryEdit.cpp:1537-1543). Without
        // the wrapper the window keeps the native Windows title bar: its light-theme color clashes
        // with the dark editor UI, and hovering the native maximize button opens the Win11 Snap
        // Layouts flyout. The wrapper draws the themed AzQtComponents title bar (with its own
        // min/max/close buttons) over the native one, and keeps native dragging and Aero Snap via
        // its WM_NCHITTEST handler. setGuest() reparents the guest, so the wrapper owns it.
#ifdef Q_OS_MACOS
        m_mainWindowWrapper = AZStd::make_unique<AzQtComponents::WindowDecorationWrapper>(
            AzQtComponents::WindowDecorationWrapper::OptionDisabled);
#else
        m_mainWindowWrapper = AZStd::make_unique<AzQtComponents::WindowDecorationWrapper>(
            AzQtComponents::WindowDecorationWrapper::OptionAutoTitleBarButtons);
#endif
        m_mainWindowWrapper->setGuest(m_mainWindow);
        m_mainWindow->setWindowIcon(windowIcon());
        m_mainWindowWrapper->setWindowIcon(windowIcon());
        // Same search order as CryEdit. A deployed host has no source tree.
        const AZ::IO::FixedMaxPath root(AZ::Utils::GetEnginePath());
        AzQtComponents::StyleManager::addSearchPaths(QStringLiteral("style"),
            QDir(QString::fromUtf8(root.c_str())).filePath(QStringLiteral("Code/Editor/Style")),
            QStringLiteral(":/Assets/Editor/Style"), root);
        if (!AzQtComponents::StyleManager::setStyleSheet(m_mainWindow, QStringLiteral("style:Editor.qss")))
        {
            qWarning("Cannot load the Sandbox main window style.");
        }
        QFile shellRules(QStringLiteral(":/CrossEngineEditor/CeeMainWindow.qss"));
        if (shellRules.open(QFile::ReadOnly))
        {
            m_mainWindow->setStyleSheet(m_mainWindow->styleSheet() + QString::fromUtf8(shellRules.readAll()));
        }
        AzToolsFramework::EditorWindowRequestBus::Handler::BusConnect();

        m_mainWindow->InitializeViewport(*m_assetBrowser);

        // Install our viewport interaction handler. Unlike the engine default
        // (EditorDefaultSelection + EditorTransformComponentSelection), this keeps entity
        // picking but replaces the transform gizmos with our self-drawn themed gizmos (route B,
        // Plan §B7). Selecting an entity now produces our gizmos, not the engine's. The startup
        // style comes from the persisted preferences (P2), defaulting to Blender.
        AzToolsFramework::EditorInteractionSystemViewportSelectionRequestBus::Event(
            AzToolsFramework::GetEntityContextId(),
            &AzToolsFramework::EditorInteractionSystemViewportSelectionRequestBus::Events::SetHandler,
            [defaultStyle = m_mainWindow->GetPreferences().m_defaultGizmoStyle](
                const AzToolsFramework::EditorVisibleEntityDataCacheInterface* entityDataCache,
                AzToolsFramework::ViewportEditorModeTrackerInterface* viewportEditorModeTracker)
            {
                return AZStd::make_unique<CrossEngineViewportSelection>(
                    entityDataCache, viewportEditorModeTracker,
                    defaultStyle == CeePreferences::GizmoStylePreference::Unreal ? GizmoStyle::Unreal
                                                                                : GizmoStyle::Blender);
            });

        if (!CreateNewLevel())
        {
            qCritical("Could not initialize the editor root prefab.");
        }
        if (m_backend->GetEntityMirror().CanSyncWithoutSurface())
        {
            m_mirrorBridge->SyncFromEngine();
            m_engineSynced = true;
        }

        m_mainWindow->InitializePanels();
        // Status bar + title scene name (editor_polish.md P1-17 / P2): project path comes from
        // the command line; the backend name is the one the factory actually resolved (the raw
        // --backend value may be empty or name an uncompiled backend - the factory is the
        // single source of truth for what is running).
        {
            const AZStd::string projectPath = ReadArgValue(arguments(), "--project");
            m_mainWindow->SetStatusInfo(
                QString::fromUtf8(projectPath.c_str()), QString::fromUtf8(m_backendName.c_str()));

            m_mainWindow->SetSceneDocument(QString::fromUtf8(initParams.m_scenePath.c_str()));
        }

        // ActionManager bootstrap (editor_polish.md P0-4): create the registration handler and
        // fire the one-shot registration broadcast, positioned like the native editor's
        // CryEdit.cpp:1669-1676 - main window built, layout restored, before show(). Framework
        // components with registered handlers (e.g. GlobalPaintBrushSettingsSystemComponent)
        // activate here too. Later components (material panel etc.) register directly through
        // the ActionManager interfaces and never need a second trigger (A7).
        m_actionsHandler = AZStd::make_unique<CeeActionsHandler>(m_mainWindow);
        AzToolsFramework::EditorEventsBus::Broadcast(&AzToolsFramework::EditorEvents::NotifyMainWindowInitialized, m_mainWindow);
        AzToolsFramework::ActionManagerSystemComponent::TriggerRegistrationNotifications();

        // Material document system bootstrap (material_migration.md §6.3).
        // Create the document system and register the material document type.
        // This is positioned after backend registration so GetMaterialSource() is available.
        m_materialDocumentSystem = AZStd::make_unique<AtomToolsFramework::AtomToolsDocumentSystem>(k_ceeMaterialToolId);
        {
            auto typeInfo = CeeMaterialDocument::BuildDocumentTypeInfo();
            m_materialDocumentSystem->RegisterDocumentType(typeInfo);
        }

        // Register the StringFilePath property handler for texture file browsing (S5).
        AtomToolsFramework::RegisterStringBrowseEditHandler();
        m_mainWindow->InitializeMaterialPanels();

        m_mainWindow->show();
    }

    void CrossEngineEditorApplication::Destroy()
    {
        // Tear down the UI first: the viewport holds a raw pointer into the backend's
        // scene renderer, so the window must die before the backend is released.
        if (AzToolsFramework::EditorRequests::Bus::Handler::BusIsConnected())
        {
            AzToolsFramework::EditorRequests::Bus::Handler::BusDisconnect();
        }
        if (AzToolsFramework::EditorWindowRequestBus::Handler::BusIsConnected())
        {
            AzToolsFramework::EditorWindowRequestBus::Handler::BusDisconnect();
        }
        // The actions handler points at the main window and its registered actions parent
        // their QActions to ActionManager-owned storage - drop it before the window dies.
        // Order matters: ActionManagerSystemComponent::Destroy() runs during
        // ToolsApplication::Destroy() and tears down the action/menu managers; the handler's
        // dtor disconnects from buses those managers own, so it must die first.
        m_actionsHandler.reset();

        // Material document system: close all documents before tearing down.
        if (m_materialDocumentSystem)
        {
            m_materialDocumentSystem->CloseAllDocuments();
        }

        // Reset the wrapper, not the guest: the wrapper deletes the guest.
        m_mainWindowWrapper.reset();
        m_mainWindow = nullptr;
        m_materialDocumentSystem.reset();
        m_assetBrowser.reset();

        // The bridge holds bus connections keyed off the entity context; drop it before
        // the backend it forwards to is unregistered.
        m_mirrorBridge.reset();

        if (m_backend)
        {
            AZ::Interface<IEngineBackend>::Unregister(m_backend.get());
            m_backend->Shutdown();
            m_backend.reset();
            EngineSession::Finish();
        }
        ToolsApplication::Destroy();
    }

    QWidget* CrossEngineEditorApplication::GetAppMainWindow()
    {
        // Return the guest, not the wrapper - the native editor does the same
        // (SandboxIntegrationManager::GetAppMainWindow returns MainWindow::instance()).
        return m_mainWindow;
    }

    QWidget* CrossEngineEditorApplication::GetMainWindow()
    {
        return m_mainWindow;
    }

    void CrossEngineEditorApplication::RegisterViewPane(const char* name, const char* category,
        const AzToolsFramework::ViewPaneOptions& options, const WidgetCreationFunc& factory)
    {
        if (m_mainWindow && name && factory)
        {
            m_mainWindow->GetPaneRegistry().RegisterExtension(QString::fromUtf8(name), QString::fromUtf8(category), options, factory);
        }
    }

    void CrossEngineEditorApplication::RegisterCustomViewPane(
        const char* name, const char* category, const AzToolsFramework::ViewPaneOptions& options)
    {
        if (name)
        {
            RegisterViewPane(name, category, options, [key = AZStd::string(name)](QWidget*) -> QWidget*
            {
                AZ::u64 id = 0;
                AzToolsFramework::ViewPaneCallbackBus::EventResult(id, key, &AzToolsFramework::ViewPaneCallbacks::CreateViewPaneWidget);
                return id ? QWidget::find(static_cast<WId>(id)) : nullptr;
            });
        }
    }

    void CrossEngineEditorApplication::UnregisterViewPane(const char* name)
    {
        if (m_mainWindow)
        {
            m_mainWindow->GetPaneRegistry().Unregister(QString::fromUtf8(name));
        }
    }

    QWidget* CrossEngineEditorApplication::GetViewPaneWidget(const char* name)
    {
        return m_mainWindow ? m_mainWindow->DockContent(QString::fromUtf8(name)) : nullptr;
    }

    void CrossEngineEditorApplication::OpenViewPane(const char* name)
    {
        if (m_mainWindow)
        {
            m_mainWindow->OpenViewPane(QString::fromUtf8(name));
        }
    }

    void CrossEngineEditorApplication::CloseViewPane(const char* name)
    {
        if (m_mainWindow)
        {
            m_mainWindow->GetPaneRegistry().Close(QString::fromUtf8(name));
        }
    }

    QDockWidget* CrossEngineEditorApplication::InstanceViewPane(const char* name)
    {
        qWarning("InstanceViewPane(%s) requires QDockWidget. Use ViewPaneRegistry::Open with an ADS instance key.", name);
        return nullptr;
    }

    AZStd::unique_ptr<IEngineBackend> CrossEngineEditorApplication::CreateBackendFromCommandLine()
    {
        const auto args = arguments();
        const char* key = nullptr;
        for (const QString& arg : args)
        {
            const QString name = arg.section(QLatin1Char('='), 0, 0);
            if (name == QStringLiteral("--engine") || name == QStringLiteral("--backend"))
            {
                if (key)
                {
                    qCritical("Specify exactly one --engine or --backend option.");
                    return {};
                }
                key = name == QStringLiteral("--engine") ? "--engine" : "--backend";
            }
        }
        AZStd::string choice = key ? ReadArgValue(args, key) : AZStd::string{};
        if (key && choice.empty())
        {
            qCritical("Missing engine name for %s.", key);
            return {};
        }
        AZStd::to_lower(choice.begin(), choice.end());
        if (choice == "filement")
        {
            choice = "filament";
        }
#if defined(CEE_HAVE_LUBAN)
        if (choice == "luban")
        {
            m_backendName = "luban";
            return AZStd::make_unique<LubanBackend>();
        }
#endif

#if defined(CEE_HAVE_RBFX)
        if (choice == "rbfx")
        {
            m_backendName = "rbfx";
            return AZStd::make_unique<RbfxBackend>();
        }
#endif
#if defined(CEE_HAVE_GODOT)
        if (choice == "godot")
        {
            m_backendName = "godot";
            return AZStd::make_unique<GodotBackend>();
        }
#endif
#if defined(CEE_HAVE_FILAMENT)
        if (choice == "filament")
        {
            m_backendName = "filament";
            return AZStd::make_unique<FilamentBackend>();
        }
#endif
#if defined(CEE_HAVE_DILIGENT)
        if (choice == "diligent" || choice.empty())
        {
            // Diligent is the default "no-engine" demo backend when nothing is requested.
            m_backendName = "diligent";
            return AZStd::make_unique<DiligentBackend>();
        }
#endif
        if (!choice.empty() && choice != "null")
        {
            qCritical("Unknown or unavailable engine '%s' in this build.", choice.c_str());
            return {};
        }
        m_backendName = "null";
        return AZStd::make_unique<NullBackend>();
    }

    void CrossEngineEditorApplication::CreateEditorRepresentation(AZ::Entity* entity)
    {
        if (!entity)
        {
            return;
        }
        AzToolsFramework::EditorEntityContextRequestBus::Broadcast(
            &AzToolsFramework::EditorEntityContextRequests::AddRequiredComponents, *entity);
    }

    void CrossEngineEditorApplication::BrowseForAssets(AzToolsFramework::AssetBrowser::AssetSelectionModel& selection)
    {
        if (m_assetBrowser)
        {
            m_assetBrowser->PickAssets(selection, m_mainWindow);
        }
    }

    // ------------------------------------------------------- EditorRequests (P0-3 / A4)

    bool CrossEngineEditorApplication::IsLevelDocumentOpen()
    {
        // CEE always has the level container open (CreateNewLevel at startup); the Outliner
        // gates its whole context menu on this answer (EntityOutlinerWidget.cpp:582-586).
        return true;
    }

    AzFramework::EntityContextId CrossEngineEditorApplication::GetEntityContextId()
    {
        return AzToolsFramework::GetEntityContextId();
    }

    AZ::EntityId CrossEngineEditorApplication::CreateNewEntity(AZ::EntityId parentId)
    {
        return CreateNewEntityAtPosition(AZ::Vector3::CreateZero(), parentId);
    }

    AZ::EntityId CrossEngineEditorApplication::CreateNewEntityAsChild(AZ::EntityId parentId)
    {
        if (!parentId.IsValid())
        {
            return AZ::EntityId{};
        }
        const auto child = CreateNewEntity(parentId);
        if (child.IsValid())
        {
            AZ::EntityId currentParent;
            AZ::TransformBus::EventResult(currentParent, child, &AZ::TransformBus::Events::GetParentId);
            AzToolsFramework::ToolsApplicationNotificationBus::Broadcast(
                &AzToolsFramework::ToolsApplicationEvents::EntityCreatedAsChild, child, currentParent);
        }
        return child;
    }

    AZ::EntityId CrossEngineEditorApplication::CreateNewEntityAtPosition(const AZ::Vector3& position, AZ::EntityId parentId)
    {
        // Like SandboxIntegration, positions with an explicit parent are already local.
        return m_mainWindow ? m_mainWindow->CreateEngineEntity(parentId, position) : AZ::EntityId{};
    }

    void CrossEngineEditorApplication::CloneSelection(bool& handled)
    {
        // The Outliner's "Duplicate" (DoDuplicateSelection) routes here inside a
        // ScopedUndoBatch; the backend duplicate path is the same one the Edit menu drives.
        if (m_mainWindow)
        {
            m_mainWindow->DuplicateSelection();
            handled = true;
        }
    }

    void CrossEngineEditorApplication::DeleteSelectedEntities([[maybe_unused]] bool includeDescendants)
    {
        // Engine-side removal already cascades to node subtrees, so includeDescendants needs no
        // separate path; the post-delete re-mirror clears any orphaned editor entities.
        if (m_mainWindow)
        {
            m_mainWindow->DeleteSelection();
        }
    }

    namespace
    {
        AZStd::string EditorIcon(const char* name)
        {
            const QDir assets(QCoreApplication::applicationDirPath() + QStringLiteral("/Assets/Editor"));
            const QString path = assets.absoluteFilePath(QString::fromUtf8(name));
            if (QFileInfo(path).isFile())
            {
                return path.toUtf8().constData();
            }
            const QString generic = assets.filePath(QStringLiteral("Icons/Components/Component_Placeholder.svg"));
            return QFileInfo(generic).isFile() ? AZStd::string(generic.toUtf8().constData()) : AZStd::string(":/Entity/entity.svg");
        }
    }

    AZStd::string CrossEngineEditorApplication::GetDefaultEntityIcon()
    {
        return EditorIcon("Icons/Components/Viewport/Transform.svg");
    }

    AZStd::string CrossEngineEditorApplication::GetDefaultComponentEditorIcon()
    {
        return EditorIcon("Icons/Components/Component_Placeholder.svg");
    }

    AZStd::string CrossEngineEditorApplication::GetComponentEditorIcon(
        const AZ::Uuid& componentType, const AZ::Component* component)
    {
        return GetComponentIconPath(componentType, AZ::Edit::Attributes::Icon, component);
    }

    AZStd::string CrossEngineEditorApplication::GetComponentTypeEditorIcon(const AZ::Uuid& componentType)
    {
        return GetComponentEditorIcon(componentType, nullptr);
    }

    // Adapted from O3DE SandboxIntegrationManager. CEE has editor source
    // assets and Qt resources, without an Asset Processor product catalog.
    AZStd::string CrossEngineEditorApplication::GetComponentIconPath(
        const AZ::Uuid& componentType, AZ::Crc32 componentIconAttrib, const AZ::Component* component)
    {
        const auto* data = GetSerializeContext()->FindClassData(componentType);
        if (!data || !data->m_editData)
        {
            return {};
        }
        const auto* editor = data->m_editData->FindElementData(AZ::Edit::ClassElements::EditorData);
        if (!editor)
        {
            return GetDefaultComponentEditorIcon();
        }
        const auto* hidden = azdynamic_cast<const AZ::Edit::AttributeData<bool>*>(
            editor->FindAttribute(AZ::Edit::Attributes::HideIcon));
        if (hidden && hidden->Get(nullptr))
        {
            return {};
        }
        if (componentIconAttrib != AZ::Edit::Attributes::Icon && componentIconAttrib != AZ::Edit::Attributes::ViewportIcon)
        {
            return GetDefaultComponentEditorIcon();
        }
        AZStd::string path;
        if (const auto* icon = azdynamic_cast<const AZ::Edit::AttributeData<const char*>*>(editor->FindAttribute(componentIconAttrib)))
        {
            if (const char* value = icon->Get(component))
            {
                path = value;
            }
        }
        if (component)
        {
            if (auto* attribute = editor->FindAttribute(AZ::Edit::Attributes::DynamicIconOverride))
            {
                AZStd::string value;
                AZ::AttributeReader reader(const_cast<AZ::Component*>(component), attribute);
                if (reader.Read<AZStd::string>(value) && !value.empty())
                {
                    path = AZStd::move(value);
                }
            }
        }
        if (!path.empty())
        {
            return EditorIcon(path.c_str());
        }
        return GetDefaultComponentEditorIcon();
    }

    void CrossEngineEditorApplication::GoToSelectedEntitiesInViewports()
    {
        // "Focus on selection": EntityIdQLabel (Inspector entity links) and the Outliner menu
        // route here. The main window frames the shared editor viewport camera.
        if (m_mainWindow)
        {
            m_mainWindow->FocusSelection();
        }
    }

    bool CrossEngineEditorApplication::CanGoToSelectedEntitiesInViewports()
    {
        // Direct call, not the bus: this application IS the ToolsApplication (and thus the
        // selection holder), and forming the member pointer through our own private-inheriting
        // base chain is ill-formed (C2247). Unqualified lookup finds the public override.
        return AreAnyEntitiesSelected();
    }

    void CrossEngineEditorApplication::OpenPinnedInspector(const AzToolsFramework::EntityIdSet& entities)
    {
        // The Inspector's pin button (EntityPropertyEditor.cpp:605) asks the host app for a
        // second, locked grid. Implementation lives in the main window (P0-3 / A3).
        if (m_mainWindow)
        {
            m_mainWindow->OpenPinnedInspector(entities);
        }
    }

    void CrossEngineEditorApplication::ClosePinnedInspector(AzToolsFramework::EntityPropertyEditor* editor)
    {
        if (m_mainWindow)
        {
            m_mainWindow->ClosePinnedInspector(editor);
        }
    }

    bool CrossEngineEditorApplication::CreateNewLevel()
    {
        using namespace AzToolsFramework;

        auto* ownership = AZ::Interface<PrefabEditorEntityOwnershipInterface>::Get();
        if (!ownership)
        {
            AZ_Warning("CrossEngineEditor", false, "PrefabEditorEntityOwnershipInterface unavailable; cannot create level.");
            return false;
        }

        // Ownership::Initialize already creates a placeholder with a valid template ID.
        // Only the first call should promote that placeholder into an editor level.
        if (m_emptyLevel.empty())
        {
            ownership->CreateNewLevelPrefab("NewLevel.prefab", "");
            if (!PrefabLevelIO::Snapshot(m_emptyLevel))
            {
                return false;
            }
        }
        else
        {
            const auto result = PrefabLevelIO::Load(m_emptyLevel, "NewLevel.prefab");
            if (result != PrefabLevelIO::LoadResult::Loaded)
            {
                if (result == PrefabLevelIO::LoadResult::RestoreFailed && m_mainWindow)
                {
                    m_mainWindow->MarkSceneDirty();
                    qCritical("New level failed and the previous prefab could not be restored.");
                }
                return false;
            }
        }

        Prefab::InstanceOptionalReference rootInstance = ownership->GetRootPrefabInstance();
        if (!rootInstance.has_value())
        {
            AZ_Warning("CrossEngineEditor", false, "Root prefab instance was not created.");
            return false;
        }

        Prefab::EntityOptionalReference rootContainer = rootInstance->get().GetContainerEntity();
        if (!rootContainer.has_value())
        {
            return false;
        }
        if (rootContainer->get().GetState() == AZ::Entity::State::Constructed)
        {
            rootContainer->get().Init();
        }

        if (auto* prefabFocus = AZ::Interface<Prefab::PrefabFocusPublicInterface>::Get())
        {
            prefabFocus->FocusOnOwningPrefab(rootContainer->get().GetId());
        }
        return true;
    }

    void CrossEngineEditorApplication::RunMainLoop()
    {
        if (!m_backend)
        {
            return;
        }
        QTimer::singleShot(0, this, [this]() { OnIdle(); });
        exec();
    }

    void CrossEngineEditorApplication::OnIdle()
    {
        CEE_PROFILE_FUNCTION();
        if (WasExitMainLoopRequested())
        {
            quit();
            return;
        }

        using Clock = std::chrono::steady_clock;
        const Clock::time_point now = Clock::now();

        // NOTE: OS message pumping is intentionally NOT done here. This is a Qt-hosted editor, so OS
        // input (incl. WM_MOUSEMOVE) is drained by Qt's own dispatcher below - matching the native
        // O3DE editor, which does zero PeekMessage/DispatchMessage in OnIdle. A former hand-written
        // Win32 pump here double-pumped the queue and spun hundreds of moves/frame during orbit; the
        // real per-move fix is EditorViewportWidget::ApplyPendingMouseMove (Progress.md fix13).
        {
            CEE_PROFILE_SCOPE("Idle::TickSystem");
            TickSystem();
        }
        {
            CEE_PROFILE_SCOPE("Idle::Tick");
            Tick();
        }

        // Single main loop (Unreal/Godot/rbfx all render as one step of one loop, presenting once per
        // frame). The idle loop spins fast (~1 ms) to keep O3DE SystemTick / Qt input responsive; the
        // render frame is gated to ~60 fps by this SINGLE throttle - the sole cadence (not redundant
        // with vsync: Godot presents on this thread with vsync OFF, Progress.md fix11/fix12). Order matters:
        // TickRender FIRST (camera + overlay; rbfx presents in EndOverlayFrame), THEN backend->Tick
        // (Godot's iteration() presents with the just-submitted overlay). One present per backend/frame.
        constexpr float k_frameIntervalSeconds = 1.0f / 60.0f;
        const float sinceLastFrame = std::chrono::duration<float>(now - m_lastBackendTickTime).count();
        if (sinceLastFrame >= k_frameIntervalSeconds)
        {
            m_lastBackendTickTime = now;
            EngineSession::BeginFrame();

            if (auto* viewportTick = AZ::Interface<IViewportTick>::Get())
            {
                viewportTick->TickRender(sinceLastFrame);
            }

            if (auto* backend = AZ::Interface<IEngineBackend>::Get())
            {
                backend->Tick(sinceLastFrame);

                // One-shot engine->editor pull. The backend builds its scene lazily on first surface
                // expose (OnSurfaceCreated), so we can only mirror its nodes into the Outliner once
                // the surface is ready. Do it exactly once.
                if (!m_engineSynced && m_mirrorBridge && backend->GetSceneRenderer().IsSurfaceReady())
                {
                    m_mirrorBridge->SyncFromEngine();
                    m_engineSynced = true;
                }

                // Material preview readback (material_migration.md §6.4.4).
                // Called after backend->Tick() so the preview frame is ready.
                // Throttled to 10-15 Hz by the dock preview panel's dirty flag + timestamp.
                auto* previewDock = m_mainWindow ? m_mainWindow->FindMaterialPreviewPanel() : nullptr;
                if (previewDock && previewDock->IsDirty() && previewDock->isVisible())
                {
                    using sys_clock = AZStd::chrono::system_clock;
                    const auto previewNowMs = AZStd::chrono::duration_cast<AZStd::chrono::milliseconds>(
                        sys_clock::now().time_since_epoch()).count();
                    constexpr decltype(previewNowMs) k_previewIntervalMs = 100; // ~10 Hz
                    if (previewNowMs - previewDock->LastAcquireTime() >= k_previewIntervalMs)
                    {
                        AZStd::vector<AZ::u8> pixels;
                        IMaterialSource& matSrc = backend->GetMaterialSource();
                        PreviewResult result = matSrc.AcquirePreviewImage(512, 512, pixels);
                        previewDock->SetLastAcquireTime(previewNowMs);
                        if (result == PreviewResult::Updated)
                        {
                            previewDock->SetImageData(512, 512, pixels);
                        }
                        else if (result == PreviewResult::Unsupported)
                        {
                            previewDock->ClearDirty();
                        }
                        else if (result == PreviewResult::Unchanged)
                        {
                            // Preview frame not ready yet; keep dirty for next poll.
                        }
                    }
                }
            }

            // Frame boundary for Tracy sits on the throttle gate: one FrameMark == one real
            // present frame (~60 fps), not the ~1 kHz idle pump, so per-frame zones group under a
            // stable frame and FPS/spike patterns are readable (fixes the old ~1000 "fps" artifact).
            CEE_PROFILE_FRAME();
        }

        // Idle at a lower rate when the window is not active to free CPU/GPU.
        const int intervalMs = (applicationState() & Qt::ApplicationActive) ? 1 : 100;
        QTimer::singleShot(intervalMs, this, &CrossEngineEditorApplication::OnIdle);
    }
} // namespace CrossEngineEditor
