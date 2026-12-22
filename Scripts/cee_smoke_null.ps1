# Run the isolated desktop smoke with real document assertions and graceful shutdown.
param([string]$BuildDir = (Join-Path $PSScriptRoot '../build/windows'), [string]$Config = 'profile')
$ErrorActionPreference = 'Stop'
& ctest --test-dir $BuildDir -C $Config --output-on-failure --no-tests=error -R '^(session|documents)$'
exit $LASTEXITCODE
