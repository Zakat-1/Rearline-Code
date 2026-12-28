@echo off
setlocal
cd /d "%~dp0"
set "GAME=%CD%\Releases\Windows\Rearline"
if not exist "%GAME%\Binaries\Win64\Rearline.exe" goto missing
if not exist "%GAME%\Content\Paks\Rearline-Windows.utoc" goto missing
start "" /D "%GAME%\Binaries\Win64" "%GAME%\Binaries\Win64\Rearline.exe" /Game/Rearline/RL_Daylight -dx12 -sm6 -windowed -ResX=1920 -ResY=1080 -nosplash -NoAnalytics %*
exit /b %errorlevel%
:missing
  echo Build the game and its assets with Tools\Package.ps1
  pause
  exit /b 1
