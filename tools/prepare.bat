@echo off
rem RecompLauncher setup step: builds the game in this folder from your own disc.
rem It sits at the top of AfroSamuraiRecomp-v*-Windows-x64.zip as prepare.bat.
rem Outside RecompLauncher, use AfroSamuraiRecomp-setup-v*.exe or install.bat instead.
rem Arguments go to src\tools\prepare.ps1 untouched (disc paths have spaces, commas and brackets).
reg query "HKCU\Software\Wine" >nul 2>&1
if not errorlevel 1 goto wine
reg query "HKLM\Software\Wine" >nul 2>&1
if not errorlevel 1 goto wine
powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%~dp0src\tools\prepare.ps1" %*
exit /b %errorlevel%
:wine
echo This is the Windows download. On Linux or Steam Deck, use the Linux-Proton Easy Setup archive.
echo For the standalone installer, use install.sh or the Linux .desktop download.
echo https://github.com/LomoXSoft/AfroSamuraiRecomp#linux-and-steam-deck-easy-setup-experimental
exit /b 1
