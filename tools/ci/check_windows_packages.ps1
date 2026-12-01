# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
# What every Windows installer and .zip must pass, unsigned (packages.yml job windows) or signed (windows-sign.yml, which makes
# them again from signed exes): product name and version on the installer, the update-check page, a silent install that writes
# the default bin\installer.json and an uninstall that removes it, and portable.txt beside sculptforge.exe in the .zip.
#   ./tools/ci/check_windows_packages.ps1 -Dir build [-Nsi build\_CPack_Packages\win64\NSIS\project.nsi] [-Version X.Y.Z]
# (-Version when there is no build\CMakeCache.txt to read it from: windows-sign.yml)
param([Parameter(Mandatory)][string]$Dir, [string]$Nsi, [string]$Version = '')
$ErrorActionPreference = 'Stop'
$installer = (Get-ChildItem (Join-Path $Dir 'SculptForge-*-windows-*.exe')).FullName
$zip = (Get-ChildItem (Join-Path $Dir 'SculptForge-*-windows-*.zip')).FullName
if (@($installer).Count -ne 1 -or @($zip).Count -ne 1) { throw "expected one installer and one .zip in $Dir" }
& "$PSScriptRoot/check_pe_metadata.ps1" -Path $installer -Version $Version
if ($Nsi) {
    if (-not (Select-String -Path $Nsi -Pattern 'Page custom SfUpdatePage' -Quiet)) { throw 'the installer has no update-check page (CPACK_NSIS_PAGE_COMPONENTS, CMakeLists.txt)' }
}
$tmp = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { [IO.Path]::GetTempPath() }
$dir = Join-Path $tmp 'sf-installed'
$p = Start-Process $installer -ArgumentList '/S', "/D=$dir" -Wait -PassThru
if ($p.ExitCode -ne 0) { throw "silent install exited $($p.ExitCode)" }
$j = Get-Content "$dir\bin\installer.json" -Raw | ConvertFrom-Json
if ($j.check_updates -ne $true) { throw "installer.json after a silent install: $($j | ConvertTo-Json -Compress) (want check_updates true)" }
if (Test-Path "$dir\bin\portable.txt") { throw 'the installer wrote bin\portable.txt: an install must stay per-user' }
$u = Start-Process "$dir\Uninstall.exe" -ArgumentList '/S', "_?=$dir" -Wait -PassThru
if ($u.ExitCode -ne 0) { throw "silent uninstall exited $($u.ExitCode)" }
if (Test-Path "$dir\bin\installer.json") { throw 'the uninstaller left bin\installer.json behind' }
python -c "import sys,zipfile; n=zipfile.ZipFile(sys.argv[1]).namelist(); sys.exit(0 if any(x.endswith('/bin/portable.txt') for x in n) else 1)" $zip
if ($LASTEXITCODE -ne 0) { throw "the .zip has no bin/portable.txt" }
Write-Host "windows packages ok: $(Split-Path $installer -Leaf), $(Split-Path $zip -Leaf)"
