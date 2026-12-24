@echo off
setlocal
cd /d "%~dp0"
call "Play Asterfall.cmd" --directory %*
exit /b %ERRORLEVEL%
