@echo off
setlocal
cd /d "%~dp0"
set "BLENDER=C:\Program Files\Blender Foundation\Blender 5.2\blender.exe"
if not exist "%BLENDER%" (
    echo [error] Blender 5.2 not found at %BLENDER%
    exit /b 1
)
"%BLENDER%" --background --factory-startup --disable-autoexec --python-exit-code 1 --python builder\build_all.py
exit /b %ERRORLEVEL%
