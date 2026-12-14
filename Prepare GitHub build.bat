@echo off
rem GitHub only runs workflows from .github\workflows. Run this once before pushing this folder to GitHub.
cd /d "%~dp0"
if not exist ".github\workflows" mkdir ".github\workflows"
copy /y "ci\build-vst3.yml" ".github\workflows\build-vst3.yml" >nul && echo Workflow ready: .github\workflows\build-vst3.yml
pause
