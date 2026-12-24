@echo off
setlocal
cd /d "%~dp0"
call "Play Shiomi.cmd" --directory %*
exit /b %ERRORLEVEL%
