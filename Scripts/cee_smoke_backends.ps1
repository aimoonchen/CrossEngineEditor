# Run from a VS x64 developer prompt after the profile build.
param(
    [string]$Bin = (Join-Path $PSScriptRoot '../build/windows/bin/profile'),
    [switch]$Documents,
    [string]$RbfxProject,
    [string]$GodotProject,
    [string]$FilamentScene
)

$ErrorActionPreference = 'Stop'
$Bin = (Resolve-Path $Bin).Path
$code = (Resolve-Path (Join-Path $PSScriptRoot '../Code/Editor')).Path
$work = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ("cee-backends-" + [guid]::NewGuid()))
$env:PATH = "$Bin;$env:PATH"
$env:QT_FORCE_STDERR_LOGGING = '1'
$session = Join-Path $work 'EngineSessionTests.exe'
& cl.exe /nologo /std:c++latest /EHsc /MD /utf-8 "/I$code/Source" "$code/Tests/EngineSessionTests.cpp" "/Fo$work/session.obj" "/Fe$session"
if ($LASTEXITCODE) { throw "Could not compile session tests" }
$sessionLog = Join-Path $work 'session.err'
$probe = Start-Process -FilePath $session -Wait -PassThru -WindowStyle Hidden -RedirectStandardError $sessionLog
if ($probe.ExitCode -ne 0 -or [IO.File]::ReadAllText($sessionLog) -notmatch 'starts=1 stops=1 frames=2 violations=7') {
    throw "Session rejection test failed, see $sessionLog"
}
Write-Host 'PASS session rejection'

$desktop = Join-Path $work 'CeeDesktopTests.exe'
& cl.exe /nologo /std:c++latest /EHsc /MD /utf-8 "$code/Tests/CeeDesktopTests.cpp" "/Fo$work/desktop.obj" "/Fe$desktop" user32.lib
if ($LASTEXITCODE) { throw "Could not compile the isolated desktop test" }

function Test-CeeLaunch([string]$Name, [string]$Options, [int]$ExpectedCode, [string]$Marker,
        [string]$Engine = $Name) {
    $oldRoot = $env:CEE_USER_ROOT
    try {
        $env:CEE_USER_ROOT = Join-Path $work ("user-$Name-" + [guid]::NewGuid())
        Invoke-CeeLaunch $Name $Options $ExpectedCode $Marker $Engine
    } finally {
        $env:CEE_USER_ROOT = $oldRoot
    }
}

function Invoke-CeeLaunch([string]$Name, [string]$Options, [int]$ExpectedCode, [string]$Marker,
        [string]$Engine) {
    $err = Join-Path $work "$Name.err"
    $out = Join-Path $work "$Name.out"
    if ($ExpectedCode -eq 0) {
        & "$PSScriptRoot/Invoke-CeeDesktopProbe.ps1" $desktop $Bin $Options $err $Marker $Engine
        $log = [IO.File]::ReadAllText($err)
        if ($log -match 'Trace::Assert|Trace::Error|Could not initialize the editor root prefab|viewport initialization failed|not compatible with the client') {
            throw "$Name reported a startup error, see $err"
        }
        $expected = if ($Engine -eq 'null') { 'starts=0 stops=0 frames=0' } else { 'starts=1 stops=1 frames=[1-9][0-9]*' }
        if (!$log.Contains("CrossEngineEditor engine=$Engine") -or [regex]::Matches($log, 'CEE session ').Count -ne 1 -or
                $log -notmatch "CEE session $Engine $expected violations=0") {
            throw "$Name unexpected native lifetime or frame count, see $err"
        }
        if ($Name -eq 'rbfx' -and [regex]::Matches($log, 'Loading resource Scenes/RenderingShowcase_0\.xml').Count -ne 1) {
            throw "Expected exactly one rbfx sample load, see $err"
        }
        if ($Name -eq 'godot' -and $log -notmatch 'Godot mirror: [1-9][0-9]* entities mirrored from scene') {
            throw "Godot scene did not produce any editor entities, see $err"
        }
        if ($Name -eq 'filament' -and ($log -notmatch 'filament: loaded .+ \([1-9][0-9]* nodes\)' -or
                $log -match 'filament: some resources of .+ failed to load')) {
            throw "Filament did not load the requested scene and resources, see $err"
        }
        Write-Host "PASS $Name"
        return
    }
    $process = Start-Process -FilePath "$Bin/CrossEngineEditor.exe" -WorkingDirectory $Bin -ArgumentList $Options -PassThru -WindowStyle Hidden -RedirectStandardOutput $out -RedirectStandardError $err
    try {
        $null = $process.Handle
        if (!$process.WaitForExit(20000) -or $process.ExitCode -ne $ExpectedCode) {
            throw "$Name unexpected exit $($process.ExitCode), see $work"
        }
        $log = [IO.File]::ReadAllText($err)
        if ($log.Contains('CrossEngineEditor engine=') -or $log.Contains('CEE session violation')) {
            throw "$Name published a backend or violated the session protocol, see $err"
        }
        Write-Host "PASS $Name"
    } finally {
        if (!$process.HasExited) { $process.Kill() }
    }
}

Test-CeeLaunch 'default' '' 0 'CrossEngineEditor engine=null' null
Test-CeeLaunch 'invalid' '--engine=unknown' 2 ''
Test-CeeLaunch 'o3de' '--engine=o3de' 2 ''
Test-CeeLaunch 'duplicate' '--engine=null --engine=null' 2 ''
Test-CeeLaunch 'conflict' '--engine=null --backend godot' 2 ''
Test-CeeLaunch 'missing' '--engine=' 2 ''
Test-CeeLaunch 'missingBackend' '--backend' 2 ''
Test-CeeLaunch 'compatNull' '--backend null' 0 'CrossEngineEditor engine=null' null
Test-CeeLaunch 'null' '--engine=null' 0 'CrossEngineEditor engine=null'
if ($Documents) {
    $previous = $env:CEE_RUN_DOCUMENT_TESTS
    $env:CEE_RUN_DOCUMENT_TESTS = '1'
    try {
        Test-CeeLaunch 'documents' '--engine=null' 0 'CEE document tests passed' null
        Write-Host 'PASS Prefab and material document tests'
    } finally {
        $env:CEE_RUN_DOCUMENT_TESTS = $previous
    }
}
if ($RbfxProject) {
    Test-CeeLaunch 'rbfx' "--engine=rbfx --project ""$RbfxProject"" --scene Scenes/RenderingShowcase_0.xml" 0 'engine=rbfx'
}
if ($GodotProject) {
    Test-CeeLaunch 'godot' "--engine=godot --project ""$GodotProject""" 0 'engine=godot'
}
if ($FilamentScene) {
    Test-CeeLaunch 'filament' "--engine=filement --scene ""$FilamentScene""" 0 'engine=filament'
}
Write-Host "Logs in $work"
