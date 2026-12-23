/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Application/CeeAssetBrowserService.h>
#include <BackendAPI/IAssetSource.h>

#include <AzCore/Module/Environment.h>
#include <AzCore/StringFunc/StringFunc.h>
#include <AzCore/Utils/Utils.h>
#include <AzCore/std/containers/unordered_map.h>
#include <AzCore/std/smart_ptr/make_shared.h>
#include <AzQtComponents/Components/StyledBusyLabel.h>
#include <AzToolsFramework/AssetBrowser/AssetBrowserModel.h>
#include <AzToolsFramework/AssetBrowser/AssetPicker/AssetPickerDialog.h>
#include <AzToolsFramework/AssetBrowser/AssetSelectionModel.h>
#include <AzToolsFramework/AssetBrowser/Entries/AssetBrowserEntryCache.h>
#include <AzToolsFramework/AssetBrowser/Entries/RootAssetBrowserEntry.h>
#include <AzToolsFramework/AssetBrowser/Entries/FolderAssetBrowserEntry.h>
#include <AzToolsFramework/AssetBrowser/Entries/SourceAssetBrowserEntry.h>
#include <AzToolsFramework/AssetBrowser/Favorites/AssetBrowserFavoritesManager.h>
#include <QTimer>
#include <QLineEdit>

namespace CrossEngineEditor
{
    //! Root entry of the CEE asset tree. The official RootAssetBrowserEntry rebases
    //! its children onto its own path in UpdateChildPaths (DB/scan-folder semantics);
    //! CEE entries carry absolute paths set through SetFullPath, so that rebase is
    //! disabled here (rbfx_migration.md §2.2).
    class CeeRootEntry : public AzToolsFramework::AssetBrowser::RootAssetBrowserEntry
    {
    public:
        AZ_RTTI(CeeRootEntry, "{A9B7F5E8-1C2D-4E6F-8A9B-3D4E5F6A7B8C}", AzToolsFramework::AssetBrowser::RootAssetBrowserEntry);
        AZ_CLASS_ALLOCATOR(CeeRootEntry, AZ::SystemAllocator);

        CeeRootEntry();

        //! AddChild is protected on AssetBrowserEntry; expose it for the tree builder.
        //! Subclassing is the official workaround for the friend-gating (rbfx_migration.md §2.2).
        void AddEntry(AzToolsFramework::AssetBrowser::AssetBrowserEntry* child) { AddChild(child); }
        void Clear() { RemoveChildren(); }

    protected:
        void UpdateChildPaths(AzToolsFramework::AssetBrowser::AssetBrowserEntry* child) const override;
    };

    //! Folder entry of the CEE asset tree (name/children settable by the builder).
    class CeeFolderEntry : public AzToolsFramework::AssetBrowser::FolderAssetBrowserEntry
    {
    public:
        AZ_RTTI(CeeFolderEntry, "{B8C6E4D7-2B3C-5D7E-9A8C-4E5F6A7B8C9D}", AzToolsFramework::AssetBrowser::FolderAssetBrowserEntry);
        AZ_CLASS_ALLOCATOR(CeeFolderEntry, AZ::SystemAllocator);

        explicit CeeFolderEntry(const AssetEntryInfo& info);

        void AddEntry(AzToolsFramework::AssetBrowser::AssetBrowserEntry* child) { AddChild(child); }
    };

    //! Source (file) entry of the CEE asset tree. GetExtension()/GetFileName() work
    //! because they derive from the full path (SourceAssetBrowserEntry.cpp), unlike
    //! the private m_extension member the official DB flow fills.
    class CeeSourceEntry : public AzToolsFramework::AssetBrowser::SourceAssetBrowserEntry
    {
    public:
        AZ_RTTI(CeeSourceEntry, "{C7D5F3E6-3A4B-6C8D-8B9D-5F6A7B8C9D0E}", AzToolsFramework::AssetBrowser::SourceAssetBrowserEntry);
        AZ_CLASS_ALLOCATOR(CeeSourceEntry, AZ::SystemAllocator);

        explicit CeeSourceEntry(const AssetEntryInfo& info);
    };

    //! Answers AssetBrowserInteractionNotificationBus::GetSourceFileDetails with the
    //! engine's stock per-extension icons. This is the official icon extension point
    //! consumed by AssetBrowserViewUtils::GetThumbnail / the TreeView EntryDelegate;
    //! no ThumbnailerService is required (rbfx_migration.md §2.3).
    class CeeAssetBrowserIconProvider
        : public AzToolsFramework::AssetBrowser::AssetBrowserInteractionNotificationBus::Handler
    {
    public:
        //! Answer before the default (empty) handlers.
        AZ::s32 GetPriority() const override { return 1; }

        AzToolsFramework::AssetBrowser::SourceFileDetails GetSourceFileDetails(const char* fullSourceFileName) override;
    };

    namespace
    {
        constexpr const char* IconDir = "/Assets/Editor/Icons/AssetBrowser/";
        constexpr const char* FolderIcon = "Folder_80.svg";
        constexpr const char* DefaultIcon = "Default_16.svg";

        //! Absolute path of one of the engine's stock AssetBrowser icons. The tree
        //! delegate accepts absolute paths unchanged (AssetBrowserViewUtils.cpp
        //! findIconPath), so no Qt resource or asset-system resolution is involved.
        AZStd::string IconPath(const char* iconFile)
        {
            AZStd::string result(AZ::Utils::GetEnginePath().c_str());
            result += IconDir;
            result += iconFile;
            return result;
        }

        //! rbfx-facing extension table. scene/material/prefab/terrain are XML on
        //! disk; .mdl is rbfx's compiled model format.
        const char* IconFileForExtension(const AZStd::string& extension)
        {
            static const AZStd::unordered_map<AZStd::string, const char*> kIconByExtension = {
                { "xml", "XML_80.svg" },      { "scene", "XML_80.svg" },    { "material", "XML_80.svg" },
                { "prefab", "XML_80.svg" },   { "terrain", "XML_80.svg" },
                { "png", "PNG_80.svg" },      { "jpg", "PNG_80.svg" },      { "jpeg", "PNG_80.svg" },
                { "bmp", "PNG_80.svg" },      { "tga", "PNG_80.svg" },      { "dds", "PNG_80.svg" },
                { "ktx", "PNG_80.svg" },
                { "fbx", "FBX_80.svg" },      { "gltf", "FBX_80.svg" },     { "glb", "FBX_80.svg" },
                { "mdl", "FBX_80.svg" },      { "blend", "FBX_80.svg" },
                { "wav", "WAV_80.svg" },      { "ogg", "WAV_80.svg" },      { "mp3", "WAV_80.svg" },
                { "flac", "WAV_80.svg" },
                { "json", "JSON_80.svg" },
                { "lua", "Lua_80.svg" },      { "as", "Lua_80.svg" },
                { "hlsl", "Shader_80.svg" },  { "glsl", "Shader_80.svg" },  { "vert", "Shader_80.svg" },
                { "frag", "Shader_80.svg" },  { "comp", "Shader_80.svg" },  { "spirv", "Shader_80.svg" },
                { "ttf", "Font_80.svg" },     { "otf", "Font_80.svg" },
                { "txt", "TXT_80.svg" },      { "md", "TXT_80.svg" },       { "log", "TXT_80.svg" },
                { "cpp", "CPP_80.svg" },      { "h", "CPP_80.svg" },        { "hpp", "CPP_80.svg" },
                { "c", "CPP_80.svg" },        { "inl", "CPP_80.svg" },
                { "py", "PY_80.svg" },
            };

            const auto it = kIconByExtension.find(extension);
            return it != kIconByExtension.end() ? it->second : DefaultIcon;
        }
    } // namespace

    // ------------------------------------------------------------- CeeRootEntry

    CeeRootEntry::CeeRootEntry()
    {
        m_name = "Assets";
        m_displayName = QStringLiteral("Assets");
    }

    void CeeRootEntry::UpdateChildPaths(AssetBrowserEntry* /*child*/) const
    {
        // Deliberately no-op: RootAssetBrowserEntry rebases children onto the root's
        // own path (official DB/scan-folder flow); the CEE builder sets each entry's
        // absolute path through SetFullPath. The thumbnail keys the official chain
        // would refresh are unused by the v1 TreeView render path (icons resolve in
        // AssetBrowserViewUtils::GetThumbnail).
    }

    // ------------------------------------------------------------- entry construction

    CeeFolderEntry::CeeFolderEntry(const AssetEntryInfo& info)
    {
        m_name = info.m_displayName;
        m_displayName = QString::fromUtf8(info.m_displayName.c_str());
        m_visiblePath = m_relativePath = m_name;
        m_displayPath = QStringLiteral("."); // Folder entries rebase nested paths when adding their children.
        m_diskSize = 0;
        SetFullPath(AZ::IO::Path(info.m_path.c_str()));
    }

    CeeSourceEntry::CeeSourceEntry(const AssetEntryInfo& info)
    {
        m_name = info.m_displayName;
        m_displayName = QString::fromUtf8(info.m_displayName.c_str());
        m_visiblePath = m_relativePath = m_name;
        m_displayPath = QStringLiteral("."); // Folder entries rebase nested paths when adding their children.
        m_diskSize = 0;
        SetFullPath(AZ::IO::Path(info.m_path.c_str()));
    }

    // ------------------------------------------------------------- icon provider

    AzToolsFramework::AssetBrowser::SourceFileDetails CeeAssetBrowserIconProvider::GetSourceFileDetails(
        const char* fullSourceFileName)
    {
        // The tree root has no path; give it the folder icon.
        if (fullSourceFileName == nullptr || fullSourceFileName[0] == '\0')
        {
            const AZStd::string iconPath = IconPath(FolderIcon);
            return AzToolsFramework::AssetBrowser::SourceFileDetails(iconPath.c_str());
        }

        AZStd::string extension;
        if (!AZ::StringFunc::Path::GetExtension(fullSourceFileName, extension, false))
        {
            const AZStd::string iconPath = IconPath(DefaultIcon);
            return AzToolsFramework::AssetBrowser::SourceFileDetails(iconPath.c_str());
        }
        for (char& c : extension)
        {
            if (c >= 'A' && c <= 'Z')
            {
                c += 'a' - 'A';
            }
        }

        const AZStd::string iconPath = IconPath(IconFileForExtension(extension));
        return AzToolsFramework::AssetBrowser::SourceFileDetails(iconPath.c_str());
    }

    namespace
    {
        // Populate the two file lookups consumed by SelectFileAtPath and
        // LoadFavorites. IDs are local to one reset and never used as product IDs.
        template<class Parent>
        void PopulateAssets(Parent& parent, IAssetSource& source, const AssetEntryInfo* folder,
            AzToolsFramework::AssetBrowser::EntryCache& cache)
        {
            AZStd::vector<AssetEntryInfo> entries;
            if (folder)
            {
                source.EnumerateChildren(*folder, entries);
            }
            else
            {
                source.EnumerateRoot(entries);
            }
            for (const auto& info : entries)
            {
                auto* directory = info.m_isFolder ? aznew CeeFolderEntry(info) : nullptr;
                AzToolsFramework::AssetBrowser::AssetBrowserEntry* entry = directory;
                if (!entry)
                {
                    entry = aznew CeeSourceEntry(info);
                }
                parent.AddEntry(entry);
                const auto path = AZ::IO::PathView(entry->GetFullPath()).LexicallyNormal().String();
                const auto id = static_cast<AZ::s64>(cache.m_fileIdMap.size()) + 1;
                cache.m_absolutePathToFileId.emplace(path, id);
                cache.m_fileIdMap.emplace(id, entry);
                if (directory)
                {
                    PopulateAssets(*directory, source, &info, cache);
                }
            }
        }
    }

    CeeAssetBrowserService::CeeAssetBrowserService(IAssetSource& source)
        : m_source(source)
        , m_icons(AZStd::make_unique<CeeAssetBrowserIconProvider>())
        , m_busy(AZStd::make_unique<AzQtComponents::StyledBusyLabel>())
        , m_model(AZStd::make_unique<AzToolsFramework::AssetBrowser::AssetBrowserModel>(nullptr))
        , m_root(AZStd::make_shared<CeeRootEntry>())
    {
        m_busy->SetIsBusy(true);
        m_icons->BusConnect();
        m_model->SetRootEntry(m_root);
        m_model->EnableTickBus();
        BusConnect();
        Refresh();
    }

    CeeAssetBrowserService::~CeeAssetBrowserService()
    {
        using namespace AzToolsFramework::AssetBrowser;
        BusDisconnect();
        m_icons->BusDisconnect();
        (*AssetBrowserFavoritesManager::g_globalInstance)->ClearFavorites();
        m_model->DisableTickBus();
        m_model.reset();
        m_root.reset();
        AssetBrowserFavoritesManager::DestroyInstance();
        EntryCache::DestroyInstance();
    }

    AzToolsFramework::AssetBrowser::AssetBrowserModel* CeeAssetBrowserService::GetAssetBrowserModel()
    {
        return m_model.get();
    }

    bool CeeAssetBrowserService::AreEntriesReady()
    {
        return m_ready;
    }

    AzQtComponents::StyledBusyLabel* CeeAssetBrowserService::GetStyledBusyLabel()
    {
        return m_busy.get();
    }

    void CeeAssetBrowserService::PickAssets(AzToolsFramework::AssetBrowser::AssetSelectionModel& selection, QWidget* parent)
    {
        selection.GetResults().clear();
        if (!m_ready || m_refreshing)
        {
            return;
        }
        ++m_pickerDepth;
        {
            AzToolsFramework::AssetBrowser::AssetPickerDialog picker(selection, parent);
            // Preserve the selection model's preselection while making the
            // first keystroke filter the picker, as in the Sandbox dialog.
            if (auto* search = picker.findChild<QLineEdit*>("textSearch"))
            {
                // Qt 6 paints the stylesheet border before the AzQtComponents
                // focus fill. Keep the picker at the Sandbox 18 px height.
                search->setStyleSheet(QStringLiteral(
                    "QLineEdit#textSearch { border: 1px solid transparent; border-radius: 2px; }"
                    "QLineEdit#textSearch:focus { background-color: #ffffff; color: #333333; }"));
                // The window decoration is installed during show. Its focus
                // chain can displace a request made before exec().
                QTimer::singleShot(0, search, [search] { search->setFocus(Qt::OtherFocusReason); });
            }
            if (picker.exec() != QDialog::Accepted)
            {
                selection.GetResults().clear();
            }
        }
        --m_pickerDepth;
        QueueRefresh();
    }

    void CeeAssetBrowserService::SourceFileSaved(const AZStd::string& path)
    {
        // A new source can come from any document entry point. Defer the
        // model reset until the calling action and any picker have returned.
        const auto* cache = AzToolsFramework::AssetBrowser::EntryCache::GetInstance();
        if (!path.empty() && !cache->m_absolutePathToFileId.contains(AZ::IO::PathView(path).LexicallyNormal().String()))
        {
            m_refreshPending = true;
            QueueRefresh();
        }
    }

    void CeeAssetBrowserService::QueueRefresh()
    {
        // Selection results are borrowed entry pointers. Give the synchronous
        // caller a chance to consume them after the last modal dialog returns.
        if (m_refreshPending && !m_refreshPosted && !m_pickerDepth && !m_refreshing)
        {
            m_refreshPosted = true;
            QTimer::singleShot(0, m_model.get(), [this]()
            {
                m_refreshPosted = false;
                if (m_refreshPending)
                {
                    Refresh();
                }
            });
        }
    }

    void CeeAssetBrowserService::Refresh()
    {
        using namespace AzToolsFramework::AssetBrowser;
        if (m_pickerDepth || m_refreshing)
        {
            m_refreshPending = true;
            return;
        }
        m_refreshing = true;
        m_refreshPending = false;
        // The framework root creates process-wide entry and favorites caches.
        // Reset its children in place, inside the model's notification pair.
        auto* favorites = *AssetBrowserFavoritesManager::g_globalInstance;
        auto* cache = EntryCache::GetInstance();
        m_model->BeginReset();
        favorites->ClearFavorites();
        m_root->Clear();
        cache->Clear();
        PopulateAssets(*m_root, m_source, nullptr, *cache);
        m_model->EndReset();
        if (m_ready)
        {
            favorites->LoadFavorites();
        }
        else
        {
            m_ready = true;
            AssetBrowserComponentNotificationBus::Broadcast(&AssetBrowserComponentNotifications::OnAssetBrowserComponentReady);
        }
        m_refreshing = false;
        QueueRefresh();
    }
}
