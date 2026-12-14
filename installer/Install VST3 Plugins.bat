@echo off
rem Installs the MusicApps VST3 plugins for Studio One 5 (needs admin: writes to Program Files).
rem Close Studio One first.
net session >nul 2>&1
if %errorlevel% neq 0 (
  echo Asking for administrator rights...
  powershell.exe -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1"
