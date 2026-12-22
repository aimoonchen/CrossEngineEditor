# SPDX-License-Identifier: Apache-2.0 OR MIT
# Exercise a clean deployment nested below unrelated manifests, with no SDK on PATH.
param(
    [string]$BuildDir = (Join-Path $PSScriptRoot '../build/windows'),
    [string]$Config = 'profile'
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDir).Path
$source = Join-Path $build "bin/$Config"
$probe = Join-Path $build "tests/$Config/CeeDesktopTests.exe"
$cmake = (Get-Command cmake.exe -CommandType Application | Select-Object -First 1).Source
$runner = Join-Path $PSScriptRoot '../Code/Editor/Tests/RunDocuments.cmake'
$stage = Join-Path $build ("relocation-" + [guid]::NewGuid())
$bin = Join-Path $stage 'Standalone Editor'
New-Item -Path $bin -ItemType Directory -Force | Out-Null
Set-Content -LiteralPath (Join-Path $stage 'engine.json') -Value '{"engine_name":"UnrelatedEngine"}' -Encoding ASCII
Set-Content -LiteralPath (Join-Path $stage 'project.json') -Value '{"project_name":"UnrelatedProject","engine":"UnrelatedEngine"}' -Encoding ASCII
# Exclude user state, prior logs, PDBs and all optional engine DLLs.
$items = @('CrossEngineEditor.exe','AzCore.dll','AzFramework.dll','AzFramework.NativeUI.dll',
    'AzQtComponents.dll','AzToolsFramework.dll','Assets','Registry','platforms')
foreach ($item in $items) {
    Copy-Item -LiteralPath (Join-Path $source $item) -Destination $bin -Recurse
}
Get-ChildItem -LiteralPath $source -Filter 'Qt6*.dll' -File | Copy-Item -Destination $bin
foreach ($item in @('iconengines','imageformats','styles','generic','qt.conf')) {
    $path = Join-Path $source $item
    if (Test-Path -LiteralPath $path) { Copy-Item -LiteralPath $path -Destination $bin -Recurse }
}
$oldPath = $env:Path
$oldPlugins = $env:QT_PLUGIN_PATH
$oldPlatforms = $env:QT_QPA_PLATFORM_PLUGIN_PATH
Push-Location -LiteralPath $stage
try {
    $env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
    $env:QT_PLUGIN_PATH = $bin
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = Join-Path $bin 'platforms'
    & $cmake "-DPROBE=$probe" "-DBIN=$bin" -P $runner
    if ($LASTEXITCODE) { throw "Deployment failed. See $stage\documents.log" }
    Write-Host "PASS relocated Null host and documents in $bin"
} finally {
    Pop-Location
    $env:Path = $oldPath
    $env:QT_PLUGIN_PATH = $oldPlugins
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = $oldPlatforms
}
