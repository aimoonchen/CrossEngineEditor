# Run from a VS x64 developer prompt after the profile build.
param(
    [string]$Bin = (Join-Path $PSScriptRoot '../build/windows/bin/profile'),
    [switch]$Documents,
    [string]$RbfxProject,
    [string]$GodotProject,
    [string]$FilamentScene,
    [string]$VerifyScene,
    [string]$ExpectedNodes
)

$ErrorActionPreference = 'Stop'
$Bin = (Resolve-Path $Bin).Path
$code = (Resolve-Path (Join-Path $PSScriptRoot '../Code/Editor')).Path
$work = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ("cee-luban-" + [guid]::NewGuid()))
$env:PATH = "$Bin;$env:PATH"
$env:QT_FORCE_STDERR_LOGGING = '1'
$test = Join-Path $work 'LubanRuntimeTests.exe'
$scene = Join-Path $work 'scene.lbp'
& cl.exe /nologo /std:c++latest /EHsc /MD /utf-8 "/I$code/Source" "$code/Tests/LubanRuntimeTests.cpp" "/Fo$work/test.obj" "/Fe$test"
if ($LASTEXITCODE) { throw "Could not compile Luban tests" }
if ($VerifyScene -or $ExpectedNodes) {
    if (!$VerifyScene -or !$ExpectedNodes) { throw 'Specify both -VerifyScene and -ExpectedNodes' }
    $inputScene = (Resolve-Path -LiteralPath $VerifyScene).Path
    $manifest = (Resolve-Path -LiteralPath $ExpectedNodes).Path
    $before = (Get-FileHash -LiteralPath $inputScene).Hash
    & $test --verify $inputScene $manifest
    if ($LASTEXITCODE -or $before -ne (Get-FileHash -LiteralPath $inputScene).Hash) {
        throw "Native read-only check failed for $inputScene"
    }
    return
}
# Legacy CEE v1 Transform-only scene (three nodes, no persistent keys).
$legacy = Join-Path $work 'legacy.lbp'
[IO.File]::WriteAllBytes($legacy, [Convert]::FromBase64String("TEJBUAIAAACh4xEFiefTBQEAAAAzjhr6KgAAAAAAAAAAAAAAM8ysRAAAAABAAAAAQAAAAAcBAAAAAAAAQAAAAAMAAAABAAAAAwAAAHgAAAAbAAAAAAAAAP////8AAAAAAAAAAAAAAAAJAAAAAQAAAAEAAAATAAAAAAAAAAAAAADTWYedsRo0GwEAAAADAAAAAAAAAAAAAAAoAAAAAQAAACgAAAAoAAAAAgAAAFAAAAAoAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAACAPwAAgD8AAIA/AACAPwAAgD8AAABAAABAwAAAAAAAAAAAAAAAAAAAgD8AAABAAAAAQAAAAEAAAIA/AAAAQAAAQMAAAAAAAAAAAAAAAAAAAIA/AAAAQAAAAEAAAABABQAAAFNjZW5lBgAAAFBhcmVudAQAAABOb2Rl"))
$expected = Join-Path $work 'nodes.txt'
& $test --generate $scene $expected $legacy
if ($LASTEXITCODE) { throw "Native Luban round trip failed" }
& $test --verify $scene $expected
if ($LASTEXITCODE) { throw "Native Luban read-only check failed" }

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
        [string]$Engine = $Name, [int]$Nodes = 3) {
    $oldRoot = $env:CEE_USER_ROOT
    try {
        $env:CEE_USER_ROOT = Join-Path $work ("user-$Name-" + [guid]::NewGuid())
        Invoke-CeeLaunch $Name $Options $ExpectedCode $Marker $Engine $Nodes
    } finally {
        $env:CEE_USER_ROOT = $oldRoot
    }
}

function Invoke-CeeLaunch([string]$Name, [string]$Options, [int]$ExpectedCode, [string]$Marker,
        [string]$Engine, [int]$Nodes) {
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
        if ($Engine -eq 'luban' -and (!$log.Contains('CEE Luban viewport ready') -or
                !$log.Contains('CEE Luban first present completed.') -or !$log.Contains("Luban mirrored $Nodes nodes."))) {
            throw "Missing Luban D3D12 viewport, see $err"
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
        if ($Engine -eq 'luban' -and (!$log.Contains("Cannot initialize engine 'luban'") -or
                [regex]::Matches($log, 'CEE session ').Count -ne 1 -or
                $log -notmatch 'CEE session luban starts=1 stops=1 frames=0 violations=0')) {
            throw "Failed initialization did not release the Luban session, see $err"
        }
        Write-Host "PASS $Name"
    } finally {
        if (!$process.HasExited) { $process.Kill() }
    }
}

$before = (Get-FileHash -LiteralPath $scene).Hash
Test-CeeLaunch 'default' '' 0 'CrossEngineEditor engine=' luban 1
Test-CeeLaunch 'project' "--project=""$work""" 0 'CrossEngineEditor engine=' luban 1
Test-CeeLaunch 'scene' "--scene=""$scene""" 0 'CrossEngineEditor engine=' luban
Test-CeeLaunch 'projectScene' "--project ""$work"" --scene scene.lbp" 0 'CrossEngineEditor engine=' luban
Test-CeeLaunch 'luban' "--engine=luban --project ""$work"" --scene scene.lbp" 0 'CEE Luban first present completed.'
Test-CeeLaunch 'compat' "--backend Luban --project ""$work"" --scene scene.lbp" 0 'CEE Luban first present completed.' luban
if ($before -ne (Get-FileHash -LiteralPath $scene).Hash) { throw "Startup changed $scene" }
Test-CeeLaunch 'invalid' '--engine=unknown' 2 ''
Test-CeeLaunch 'o3de' '--engine=o3de' 2 ''
Test-CeeLaunch 'duplicate' '--engine=luban --engine=luban' 2 ''
Test-CeeLaunch 'conflict' '--engine=luban --backend null' 2 ''
Test-CeeLaunch 'missing' '--engine=' 2 ''
Test-CeeLaunch 'missingBackend' '--backend' 2 ''
Test-CeeLaunch 'badScene' "--engine=luban --project ""$work"" --scene missing.lbp" 2 '' luban
Test-CeeLaunch 'badDefault' "--project ""$work"" --scene missing.lbp" 2 '' luban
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
Write-Host "Logs and test product in $work"
