@echo off
setlocal
cd /d "%~dp0"
if not exist "assets\scenes\asterfall.zascene" (
    call "Rebuild Asterfall.cmd" || exit /b 1
)
python -B builder\asterfall_glb.py || exit /b 1
if not defined BLENDER set "BLENDER=C:\Program Files\Blender Foundation\Blender 5.2\blender.exe"
if not exist "%BLENDER%" (
    echo [warning] Created the GLB only. Set BLENDER to your blender.exe to export the .blend file.
    exit /b 0
)
"%BLENDER%" --background --factory-startup --disable-autoexec --python-exit-code 1 --python builder\asterfall_blender.py || exit /b 1
"%BLENDER%" --background --factory-startup --disable-autoexec --python-exit-code 1 --python builder\asterfall_blender.py -- --check
exit /b %ERRORLEVEL%
