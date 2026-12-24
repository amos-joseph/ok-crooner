# Builds the OK Crooner VST3 on Windows and copies it to a folder that Ableton Live can scan.
#
#   powershell -ExecutionPolicy Bypass -File .\build-windows.ps1
#
# Options: -InstallDir <folder>   where to put OK Crooner.vst3 (default: Documents\VST3)
#          -SkipTests             do not run the tests
#          -Release               also make the zip for a release, in the dist folder
param(
    [string]$InstallDir = (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'VST3'),
    [switch]$SkipTests,
    [switch]$Release
)
$ErrorActionPreference = 'Stop'
if ($Release -and $SkipTests) { throw 'A release must be tested. Leave out -SkipTests.' }
$source = $PSScriptRoot
# Built outside the project folder: shorter paths, and no clutter in the repository.
$build = Join-Path $env:LOCALAPPDATA 'RetroVox-build'

function Run([string]$what, [string]$exe, [string[]]$arguments) {
    Write-Host "`n== $what" -ForegroundColor Cyan
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { throw "$what failed (exit code $LASTEXITCODE). Copy the messages above and send them to Claude." }
}

# Find CMake: on PATH, or the copy that comes with Visual Studio.
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw 'Visual Studio was not found. Install it with the "Desktop development with C++" workload.' }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw 'Visual Studio is missing the "Desktop development with C++" workload. Add it in the Visual Studio Installer.' }
    $cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if (-not (Test-Path $cmake)) { throw 'Visual Studio is missing "C++ CMake tools for Windows". Add it in the Visual Studio Installer.' }
}
if (-not (Get-Command git -ErrorAction SilentlyContinue)) { throw 'Git is needed to download JUCE, and was not found.' }
$ctest = Join-Path (Split-Path $cmake) 'ctest.exe'

Run 'Configure (the first run downloads JUCE)' $cmake @('-S', $source, '-B', $build, '-A', 'x64', '-DRETROVOX_PLUGIN=ON')
Run 'Build' $cmake @('--build', $build, '--config', 'Release', '--parallel')
if (-not $SkipTests) { Run 'Test' $ctest @('--test-dir', $build, '-C', 'Release', '--output-on-failure', '--parallel', '4') }

$artefacts = Join-Path $build 'plugin\RetroVox_artefacts\Release'
$plugin = Join-Path $artefacts 'VST3\OK Crooner.vst3'
$target = Join-Path $InstallDir 'OK Crooner.vst3'
New-Item -ItemType Directory -Force $InstallDir | Out-Null
try { Copy-Item $plugin $InstallDir -Recurse -Force }
catch { throw "Could not copy the plugin to $target. Close Ableton Live and run this again. ($_)" }

# The plugin used to be called RetroVox. Both have the same plugin ID, so Live must not see the old copy too.
$old = Join-Path $InstallDir 'RetroVox.vst3'
if (Test-Path $old) {
    try { Remove-Item $old -Recurse -Force; Write-Host "Removed the old copy: $old" }
    catch { throw "Could not remove the old copy at $old. Close Ableton Live and run this again. ($_)" }
}

Write-Host "`nDone." -ForegroundColor Green
Write-Host "Plugin:     $target"
Write-Host "Standalone: $(Join-Path $artefacts 'Standalone\OK Crooner.exe')"
Write-Host "`nIn Live: Settings > Plug-Ins, turn on the VST3 custom folder and set it to:"
Write-Host "  $InstallDir"
if ($Release) { & (Join-Path $PSScriptRoot 'tools\package-windows.ps1') -Artefacts $artefacts -OutDir (Join-Path $source 'dist') }
