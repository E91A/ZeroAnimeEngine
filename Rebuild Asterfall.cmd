@echo off
setlocal
cd /d "%~dp0"
python -B builder\build_asterfall.py %*
exit /b %ERRORLEVEL%
