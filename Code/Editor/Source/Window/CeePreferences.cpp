/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Window/CeePreferences.h>
#include <Application/EditorPaths.h>

#include <AzCore/IO/FileIO.h>
#include <AzCore/Serialization/EditContext.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/Settings/SettingsRegistry.h>
#include <AzCore/Settings/SettingsRegistryImpl.h>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <AzCore/Utils/Utils.h>

namespace CrossEngineEditor
{
    namespace
    {
        constexpr AZStd::string_view k_registryRoot = "/CEE/Preferences";

        AZStd::string JoinKey(AZStd::string_view field)
        {
            return AZStd::string::format("%.*s/%.*s",
                aznumeric_cast<int>(k_registryRoot.size()), k_registryRoot.data(),
                aznumeric_cast<int>(field.size()), field.data());
        }
    } // namespace

    void CeePreferences::Reflect(AZ::ReflectContext* context)
    {
        if (auto* serialize = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serialize->Class<CeePreferences>()
                ->Version(1)
                ->Field("autosaveEnabled", &CeePreferences::m_autosaveEnabled)
                ->Field("autosaveIntervalMinutes", &CeePreferences::m_autosaveIntervalMinutes)
                ->Field("showViewportHelpers", &CeePreferences::m_showViewportHelpers)
                ->Field("defaultGizmoStyle", &CeePreferences::m_defaultGizmoStyle);

            if (AZ::EditContext* edit = serialize->GetEditContext())
            {
                edit->Class<CeePreferences>("Preferences", "Cross-Engine Editor preferences")
                    ->ClassElement(AZ::Edit::ClassElements::EditorData, "")
                    ->Attribute(AZ::Edit::Attributes::AutoExpand, true)
                    ->DataElement(AZ::Edit::UIHandlers::Default, &CeePreferences::m_autosaveEnabled, "Autosave enabled",
                        "Periodically save the engine scene when it has unsaved changes")
                    ->DataElement(AZ::Edit::UIHandlers::Slider, &CeePreferences::m_autosaveIntervalMinutes, "Autosave interval (minutes)",
                        "How often to autosave (1..120)")
                    ->Attribute(AZ::Edit::Attributes::Min, 1)
                    ->Attribute(AZ::Edit::Attributes::Max, 120)
                    ->Attribute(AZ::Edit::Attributes::Step, 1)
                    ->DataElement(AZ::Edit::UIHandlers::CheckBox, &CeePreferences::m_showViewportHelpers, "Show viewport helpers",
                        "Wireframe gizmos for lights / cameras / empty nodes and other editor helpers in the viewport")
                    ->DataElement(AZ::Edit::UIHandlers::ComboBox, &CeePreferences::m_defaultGizmoStyle, "Default gizmo style",
                        "Transform gizmo look used on startup")
                    ->EnumAttribute(CeePreferences::GizmoStylePreference::Blender, "Blender")
                    ->EnumAttribute(CeePreferences::GizmoStylePreference::Unreal, "Unreal");
            }
        }
    }

    AZStd::string CeePreferences::SettingsFilePath()
    {
        return EditorPaths::Preferences().toUtf8().constData();
    }

    void CeePreferences::Load()
    {
        AZ::SettingsRegistryInterface* registry = AZ::SettingsRegistry::Get();
        if (registry == nullptr)
        {
            return;
        }

        // Merge the persisted file first (if present), then read each field; absent fields keep
        // their in-place defaults. The saved file holds only the subtree members. Anchor the merge
        // so unrelated keys at the registry root are untouched.
        const AZStd::string file = SettingsFilePath();
        if (AZ::IO::FileIOBase::GetInstance() != nullptr && AZ::IO::FileIOBase::GetInstance()->Exists(file.c_str()))
        {
            registry->MergeSettingsFile(file, AZ::SettingsRegistryInterface::Format::JsonMergePatch, k_registryRoot);
        }

        auto readBool = [registry](const char* field, bool& value)
        {
            bool tmp = false;
            if (registry->Get(tmp, JoinKey(field).c_str()))
            {
                value = tmp;
            }
        };
        auto readInt = [registry](const char* field, int& value)
        {
            AZ::s64 tmp = 0;
            if (registry->Get(tmp, JoinKey(field).c_str()))
            {
                value = static_cast<int>(tmp);
            }
        };

        readBool("autosaveEnabled", m_autosaveEnabled);
        readInt("autosaveIntervalMinutes", m_autosaveIntervalMinutes);
        readBool("showViewportHelpers", m_showViewportHelpers);

        int style = static_cast<int>(m_defaultGizmoStyle);
        readInt("defaultGizmoStyle", style);
        style = AZStd::clamp(style, 0, 1);
        m_defaultGizmoStyle = static_cast<GizmoStylePreference>(style);

        m_autosaveIntervalMinutes = AZStd::clamp(m_autosaveIntervalMinutes, 1, 120);
    }

    bool CeePreferences::Export(const QString& file) const
    {
        QJsonObject data;
        data.insert("autosaveEnabled", m_autosaveEnabled);
        data.insert("autosaveIntervalMinutes", m_autosaveIntervalMinutes);
        data.insert("showViewportHelpers", m_showViewportHelpers);
        data.insert("defaultGizmoStyle", static_cast<int>(m_defaultGizmoStyle));
        const auto bytes = QJsonDocument(data).toJson();
        QSaveFile out(file);
        return out.open(QIODevice::WriteOnly) && out.write(bytes) == bytes.size() && out.commit();
    }

    bool CeePreferences::Import(const QString& file)
    {
        QFile in(file);
        if (!in.open(QIODevice::ReadOnly))
        {
            return false;
        }
        const auto data = QJsonDocument::fromJson(in.readAll()).object();
        const int minutes = data.value("autosaveIntervalMinutes").toInt(-1);
        const int style = data.value("defaultGizmoStyle").toInt(-1);
        if (in.error() != QFileDevice::NoError || !data.value("autosaveEnabled").isBool() ||
            !data.value("showViewportHelpers").isBool() || minutes < 1 || minutes > 120 || style < 0 || style > 1)
        {
            return false;
        }
        m_autosaveEnabled = data.value("autosaveEnabled").toBool();
        m_autosaveIntervalMinutes = minutes;
        m_showViewportHelpers = data.value("showViewportHelpers").toBool();
        m_defaultGizmoStyle = static_cast<GizmoStylePreference>(style);
        return true;
    }

    bool CeePreferences::Save() const
    {
        AZ::SettingsRegistryInterface* registry = AZ::SettingsRegistry::Get();
        if (!registry || !Export(EditorPaths::Preferences()))
        {
            return false;
        }

        registry->Set(JoinKey("autosaveEnabled").c_str(), m_autosaveEnabled);
        registry->Set(JoinKey("autosaveIntervalMinutes").c_str(), static_cast<AZ::s64>(m_autosaveIntervalMinutes));
        registry->Set(JoinKey("showViewportHelpers").c_str(), m_showViewportHelpers);
        registry->Set(
            JoinKey("defaultGizmoStyle").c_str(), static_cast<AZ::s64>(static_cast<int>(m_defaultGizmoStyle)));

        return true;
    }
} // namespace CrossEngineEditor
