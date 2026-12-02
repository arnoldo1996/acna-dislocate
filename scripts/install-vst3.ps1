# DISLOCATE - install/update the built VST3 bundle in the shared VST3 folder
#
# Copies:
#   build\DISLOCATE_artefacts\Release\VST3\ACNA DISLOCATE.vst3
# to:
#   C:\Program Files\Common Files\VST3\ACNA DISLOCATE.vst3
#
# If a DAW currently has the plugin loaded, Windows locks the DLL. Close the DAW
# (the script reports which process holds it) and run again.

[CmdletBinding()]
param(
    [string]$Vst3Root = (Join-Path $env:ProgramFiles "Common Files\VST3")
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$source = Join-Path $root "build\DISLOCATE_artefacts\Release\VST3\ACNA DISLOCATE.vst3"
$destination = Join-Path $Vst3Root "ACNA DISLOCATE.vst3"
$destinationDll = Join-Path $destination "Contents\x86_64-win\ACNA DISLOCATE.vst3"

if (-not (Test-Path $source)) {
    throw "Built plugin not found at $source. Run .\scripts\build.ps1 first."
}

if (-not (Test-Path $Vst3Root)) {
    throw "VST3 folder not found at $Vst3Root."
}

# Refuse to touch a bundle that is currently loaded; the DLL is locked.
if (Test-Path $destinationDll) {
    try {
        $stream = [System.IO.File]::Open($destinationDll,
                                         [System.IO.FileMode]::Open,
                                         [System.IO.FileAccess]::ReadWrite,
                                         [System.IO.FileShare]::None)
        $stream.Close()
    }
    catch {
        Write-Host ""
        Write-Host "DISLOCATE is currently loaded by a host application." -ForegroundColor Yellow
        Write-Host "Windows locks the DLL while it is in use, so it cannot be replaced." -ForegroundColor Yellow
        Write-Host ""
        Write-Host "Close the host application (the process below), then run this script again:"
        Write-Host ""
        & tasklist /m ACNA DISLOCATE.vst3
        Write-Host ""
        throw "Update aborted: plugin in use."
    }
}

try {
    if (Test-Path $destination) {
        Remove-Item $destination -Recurse -Force
    }

    Copy-Item $source $destination -Recurse -Force
}
catch {
    throw "Could not write to $Vst3Root. Run this script from an elevated PowerShell session. ($($_.Exception.Message))"
}

$installedDll = Join-Path $destination "Contents\x86_64-win\ACNA DISLOCATE.vst3"
$version = (Get-Item $installedDll).VersionInfo.FileVersion

Write-Host ""
Write-Host "Installed: $destination" -ForegroundColor Green
Write-Host "Version  : $version" -ForegroundColor Green
