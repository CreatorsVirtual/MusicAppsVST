@echo off
rem Removes the MusicApps VST3 plugins from C:\Program Files\Common Files\VST3 (needs admin).
rem Your songs keep their data; the plugins just won't load until reinstalled.
net session >nul 2>&1
if %errorlevel% neq 0 (
  powershell.exe -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
set "D=%CommonProgramFiles%\VST3"
echo This removes from %D%:
echo   ChopShop XT.vst3, ChordLab XT.vst3, STRATA-16.vst3, MPC Sample Companion.vst3, Crate Lab.vst3, ToneVocal.vst3
set /p OK=Type Y to continue:
if /i not "%OK%"=="Y" exit /b
for %%P in ("ChopShop XT" "ChordLab XT" "STRATA-16" "MPC Sample Companion" "Crate Lab" "ToneVocal") do (
  if exist "%D%\%%~P.vst3" ( rmdir /s /q "%D%\%%~P.vst3" && echo Removed %%~P.vst3 )
)
pause
