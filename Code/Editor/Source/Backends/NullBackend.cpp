/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <BackendAPI/BackendFactory.h>
#include <Backends/NullBackend.h>

#include <AzCore/std/algorithm.h>
#include <QDir>
#include <QFileInfo>

namespace CrossEngineEditor
{
    AZStd::unique_ptr<IEngineBackend> CreateNullBackend()
    {
        return AZStd::make_unique<NullBackend>();
    }

    std::expected<void, BackendError> NullBackend::Initialize(const BackendInitParams& params)
    {
        m_assetSource.m_projectRoot.clear();
        if (!params.m_projectPath.empty())
        {
            const QFileInfo project(QString::fromUtf8(params.m_projectPath.c_str()));
            const QString root = project.canonicalFilePath();
            if (!project.isDir() || !project.isReadable() || root.isEmpty())
            {
                qCritical("Invalid Null project directory: %s", qPrintable(project.filePath()));
                return std::unexpected(BackendError::InvalidProject);
            }
            m_assetSource.m_projectRoot = root;
        }
        return {};
    }

    void NullBackend::Shutdown()
    {
        m_assetSource.m_projectRoot.clear();
    }

    void NullBackend::Tick(float /*deltaSeconds*/)
    {
    }

    // --- NullSceneRenderer ---
    //
    // The Null backend has no engine scene and no RHI/swapchain. It is the fall-back used
    // only when the Diligent backend is not compiled in. It never reports a ready surface,
    // so the viewport controller skips all present/overlay work - the editor still runs its
    // camera/picking/manipulator logic against the camera state.

    void NullBackend::NullSceneRenderer::OnSurfaceCreated(void* /*nativeWindowHandle*/, uint32_t width, uint32_t height)
    {
        m_width = AZStd::max(1u, width);
        m_height = AZStd::max(1u, height);
    }

    void NullBackend::NullSceneRenderer::OnSurfaceResized(uint32_t width, uint32_t height)
    {
        m_width = AZStd::max(1u, width);
        m_height = AZStd::max(1u, height);
    }

    void NullBackend::NullSceneRenderer::OnSurfaceAboutToBeDestroyed()
    {
    }

    void NullBackend::NullSceneRenderer::BeginOverlayFrame(
        const AZ::Matrix4x4& /*worldToView*/, const AZ::Matrix4x4& /*viewToClip*/)
    {
    }

    void NullBackend::NullSceneRenderer::SubmitLines(AZStd::span<const DebugVertex> /*vertices*/)
    {
    }

    void NullBackend::NullSceneRenderer::SubmitTriangles(AZStd::span<const DebugVertex> /*vertices*/)
    {
    }

    void NullBackend::NullSceneRenderer::SetDepthTest(bool /*enabled*/)
    {
    }

    void NullBackend::NullSceneRenderer::EndOverlayFrame()
    {
    }

    // --- NullEntityMirror ---

    void NullBackend::NullEntityMirror::SyncToEditor(AZStd::vector<AZ::Entity*>& /*outEntities*/)
    {
    }

    void NullBackend::NullEntityMirror::EnumerateObjectTypes(AZStd::vector<ObjectTypeInfo>& /*out*/)
    {
    }

    EditResult NullBackend::NullEntityMirror::OnEditorTransformChanged(AZ::EntityId, const AZ::Transform&)
    {
        return EditResult::Rejected;
    }

    EditResult NullBackend::NullEntityMirror::OnEditorPropertyChanged(AZ::EntityId)
    {
        return EditResult::Rejected;
    }

    CreateResult NullBackend::NullEntityMirror::CreateObject(const ObjectSpec&)
    {
        return CreateResult::Reject("The Null backend has no native scene.");
    }

    EditResult NullBackend::NullEntityMirror::DestroyObject(AZ::EntityId)
    {
        return EditResult::Rejected;
    }

    // --- Migration batch 1 stubs (rbfx-first; Null backend has no engine scene to operate on) ---

    bool NullBackend::NullEntityMirror::RaycastScene(
        const AZ::Vector3& /*rayOrigin*/,
        const AZ::Vector3& /*rayDirection*/,
        AZ::Vector3& /*outHitPoint*/,
        AZ::Vector3& /*outHitNormal*/) const
    {
        return false;
    }

    // --- NullAssetSource ---
    //
    // Only an explicit project supplies assets. The framework's ProjectPath
    // points at the deployment and is never a fallback for browsing.

    namespace
    {
        void EnumerateFolder(const QString& path, AZStd::vector<AssetEntryInfo>& out)
        {
            const QDir folder(path);
            const auto entries = folder.entryInfoList(
                QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
            for (const auto& item : entries)
            {
                if (!item.isJunction() && !item.isSymbolicLink())
                {
                    out.push_back({ item.absoluteFilePath().toUtf8().constData(), item.fileName().toUtf8().constData(), item.isDir() });
                }
            }
        }
    } // namespace

    void NullBackend::NullAssetSource::EnumerateRoot(AZStd::vector<AssetEntryInfo>& out)
    {
        if (!m_projectRoot.isEmpty())
        {
            EnumerateFolder(m_projectRoot, out);
        }
    }

    void NullBackend::NullAssetSource::EnumerateChildren(const AssetEntryInfo& parent, AZStd::vector<AssetEntryInfo>& out)
    {
        if (!parent.m_isFolder || m_projectRoot.isEmpty() || parent.m_path.empty())
        {
            return;
        }
        const QFileInfo folder(QString::fromUtf8(parent.m_path.c_str()));
        const QString path = folder.canonicalFilePath();
        const QString relative = QDir(m_projectRoot).relativeFilePath(path);
        if (!path.isEmpty() && folder.isDir() && !folder.isSymbolicLink() && !folder.isJunction() &&
            QDir::isRelativePath(relative) && relative != "." && relative != ".." && !relative.startsWith("../"))
        {
            EnumerateFolder(path, out);
        }
    }
} // namespace CrossEngineEditor
