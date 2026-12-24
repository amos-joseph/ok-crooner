# Puts the release download together. build-windows.ps1 -Release calls this after building and testing.
param(
    [Parameter(Mandatory)][string]$Artefacts,   # the folder that holds VST3 and Standalone
    [Parameter(Mandatory)][string]$OutDir
)
$ErrorActionPreference = 'Stop'
$source = Split-Path $PSScriptRoot
$version = [regex]::Match((Get-Content (Join-Path $source 'CMakeLists.txt') -Raw), 'project\(RetroVox VERSION ([0-9.]+)').Groups[1].Value
if (-not $version) { throw 'Could not read the version from CMakeLists.txt.' }

# The license requires the exact source of what is shipped, so only package what is committed.
$changes = git -C $source status --porcelain
if ($LASTEXITCODE -ne 0) { throw 'Could not read the state of the Git repository.' }
if ($changes) { throw "There are uncommitted changes. Commit or undo them first:`n$($changes -join "`n")" }
$commit = git -C $source rev-parse HEAD

$name = "OK-Crooner-$version-Windows"
$stage = Join-Path ([IO.Path]::GetTempPath()) "$name-$([guid]::NewGuid().ToString('N'))"
$top = Join-Path $stage 'OK Crooner'
New-Item -ItemType Directory -Force $top, $OutDir | Out-Null
try {
    Copy-Item (Join-Path (Join-Path $Artefacts 'VST3') 'OK Crooner.vst3') $top -Recurse
    Copy-Item (Join-Path (Join-Path $Artefacts 'Standalone') 'OK Crooner.exe') $top
    Copy-Item (Join-Path (Join-Path $source 'docs') 'guide.html') (Join-Path $top 'Guide.html')
    Copy-Item (Join-Path $source 'LICENSE') (Join-Path $top 'LICENSE.txt')
    Copy-Item (Join-Path (Join-Path $source 'licenses') 'THIRD_PARTY_LICENSES.txt') $top
    @("OK Crooner $version", '',
      'This program is free software under the GNU Affero General Public License, version 3 (LICENSE.txt).',
      'It comes with no warranty.', '', 'The source code of this exact version:',
      "https://github.com/amos-joseph/ok-crooner/tree/$commit", '',
      'It downloads JUCE 9.0.7 when it is built: https://github.com/juce-framework/JUCE') |
        Set-Content (Join-Path $top 'SOURCE.txt') -Encoding ASCII
    $zip = Join-Path $OutDir "$name.zip"
    if (Test-Path $zip) { Remove-Item $zip }
    Compress-Archive $top $zip
}
finally { Remove-Item $stage -Recurse -Force }

# Open it again to be sure that everything is inside.
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($zip)
try { $inside = $archive.Entries | ForEach-Object { $_.FullName -replace '\\', '/' } } finally { $archive.Dispose() }
foreach ($want in 'OK Crooner.exe', 'Guide.html', 'LICENSE.txt', 'THIRD_PARTY_LICENSES.txt', 'SOURCE.txt', 'OK Crooner.vst3/Contents/x86_64-win/OK Crooner.vst3') {
    if ($inside -notcontains "OK Crooner/$want") { throw "$want is missing from the zip." }
}
Write-Host "`nRelease: $zip" -ForegroundColor Green
Write-Host "SHA-256: $((Get-FileHash $zip -Algorithm SHA256).Hash.ToLower())"
