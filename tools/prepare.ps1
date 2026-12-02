<#
RecompLauncher's setup step for AfroSamuraiRecomp (recomplauncher.com).

The launcher unpacks AfroSamuraiRecomp-v<version>-Windows-x64.zip into the
game's folder and runs prepare.bat at its top, which runs this script. It
builds the game there from the player's own disc with tools\install.ps1
-Prepare: no window, no questions, progress lines for the launcher.

Arguments, as the zip's recomplauncher.json passes them:
  --dir=<folder>           the game's folder (default: the folder above src\)
  --game=<iso or folder>   the player's disc image, or the folder extracted from
                           it. Left out when the launcher rebuilds from the game
                           files a previous build kept.
  --accept-msvc-license    the player ticked the Microsoft license on the setup
                           screen. Never passed by anything else.
  --delete-build-files     delete the toolchain and build files afterwards.
                           Without it they stay, so the next update only
                           compiles what changed.

Not needed outside RecompLauncher: use AfroSamuraiRecomp-setup-v<version>.exe or install.bat.
#>
$ErrorActionPreference = 'Stop'
# The launcher reads the output as UTF-8; Windows PowerShell would write the
# OEM code page, so a disc or folder name with accents would come out garbled.
try { [Console]::OutputEncoding = New-Object Text.UTF8Encoding $false } catch { }
$dir = ''
$game = ''
$accept = $false
$delete = $false
foreach ($a in $args) {
  $s = [string]$a
  if ($s -like '--dir=*') { $dir = $s.Substring(6) }
  elseif ($s -like '--game=*') { $game = $s.Substring(7) }
  elseif ($s -eq '--accept-msvc-license') { $accept = $true }
  elseif ($s -eq '--delete-build-files') { $delete = $true }
  else {
    [Console]::Out.WriteLine("Unknown argument for the setup step: $s")
    exit 2
  }
}
$src = Split-Path -Parent $PSScriptRoot
if (-not $dir) { $dir = Split-Path -Parent $src }
$p = @{
  Prepare = $true
  InstallDir = $dir.Trim().Trim('"')
  LocalTree = $src
  Language = 'en'
}
$game = $game.Trim().Trim('"')
if ($game) {
  if (Test-Path -LiteralPath $game -PathType Container) { $p.GameDataDir = $game } else { $p.Iso = $game }
}
if ($accept) { $p.AcceptMsvcLicense = $true }
if ($delete) { $p.CleanupAfterInstall = $true } else { $p.KeepBuildFiles = $true }
try {
  & (Join-Path $PSScriptRoot 'install.ps1') @p
  exit $LASTEXITCODE
} catch {
  [Console]::Out.WriteLine($_.Exception.Message)
  exit 1
}
