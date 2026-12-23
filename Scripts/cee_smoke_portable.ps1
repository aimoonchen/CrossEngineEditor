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
$cache = Get-Content -LiteralPath (Join-Path $build 'CMakeCache.txt') -Raw
$luban = $cache -match '(?m)^CEE_ENABLE_LUBAN:BOOL=ON\s*$'
# Start without user state, prior logs, PDBs or engine DLLs.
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
$oldUser = $env:CEE_USER_ROOT
$oldLogging = $env:QT_FORCE_STDERR_LOGGING
# Deny writes only in this newly staged copy. Check the guard, since file
# attributes alone do not make Windows directories read-only.
$acl = [IO.Directory]::GetAccessControl($bin, 'Access')
$account = [Security.Principal.WindowsIdentity]::GetCurrent().User
$deny = [Security.AccessControl.FileSystemAccessRule]::new($account, 'Write', 'ContainerInherit,ObjectInherit', 'None', 'Deny')
$acl.AddAccessRule($deny)
Push-Location -LiteralPath $stage
try {
    $env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
    $env:QT_PLUGIN_PATH = $bin
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = Join-Path $bin 'platforms'
    $env:QT_FORCE_STDERR_LOGGING = '1'
    $env:CEE_USER_ROOT = Join-Path $stage 'rejected-user'
    $reject = Join-Path $stage 'unavailable.log'
    $launch = @{
        FilePath = Join-Path $bin 'CrossEngineEditor.exe'
        WorkingDirectory = $stage
        WindowStyle = 'Hidden'
        PassThru = $true
        RedirectStandardError = $reject
    }
    if (!$luban) { $launch.ArgumentList = '--engine=luban' }
    $process = Start-Process @launch
    try {
        $null = $process.Handle
        if (!$process.WaitForExit(20000) -or $process.ExitCode -ne 2) {
            throw "Unavailable Luban should exit 2. See $reject"
        }
    } finally {
        if (!$process.HasExited) { $process.Kill() }
    }
    $output = [IO.File]::ReadAllText($reject)
    $diagnostic = if ($luban) { 'Luban runtime unavailable' } else { "Unknown or unavailable engine 'luban'" }
    if (!$output.Contains($diagnostic) -or $output -match 'CrossEngineEditor engine=|CEE session violation|Trace::Assert|Trace::Error') {
        throw "Unexpected unavailable engine diagnostic. See $reject"
    }
    if ($luban) {
        Copy-Item -LiteralPath (Join-Path $source 'Luban.dll') -Destination $bin
        $launch.RedirectStandardError = Join-Path $stage 'missing-adapter.log'
        $process = Start-Process @launch
        try {
            $null = $process.Handle
            if (!$process.WaitForExit(20000) -or $process.ExitCode -ne 2 -or
                ![IO.File]::ReadAllText($launch.RedirectStandardError).Contains('Luban runtime unavailable')) {
                throw "Missing CEE adapter should be rejected. See $stage"
            }
        } finally {
            if (!$process.HasExited) { $process.Kill() }
        }
        Copy-Item -LiteralPath (Join-Path $source 'CeeLubanRuntime.dll') -Destination $bin
    }
    [IO.Directory]::SetAccessControl($bin, $acl)
    try {
        [IO.File]::WriteAllText((Join-Path $bin 'write-probe.txt'), 'unexpected')
        throw "Write guard ineffective in $bin"
    } catch [System.UnauthorizedAccessException] {
        Write-Host "Confirmed read-only deployment in $bin"
    }
    if ($luban -or $cache -notmatch '(?m)^CEE_ENABLE_DILIGENT:BOOL=ON\s*$') {
        $env:CEE_USER_ROOT = Join-Path $stage 'default-user'
        $engine = if ($luban) { 'luban' } else { 'null' }
        $log = Join-Path $stage 'default.log'
        & "$PSScriptRoot/Invoke-CeeDesktopProbe.ps1" $probe $bin '' $log "CrossEngineEditor engine=$engine" $engine
        $output = [IO.File]::ReadAllText($log)
        $session = if ($luban) { 'luban starts=1 stops=1 frames=[1-9][0-9]*' } else { 'null starts=0 stops=0 frames=0' }
        if ($output -notmatch "CEE session $session violations=0" -or
            $output -match 'Trace::Assert|Trace::Error|CEE session violation' -or
            ($luban -and (!$output.Contains('Luban mirrored 1 nodes.') -or !$output.Contains('CEE Luban first present completed.')))) {
            throw "Unexpected default startup. See $log"
        }
        Write-Host "PASS relocated default $engine and unavailable Luban rejection"
    }
    & $cmake "-DPROBE=$probe" "-DBIN=$bin" -P $runner
    if ($LASTEXITCODE) { throw "Deployment failed. See $stage\documents.log" }
    & $cmake "-DPROBE=$probe" "-DBIN=$bin" -DSTAGE=A2 -P $runner
    if ($LASTEXITCODE) { throw "Resource checks failed. See $stage\sandbox_A2.log" }
    & $cmake "-DPROBE=$probe" "-DBIN=$bin" -DSTAGE=A3 -P $runner
    if ($LASTEXITCODE) { throw "Picker checks failed. See $stage\sandbox_A3.log" }
    & $cmake "-DPROBE=$probe" "-DBIN=$bin" -DSTAGE=A4 -P $runner
    if ($LASTEXITCODE) { throw "Pane checks failed. See $stage/sandbox_A4.log" }
    & $cmake "-DPROBE=$probe" "-DBIN=$bin" -DSTAGE=A5 -P $runner
    if ($LASTEXITCODE) { throw "Action checks failed. See $stage\sandbox_A5.log" }
    Write-Host "PASS relocated Null host, documents, resources, asset browser, panes and action bindings in $bin"
} finally {
    Pop-Location
    $env:Path = $oldPath
    $env:QT_PLUGIN_PATH = $oldPlugins
    $env:QT_QPA_PLATFORM_PLUGIN_PATH = $oldPlatforms
    $env:CEE_USER_ROOT = $oldUser
    $env:QT_FORCE_STDERR_LOGGING = $oldLogging
    $acl.RemoveAccessRuleSpecific($deny)
    [IO.Directory]::SetAccessControl($bin, $acl)
}
