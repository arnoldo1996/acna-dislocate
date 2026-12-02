# DISLOCATE - build helper
# Usage:
#   .\scripts\build.ps1                 # Release VST3 + Standalone
#   .\scripts\build.ps1 -Tests          # also build the DSP smoke test
#   .\scripts\build.ps1 -Config Debug
#   .\scripts\build.ps1 -Clean

[CmdletBinding()]
param(
    [switch]$Tests,
    [switch]$Clean,
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [string]$BuildDir = "build"
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$buildPath = Join-Path $root $BuildDir

function Find-CMake {
    $onPath = Get-Command cmake -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vsPath = & $vswhere -latest -products * -property installationPath
        if ($vsPath) {
            $bundled = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
            if (Test-Path $bundled) { return $bundled }
        }
    }

    throw "cmake.exe not found. Install CMake or the Visual Studio C++ workload."
}

function Find-VcVars {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vsPath = & $vswhere -latest -products * -property installationPath
        if ($vsPath) {
            $candidate = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
            if (Test-Path $candidate) { return $candidate }
        }
    }

    return $null
}

$cmake = Find-CMake
$vcvars = Find-VcVars

if ($Clean -and (Test-Path $buildPath)) {
    Write-Host "Removing $buildPath"
    Remove-Item $buildPath -Recurse -Force
}

$configure = @(
    "-S", "`"$root`"",
    "-B", "`"$buildPath`"",
    "-G", "Ninja",
    "-DCMAKE_BUILD_TYPE=$Config"
)

if ($Tests) {
    $configure += "-DDISLOCATE_BUILD_TESTS=ON"
}

$command = ""
if ($vcvars) {
    $command += "call `"$vcvars`" >nul && "
}

$command += "`"$cmake`" $($configure -join ' ') && `"$cmake`" --build `"$buildPath`" --parallel"

Write-Host "Configuring and building DISLOCATE ($Config)..." -ForegroundColor Cyan
cmd /c $command

if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE"
}

Write-Host ""
Write-Host "Build complete." -ForegroundColor Green
Write-Host "  VST3       : $buildPath\DISLOCATE_artefacts\$Config\VST3\ACNA DISLOCATE.vst3"
Write-Host "  Standalone : $buildPath\DISLOCATE_artefacts\$Config\Standalone\ACNA DISLOCATE.exe"

if ($Tests) {
    Write-Host "  DSP test   : $buildPath\DislocateDspTest_artefacts\$Config\DislocateDspTest.exe"
}
