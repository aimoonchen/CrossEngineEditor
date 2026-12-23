# Standalone host guard. VS projects and contracts are required by default.
# Example: ./Scripts/check_no_atom.ps1 -BuildDir build/windows
param(
    [string]$BuildDir = "build/windows",
    [switch]$SourceOnly
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$failures = New-Object System.Collections.Generic.List[string]
$exitCode = 0

# ------------------------------------------------------------ 1. Source layer
# Forbid Atom RENDERING modules, not AtomToolsFramework which is legitimately
# vendored (material_migration.md SS11.9, vendor copy per SS3.5/SS11.9).
$forbidden = @(
    'Atom/RPI', 'Atom/RHI', 'Atom/Feature', 'Atom/Bootstrap',
    'Atom/ImageProcessing', 'Atom/Component', 'AtomLyIntegration',
    'AZ::RPI', 'AZ::RHI', 'AZ::Render'
)
# Whitelist: MaterialEditor/Vendor/AtomToolsFramework (vendor copy per SS11.9)
# The vendor path is allowed; only rendering-module references are forbidden.

Get-ChildItem -Path (Join-Path $root "Code/Editor/Source") -Recurse -Include *.h, *.cpp |
    ForEach-Object {
        $content = Get-Content -Raw -LiteralPath $_.FullName
        # Strip comments; forbidden patterns may survive only inside comments.
        # -cmatch keeps this case-sensitive (plain -match would false-positive
        # on "std::atomic" or "AtomToolsFramework").
        $stripped = $content -replace '/\*[\s\S]*?\*/', ''
        $stripped = $stripped -replace '//[^\r\n]*', ''

        foreach ($pattern in $forbidden) {
            if ($stripped -cmatch [regex]::Escape($pattern)) {
                $failures.Add("source references Atom rendering module '$pattern': $($_.FullName)")
            }
        }
    }

# ------------------------------------------------------- 2. Declaration layer
$blocked = '(?i)(?:Atom_|AtomLyIntegration|CommonFeaturesAtom|LmbrCentral|CrySystem|CryCommon|EditorLib)'
if (Test-Path -LiteralPath (Join-Path $root "gem.json")) {
    $failures.Add("The host still declares a Gem.")
}
$cmakeFiles = @('CMakeLists.txt', 'Code/CMakeLists.txt', 'Code/Editor/CMakeLists.txt',
    'Code/Framework/CMakeLists.txt', 'External/CMakeLists.txt', 'cmake/Dependencies.cmake')
foreach ($file in $cmakeFiles) {
    $declarations = (Get-Content -Raw -LiteralPath (Join-Path $root $file)) -replace '(?m)#.*$', ''
    if ($declarations -match $blocked -or $declarations -match 'o3de_gem_setup|find_package\(\s*o3de|Gem::') {
        $failures.Add("Unexpected runtime dependency in $file")
    }
}

# The VS build must contain every local framework. Do not silently skip missing projects.
if (!$SourceOnly) {
    if (![IO.Path]::IsPathRooted($BuildDir)) { $BuildDir = Join-Path $root $BuildDir }
    $cache = Get-Content -Raw -LiteralPath (Join-Path $BuildDir 'CMakeCache.txt')
    $cacheRoot = [regex]::Match($cache, '(?m)^CMAKE_HOME_DIRECTORY:INTERNAL=(.+)$').Groups[1].Value.Trim()
    if (!$cacheRoot -or [IO.Path]::GetFullPath($cacheRoot) -ne $root) {
        $failures.Add("Unexpected CMake source directory: $cacheRoot")
    }
    $targets = @('Editor/CrossEngineEditor', 'Framework/AzCore/AzCore', 'Framework/AzNetworking/AzNetworking',
        'Framework/AzFramework/AzFramework', 'Framework/AzFramework/AzFramework.NativeUI',
        'Framework/AzQtComponents/AzQtComponents', 'Framework/AzToolsFramework/AzToolsFramework',
        'Framework/AzToolsFramework/AzToolsFramework.Static')
    $targets += 'Editor/CeeBackendNull'
    foreach ($backend in 'Luban','Diligent','Rbfx','Filament','Godot') {
        if ($cache -match "(?m)^CEE_ENABLE_${backend}:BOOL=ON\s*$") {
            $targets += "Editor/CeeBackend$backend"
        }
    }
    if ($cache -match '(?m)^CEE_ENABLE_LUBAN:BOOL=ON\s*$') {
        $targets += 'Editor/CeeLubanRuntime'
    }
    foreach ($target in $targets) {
        $file = Join-Path $BuildDir "Code/$target.vcxproj"
        $project = Get-Content -LiteralPath $file -Raw
        if ($project -match '(?i)[A-Z]:[\\/]o3de[\\/]') {
            $failures.Add("Upstream repository path in $target")
        }
        if ($target -eq 'Editor/CrossEngineEditor') {
            foreach ($settings in [regex]::Matches($project, '<AdditionalIncludeDirectories[^>]*>(.*?)</AdditionalIncludeDirectories>')) {
                if ($settings.Value -match '(?i)[\\/](?:luban(?:-[^\\/;]+)?|DiligentCore|Urho3D|gltfio|filament|godot)[\\/]') {
                    $failures.Add("Backend SDK header paths leaked into $target")
                }
            }
        }
        foreach ($match in [regex]::Matches($project, '<AdditionalDependencies[^>]*>(.*?)</AdditionalDependencies>|<ProjectReference [^>]+>')) {
            if ($match.Value -match $blocked) {
                $failures.Add("Forbidden library or project reference in $target")
            }
        }
    }
    $stale = Get-ChildItem -Path (Join-Path $BuildDir 'bin/*/Registry/cmake_dependencies*.setreg') -ErrorAction SilentlyContinue
    if ($stale) { $failures.Add("Unexpected Gem deployment registry: $stale") }
    Write-Host "Checked $($targets.Count) generated VS projects"
}

# ------------------------------------------------------ 4. Contract assertion
# IMaterialSource pure virtual count must be exactly 8 (sentinels are not counted).
# "virtual ~IMaterialSource() = default;" does NOT match "= 0;" so it is excluded.
$materialSourceFile = Join-Path $root "Code/Editor/Source/BackendAPI/IMaterialSource.h"
if (Test-Path $materialSourceFile) {
    $virtualCount = (Select-String -Path $materialSourceFile -Pattern '= 0;' | Measure-Object).Count
    if ($virtualCount -ne 8) {
        Write-Error "IMaterialSource has $virtualCount pure virtuals (expected 8)"
        $exitCode = 1
    }
    else {
        Write-Host "check_no_atom: IMaterialSource pure virtual count = 8 (contract OK)" -ForegroundColor Green
    }
}
else {
    $failures.Add("IMaterialSource.h not found")
}

# IEntityMirror pure virtual count must be exactly 7 after the E2 slimming
# (filament_migration.md SS7.1 / Ruler 3): SyncToEditor, EnumerateObjectTypes,
# OnEditorTransformChanged, OnEditorPropertyChanged, CreateObject, DestroyObject,
# RaycastScene. Engine-extension operations live on IEngineBackend::InvokeCustom.
$entityMirrorFile = Join-Path $root "Code/Editor/Source/BackendAPI/IEntityMirror.h"
if (Test-Path $entityMirrorFile) {
    # Only count pure virtual declarations. Result fields also have zero initializers.
    $source = [IO.File]::ReadAllText($entityMirrorFile) -replace '(?m)//.*$', ''
    $signatures = [regex]::Matches($source, '\bvirtual\s+[^;{}()]+?\s+(\w+)\s*\([^;{}]*\)\s*(?:const\s*)?=\s*0\s*;')
    $virtualCount = $signatures.Count
    $required = @('SyncToEditor', 'EnumerateObjectTypes', 'OnEditorTransformChanged', 'OnEditorPropertyChanged',
        'CreateObject', 'DestroyObject', 'RaycastScene')
    $actual = @($signatures | ForEach-Object { $_.Groups[1].Value })
    if ($virtualCount -ne 7 -or (Compare-Object -CaseSensitive $required $actual)) {
        Write-Error "IEntityMirror has $virtualCount pure virtuals ($actual), expected 7 ($required)"
        $exitCode = 1
    }
    else {
        Write-Host "check_no_atom: IEntityMirror pure virtual count = 7 (contract OK)" -ForegroundColor Green
    }
}
else {
    $failures.Add("IEntityMirror.h not found")
}

# --------------------------------------------------- 5. Vendor inventory
# Files under MaterialEditor/Vendor/AtomToolsFramework/ should only differ from
# upstream AtomToolsFramework by the S1-S9 modifications documented in
# material_migration.md SS4. This is an informational check; a full diff
# requires the upstream checkout to be available.
$vendorDir = Join-Path $root "Code/Editor/Source/MaterialEditor/Vendor/AtomToolsFramework"
if (Test-Path $vendorDir) {
    $vendorFiles = Get-ChildItem -Path $vendorDir -Recurse -Include *.h, *.cpp
    if ($vendorFiles.Count -gt 0) {
        Write-Host "check_no_atom: $($vendorFiles.Count) vendor files under AtomToolsFramework/ (count only)" -ForegroundColor Yellow
    }
}
# No hard failure here -- this is informational. The actual diff whitelist
# assertion requires the upstream checkout and is enforced manually during
# sync reviews.

# --------------------------------------------------------------------- Summary
if ($failures.Count -eq 0 -and $exitCode -eq 0) {
    Write-Host "check_no_atom: PASS (host dependencies and contracts)" -ForegroundColor Green
    exit 0
}
foreach ($f in $failures) {
    Write-Host "check_no_atom: FAIL - $f" -ForegroundColor Red
}
if ($exitCode -ne 0) {
    Write-Host "check_no_atom: FAIL - contract assertion failed" -ForegroundColor Red
}
exit 1
