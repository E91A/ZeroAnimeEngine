@echo off
setlocal
cd /d "%~dp0"
if not exist "build\ZeroAnimeEngine.exe" (
    call build.cmd || exit /b 1
)
start "" "build\ZeroAnimeEngine.exe" %*
