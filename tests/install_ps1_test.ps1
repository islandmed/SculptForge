# install/install.ps1 without the network or an install: the downloads and the installer are stand-ins, the script is the real one.
# SPDX-License-Identifier: GPL-3.0-or-later
# Run by ctest with every PowerShell the machine has (Windows PowerShell 5.1 and PowerShell 7 differ here):
#   powershell -NoProfile -ExecutionPolicy Bypass -File tests/install_ps1_test.ps1
$ErrorActionPreference = 'Stop'
$script = [scriptblock]::Create((Get-Content -Raw (Join-Path (Join-Path (Split-Path $PSScriptRoot) 'install') 'install.ps1')))
$work = Join-Path ([IO.Path]::GetTempPath()) ("sf-install-test-" + [guid]::NewGuid())
New-Item -ItemType Directory -Force $work | Out-Null
$env:TEMP = $env:TMP = $env:TMPDIR = $work # (everything it writes stays in here, the script's own temp folder too)
$env:LOCALAPPDATA = Join-Path $work 'local'
New-Item -ItemType Directory -Force $env:LOCALAPPDATA | Out-Null
$name = 'SculptForge-0.0.1-windows-x86_64'
$version = 'v0.0.1'
$failures = 0
function Check([bool]$ok, [string]$what) {
  if ($ok) { Write-Host "ok: $what" } else { Write-Host "FAILED: $what"; $script:failures++ }
}

# The release: a stand-in installer and the portable zip.
$release = Join-Path $work 'release'
$content = Join-Path (Join-Path $release $name) 'bin'
New-Item -ItemType Directory -Force $content | Out-Null
Set-Content (Join-Path $content 'sculptforge.exe') 'app'
Set-Content (Join-Path $content 'portable.txt') ''
Set-Content (Join-Path $release "$name.exe") 'installer'
Compress-Archive (Join-Path $release $name) (Join-Path $release "$name.zip")
$sha = [Security.Cryptography.SHA256]::Create()
$good = ("$name.exe", "$name.zip" | ForEach-Object {
    [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes((Join-Path $release $_)))).Replace('-', '').ToLower() + '  ' + $_ }) -join "`n"
$global:sums = $good

# As GitHub answers: SHA256SUMS.txt is application/octet-stream, so without -OutFile .Content is bytes, not text.
function Invoke-WebRequest([Parameter(Position = 0)][string]$Uri, [string]$OutFile, [switch]$UseBasicParsing) {
  $file = $Uri.Split('/')[-1]
  $bytes = if ($file -eq 'SHA256SUMS.txt') { [Text.Encoding]::ASCII.GetBytes($global:sums + "`n") }
           else { [IO.File]::ReadAllBytes((Join-Path $release $file)) }
  if ($OutFile) { [IO.File]::WriteAllBytes($OutFile, $bytes) } else { [pscustomobject]@{ Content = $bytes } }
}
function Start-Process($FilePath, [switch]$Wait) { $global:started += @([IO.Path]::GetFileName($FilePath)) }
# (as in a Windows PowerShell that inherited PowerShell 7's module path: the script has to do without it)
function Get-FileHash { throw 'Get-FileHash is not there' }
function Expand-Archive { throw 'Expand-Archive does not work there' }
# (the Start menu shortcut: made nowhere)
function New-Object([Parameter(Position = 0)]$TypeName, [Parameter(Position = 1)]$ArgumentList, $Property, $ComObject) {
  if (-not $ComObject) { return Microsoft.PowerShell.Utility\New-Object @PSBoundParameters } # (everything else as it is)
  $shortcut = [pscustomobject]@{ TargetPath = '' } | Add-Member -PassThru ScriptMethod Save { }
  [pscustomobject]@{ Shortcut = $shortcut } | Add-Member -PassThru ScriptMethod CreateShortcut { param($path) $this.Shortcut }
}
function Run([hashtable]$with = @{}) { # -> the error, or ''
  $global:started = @()
  try { & $script -Version $version @with | Out-Null; return '' } catch { return "$_" }
}

try {
  Write-Host "PowerShell $($PSVersionTable.PSVersion)"
  $installed = Join-Path $env:LOCALAPPDATA 'SculptForge'
  # (the portable install makes a Start menu shortcut: Windows only)
  $portable = [Environment]::GetFolderPath('Programs') -ne ''

  $e = Run
  Check ($e -eq '' -and "$global:started" -eq "$name.exe") "the installer starts when its checksum matches ($e)"
  if ($portable) {
    $e = Run @{ Portable = $true }
    Check ($e -eq '' -and (Test-Path (Join-Path $installed 'bin/sculptforge.exe'))) "the portable zip is installed when its checksum matches ($e)"
    New-Item -ItemType Directory -Force (Join-Path $work "sculptforge-0.0.1/$name/bin") | Out-Null
    Set-Content (Join-Path $work "sculptforge-0.0.1/$name/bin/sculptforge.exe") 'left by a stopped run'
    $e = Run @{ Portable = $true }
    Check ($e -eq '' -and (Get-Content (Join-Path $installed 'bin/sculptforge.exe')) -eq 'app') "a second install over the first, after a stopped run ($e)"
    Check ((Test-Path $installed) -and -not (Test-Path (Join-Path $installed 'bin/portable.txt'))) 'its settings stay per user'
    Remove-Item -Recurse -Force $installed -ErrorAction SilentlyContinue
  }

  $wrong = @{
    'a wrong checksum'               = ($good -replace '(?m)^[0-9a-f]{64}', ('0' * 64))
    'a file that is not in the list' = ($good -replace [regex]::Escape($name), 'SculptForge-0.0.2-windows-x86_64')
    'an empty list'                  = ''
    'a line without a checksum'      = "  $name.exe`n  $name.zip"
  }
  foreach ($case in $wrong.Keys) {
    $global:sums = $wrong[$case]
    $e = Run
    Check ($e -match 'SHA256SUMS|checksum mismatch' -and $global:started.Count -eq 0) "${case}: the installer is not started ($e)"
    if ($portable) {
      $e = Run @{ Portable = $true }
      Check ($e -match 'SHA256SUMS|checksum mismatch' -and -not (Test-Path $installed)) "${case}: the zip is not installed ($e)"
    }
  }
} finally {
  Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
  Remove-Item -Recurse -Force (Join-Path ([IO.Path]::GetTempPath()) 'sculptforge-0.0.1') -ErrorAction SilentlyContinue
}
if ($failures) { Write-Host "$failures failed"; exit 1 }
Write-Host 'all passed'
exit 0
