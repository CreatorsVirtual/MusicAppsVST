@echo off
setlocal
rem Local build (alternative to the GitHub workflow). Needs Visual Studio 2022 "Desktop development with C++",
rem CMake 3.22+ and Git. Output goes to ..\..\ (D:\MusicApps\VST3) when run from D:\MusicApps\VST3\Source\MusicAppsVST.
cd /d "%~dp0"

where cmake >nul 2>nul || (echo [missing] CMake: https://cmake.org/download/ & exit /b 1)
where git   >nul 2>nul || (echo [missing] Git: https://git-scm.com/download/win & exit /b 1)

set "NUGET=%~dp0build\nuget"
if not exist "%NUGET%\Microsoft.Web.WebView2.1.0.2903.40\build\native\include\WebView2.h" (
  echo Downloading WebView2 SDK...
  powershell -NoProfile -Command "New-Item -ItemType Directory -Force -Path '%NUGET%' | Out-Null; Invoke-WebRequest 'https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.2903.40' -OutFile '%NUGET%\wv2.zip'; Expand-Archive '%NUGET%\wv2.zip' -DestinationPath '%NUGET%\Microsoft.Web.WebView2.1.0.2903.40' -Force" || exit /b 1
)

cmake -S . -B build -A x64 "-DJUCE_WEBVIEW2_PACKAGE_LOCATION=%NUGET%" || goto :fail
cmake --build build --config Release --parallel || goto :fail

set "OUT=%~dp0..\.."
for /d /r build %%D in (*.vst3) do (
  echo %%D | findstr /i "\\Release\\VST3\\" >nul && (
    echo Copying %%~nxD to %OUT%
    if exist "%OUT%\%%~nxD" rmdir /s /q "%OUT%\%%~nxD"
    xcopy "%%D" "%OUT%\%%~nxD\" /e /i /q /y >nul
  )
)
echo Done. Now run "%OUT%\Install VST3 Plugins.bat".
exit /b 0
:fail
echo Build failed - see above.
exit /b 1
