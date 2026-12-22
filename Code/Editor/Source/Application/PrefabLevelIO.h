/*
 * Copyright (c) Cross-Engine Editor Project.
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */
#pragma once

#include <AzCore/Interface/Interface.h>
#include <AzCore/IO/GenericStreams.h>
#include <AzToolsFramework/Entity/PrefabEditorEntityOwnershipInterface.h>
#include <AzToolsFramework/Prefab/Instance/Instance.h>
#include <AzToolsFramework/Prefab/PrefabLoaderInterface.h>
#include <AzToolsFramework/Prefab/PrefabSystemComponentInterface.h>
#include <AzToolsFramework/Prefab/Template/Template.h>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

namespace CrossEngineEditor::PrefabLevelIO
{
    namespace Prefab = AzToolsFramework::Prefab;
    using Ownership = AzToolsFramework::PrefabEditorEntityOwnershipInterface;

    inline bool Snapshot(AZStd::string& bytes)
    {
        auto* owner = AZ::Interface<Ownership>::Get();
        auto* loader = AZ::Interface<Prefab::PrefabLoaderInterface>::Get();
        return owner && loader && owner->GetRootPrefabTemplateId() != Prefab::InvalidTemplateId &&
            loader->SaveTemplateToString(owner->GetRootPrefabTemplateId(), bytes) && !bytes.empty();
    }

    inline bool WriteSnapshot(const QString& path, const AZStd::string& bytes)
    {
        QSaveFile file(path);
        const auto size = static_cast<qint64>(bytes.size());
        return file.open(QIODevice::WriteOnly) && file.write(bytes.data(), size) == size && file.commit();
    }

    inline bool SaveCopy(const QString& path)
    {
        AZStd::string bytes;
        return Snapshot(bytes) && WriteSnapshot(path, bytes);
    }

    inline bool Save(const QString& path)
    {
        auto* owner = AZ::Interface<Ownership>::Get();
        auto* loader = AZ::Interface<Prefab::PrefabLoaderInterface>::Get();
        auto* system = AZ::Interface<Prefab::PrefabSystemComponentInterface>::Get();
        AZStd::string bytes;
        if (!owner || !loader || !system || !Snapshot(bytes))
        {
            return false;
        }
        auto root = owner->GetRootPrefabInstance();
        const auto id = owner->GetRootPrefabTemplateId();
        const auto relative = loader->GenerateRelativePath(path.toUtf8().constData());
        const auto existing = system->GetTemplateIdFromFilePath(relative);
        if (!root || relative.empty() || !relative.IsRelative() || (existing != Prefab::InvalidTemplateId && existing != id))
        {
            return false;
        }

        // Ownership::SaveToStream changes the live path before the first write.
        if (!WriteSnapshot(path, bytes))
        {
            return false;
        }
        system->UpdateTemplateFilePath(id, relative);
        root->get().SetTemplateSourcePath(relative);
        system->SetTemplateDirtyFlag(id, false);
        return true;
    }

    enum class LoadResult { Loaded, Rejected, RestoreFailed };

    inline LoadResult Load(AZStd::string_view bytes, AZStd::string_view path)
    {
        auto* owner = AZ::Interface<Ownership>::Get();
        auto* loader = AZ::Interface<Prefab::PrefabLoaderInterface>::Get();
        auto* system = AZ::Interface<Prefab::PrefabSystemComponentInterface>::Get();
        if (!owner || !loader || !system || bytes.empty() || path.empty() || !owner->GetRootPrefabInstance())
        {
            return LoadResult::Rejected;
        }
        const auto json = QJsonDocument::fromJson(QByteArray::fromRawData(bytes.data(), static_cast<qsizetype>(bytes.size()))).object();
        // The template loader can accept structurally incomplete JSON and defer
        // entity deserialization until after Reset. Reject missing aliases up front.
        const auto hasEntityId = [](const QJsonValue& value)
        {
            return !value.toObject().value(QStringLiteral("Id")).toString().isEmpty();
        };
        if (!hasEntityId(json.value(QStringLiteral("ContainerEntity"))) ||
            (json.contains(QStringLiteral("Entities")) && !json.value(QStringLiteral("Entities")).isObject()) ||
            (json.contains(QStringLiteral("Instances")) && !json.value(QStringLiteral("Instances")).isObject()))
        {
            return LoadResult::Rejected;
        }

        const auto entities = json.value(QStringLiteral("Entities")).toObject();
        for (const auto& entity : entities)
        {
            if (!hasEntityId(entity))
            {
                return LoadResult::Rejected;
            }
        }
        const auto instances = json.value(QStringLiteral("Instances")).toObject();
        for (const auto& instance : instances)
        {
            if (instance.toObject().value(QStringLiteral("Source")).toString().isEmpty())
            {
                return LoadResult::Rejected;
            }
        }

        AZStd::string backup;
        if (!Snapshot(backup))
        {
            return LoadResult::Rejected;
        }
        const auto oldPath = owner->GetRootPrefabInstance()->get().GetTemplateSourcePath();
        const bool dirty = system->IsTemplateDirty(owner->GetRootPrefabTemplateId());
        const auto good = [system](Prefab::TemplateId id)
        {
            const auto item = system->FindTemplate(id);
            return item && !item->get().IsLoadedWithErrors();
        };

        // A unique origin forces parsing even when reopening the currently cached file.
        const auto probe = loader->LoadTemplateFromString(bytes);
        if (probe == Prefab::InvalidTemplateId)
        {
            return LoadResult::Rejected;
        }
        const bool valid = good(probe);
        system->RemoveTemplate(probe);
        if (!valid)
        {
            return LoadResult::Rejected;
        }

        // LoadFromStream resets the live root before parsing. Recover the serialized
        // template if the second load fails. Propagation to live entities is deferred.
        const auto install = [owner, good](AZStd::string_view data, AZStd::string_view filename)
        {
            AZ::IO::MemoryStream stream(data.data(), data.size());
            return owner->LoadFromStream(stream, filename) && good(owner->GetRootPrefabTemplateId());
        };
        if (install(bytes, path))
        {
            return LoadResult::Loaded;
        }
        if (!install(backup, oldPath.Native()))
        {
            return LoadResult::RestoreFailed;
        }
        system->SetTemplateDirtyFlag(owner->GetRootPrefabTemplateId(), dirty);
        return LoadResult::Rejected;
    }
}
