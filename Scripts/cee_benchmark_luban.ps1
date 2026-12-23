# SPDX-License-Identifier: Apache-2.0 OR MIT
# Run from a native profile build with document tests. Never accepts an existing scene.
param(
    [string]$BuildDir = 'build/m2-native',
    [ValidateSet(1000,10000,100000)][int]$Nodes = 1000
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $BuildDir).Path
$bin = Join-Path $root 'bin/profile'
$tests = Join-Path $root 'tests/profile'
$work = Join-Path $root ("evidence/M2/round1/benchmark-$Nodes-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null
Write-Output $work
$old = @{}
foreach ($name in 'PATH','CEE_BENCHMARK_NODES','CEE_TEST_OUTPUT','CEE_USER_ROOT','CEE_SANDBOX_STAGE','QT_FORCE_STDERR_LOGGING') {
    $old[$name] = [Environment]::GetEnvironmentVariable($name)
}
Push-Location -LiteralPath $work
try {
    $env:PATH = "$bin;$env:PATH"
    & "$tests/LubanRuntimeTests.exe" --benchmark $Nodes | Tee-Object -FilePath native.log
    if ($LASTEXITCODE) { throw 'Native fixture or snapshot measurements failed.' }
    $env:CEE_BENCHMARK_NODES = $Nodes
    $env:CEE_TEST_OUTPUT = $work
    $env:CEE_USER_ROOT = "$work/user"
    $env:CEE_SANDBOX_STAGE = 'Benchmark'
    $env:QT_FORCE_STDERR_LOGGING = '1'
    $log = "$work/host.log"
    & "$tests/CeeDesktopTests.exe" $bin ('--engine=luban "--project=' + $work + '" --scene=scene.lbp') $log 'CEE Sandbox Benchmark finished' luban $work
    $result = $LASTEXITCODE
    $output = Get-Content -LiteralPath $log -Raw
    Select-String -LiteralPath $log -Pattern 'Benchmark|Sandbox failure|session luban'
    if ($result -or $output -notmatch 'CEE Sandbox Benchmark passed' -or $output -match 'Trace::Assert|Trace::Error' -or
        $output -notmatch 'CEE session luban starts=1 stops=1 frames=[1-9][0-9]* violations=0') {
        throw "Editor benchmark failed ($result). See $log"
    }
} finally {
    Pop-Location
    foreach ($entry in $old.GetEnumerator()) {
        [Environment]::SetEnvironmentVariable($entry.Key, $entry.Value)
    }
}
