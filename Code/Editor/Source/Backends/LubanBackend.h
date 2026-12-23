/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#pragma once

#include <BackendAPI/IAssetSource.h>
#include <BackendAPI/IEngineBackend.h>
#include <BackendAPI/IEntityMirror.h>
#include <BackendAPI/IMaterialSource.h>
#include <AzCore/std/smart_ptr/unique_ptr.h>

namespace CrossEngineEditor
{
    class LubanBackend final
        : public IEngineBackend
        , private IEntityMirror
        , private IAssetSource
        , private IMaterialSource
    {
    public:
        AZ_RTTI(LubanBackend, "{C20AA119-9421-4027-A77C-9DF35E692401}", IEngineBackend);
        LubanBackend();
        ~LubanBackend() override;

        std::expected<void, BackendError> Initialize(const BackendInitParams& params) override;
        void Shutdown() override;
        void Tick(float deltaSeconds) override;
        bool InvokeCustom(const AZStd::string& command, const AZStd::vector<AZStd::string>& args,
            AZStd::vector<AZ::u8>& payload) override;
        ISceneRenderer& GetSceneRenderer() override;
        IEntityMirror& GetEntityMirror() override { return *this; }
        IAssetSource& GetAssetSource() override { return *this; }
        IMaterialSource& GetMaterialSource() override { return *this; }

    private:
        bool CanSyncWithoutSurface() const override { return true; }
        void SyncToEditor(AZStd::vector<AZ::Entity*>& out) override;
        void FinishSync() override;
        void EnumerateObjectTypes(AZStd::vector<ObjectTypeInfo>& out) override;
        EditResult OnEditorTransformChanged(AZ::EntityId id, const AZ::Transform& world) override;
        EditResult OnEditorChildOrderChanged(AZ::EntityId parent, const AZStd::vector<AZ::EntityId>& children) override;
        EditResult OnEditorPropertyChanged(AZ::EntityId id) override;
        CreateResult CreateObject(const ObjectSpec& spec) override;
        EditResult DestroyObject(AZ::EntityId id) override;
        const char* GetSceneFileFilter() const override { return "Luban scene (*.lbp)"; }
        bool OpenScene(const AZStd::string& path) override;
        bool SaveScene(const AZStd::string& path) override;
        Snapshot CaptureScene() override;
        bool RestoreScene(const Snapshot& snapshot) override;
        bool TryRefreshTransforms() override;
        bool CanRenameObject() const override { return true; }
        const char* GetRecoveryExtension() const override { return "lbp"; }
        bool RaycastScene(const AZ::Vector3&, const AZ::Vector3&, AZ::Vector3&, AZ::Vector3&) const override { return false; }

        void EnumerateRoot(AZStd::vector<AssetEntryInfo>& out) override;
        void EnumerateChildren(const AssetEntryInfo& parent, AZStd::vector<AssetEntryInfo>& out) override;

        // No shader importer or preview session yet. Never advertise a synthetic material.
        void EnumerateMaterialTypes(AZStd::vector<MaterialTypeInfo>&) override {}
        MaterialHandle CreateMaterial(AZStd::string_view) override { return 0; }
        MaterialHandle LoadMaterial(AZStd::string_view) override { return 0; }
        void DestroyMaterial(MaterialHandle) override {}
        bool GetMaterialState(MaterialHandle, MaterialTypeDesc&, MaterialPropertyValueMap&) override { return false; }
        SetResult SetPropertyValue(MaterialHandle, AZStd::string_view, const MaterialPropertyValue&) override { return SetResult::Failed; }
        bool SaveMaterial(MaterialHandle, AZStd::string_view) override { return false; }
        void SetPreviewMaterial(MaterialHandle) override {}

        struct State;
        AZStd::unique_ptr<State> m_state;
    };
}
