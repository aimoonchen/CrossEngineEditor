# SPDX-License-Identifier: Apache-2.0 OR MIT
# Requires the desktop probe built by CEE_ENABLE_DOCUMENT_TESTS.
param(
    [string]$BuildDir = (Join-Path $PSScriptRoot '../build/windows'),
    [string]$Config = 'profile',
    [string]$Scene
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDir).Path
$bin = Join-Path $build "bin/$Config"
$probe = Join-Path $build "tests/$Config/CeeDesktopTests.exe"
$log = Join-Path $build 'filament.log'
$options = '--engine=filament'
if ($Scene) {
    $path = (Resolve-Path -LiteralPath $Scene).Path
    $options += ' --scene "{0}"' -f $path
}
$previous = $env:QT_FORCE_STDERR_LOGGING
try {
    $env:QT_FORCE_STDERR_LOGGING = '1'
    & "$PSScriptRoot/Invoke-CeeDesktopProbe.ps1" $probe $bin $options $log 'engine=filament' filament
    $text = Get-Content -LiteralPath $log -Raw
    if ($text -notmatch 'CEE session filament starts=1 stops=1 frames=[1-9][0-9]* violations=0' -or
        $text -match 'Trace::Assert|Trace::Error|CEE session violation|viewport initialization failed') {
        throw "Filament session failed. See $log"
    }
    if ($Scene -and ($text -notmatch 'filament: loaded .+ \([1-9][0-9]* nodes\)' -or
            $text -match 'filament: some resources of .+ failed to load')) {
        throw "Filament did not load the requested scene and resources. See $log"
    }
    Write-Host "PASS Filament session. See $log"
} finally {
    $env:QT_FORCE_STDERR_LOGGING = $previous
}
