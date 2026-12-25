/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <Application/CrossEngineEditorApplication.h>
#include <AzCore/std/string/conversions.h>
#include <BackendAPI/BackendFactory.h>
#include <BackendAPI/IEngineBackend.h>
#include <QCoreApplication>

namespace CrossEngineEditor
{
    AZStd::unique_ptr<IEngineBackend> SelectBackend(AZStd::string& nameOut)
    {
        const auto args = QCoreApplication::arguments();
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
        if (!key || choice == "luban")
        {
            nameOut = "luban";
            return CreateLubanBackend();
        }
#endif

#if defined(CEE_HAVE_RBFX)
        if (choice == "rbfx")
        {
            nameOut = "rbfx";
            return CreateRbfxBackend();
        }
#endif
#if defined(CEE_HAVE_GODOT)
        if (choice == "godot")
        {
            nameOut = "godot";
            return CreateGodotBackend();
        }
#endif
#if defined(CEE_HAVE_FILAMENT)
        if (choice == "filament")
        {
            nameOut = "filament";
            return CreateFilamentBackend();
        }
#endif
        if (!choice.empty() && choice != "null")
        {
            qCritical("Unknown or unavailable engine '%s' in this build.", choice.c_str());
            return {};
        }
        nameOut = "null";
        return CreateNullBackend();
    }
} // namespace CrossEngineEditor

int main(int argc, char** argv)
{
    return CrossEngineEditor::RunEditor(argc, argv, CrossEngineEditor::SelectBackend);
}
