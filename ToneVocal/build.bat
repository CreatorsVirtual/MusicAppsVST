@echo off
setlocal
rem ToneVocal build helper (Windows, 64-bit). Run from this folder.
rem For the automatic copy into C:\Program Files\Common Files\VST3, run this from an Administrator prompt.

echo === Environment audit ===
where cmake >nul 2>nul && (cmake --version | findstr /i "version") || echo [missing] CMake 3.22+  -> https://cmake.org/download/
where git   >nul 2>nul && (git --version) || echo [missing] Git -> https://git-scm.com/download/win  (needed to fetch JUCE)

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property displayName`) do echo Found: %%i
) else (
    echo [missing] Visual Studio with "Desktop development with C++" -> https://visualstudio.microsoft.com/downloads/
)
echo.

echo === Configure ===
cmake -S . -B build -A x64 %*
if errorlevel 1 goto :fail

echo === Build (Release) ===
cmake --build build --config Release --parallel
if errorlevel 1 goto :fail

echo.
echo Built bundle: %~dp0build\ToneVocal_artefacts\Release\VST3\ToneVocal.vst3
echo Installed (if permitted): %CommonProgramFiles%\VST3\ToneVocal.vst3
exit /b 0

:fail
echo Build failed. See output above.
exit /b 1
