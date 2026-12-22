# SPDX-License-Identifier: Apache-2.0 OR MIT
# The probe receives the complete editor command line as one argument.
# Pass an explicit Windows command line to preserve embedded quotes in Windows PowerShell 5.
param(
    [string]$Probe,
    [string]$Bin,
    [string]$Options,
    [string]$Log,
    [string]$Marker,
    [string]$Engine
)
$ErrorActionPreference = 'Stop'
$arguments = '"{0}" "{1}" "{2}" "{3}" "{4}"' -f $Bin, $Options.Replace('"', '\"'), $Log, $Marker, $Engine
$process = Start-Process -FilePath $Probe -ArgumentList $arguments -Wait -PassThru -WindowStyle Hidden
if ($process.ExitCode -ne 0) {
    throw "$Engine desktop probe failed with exit code $($process.ExitCode). See $Log"
}
