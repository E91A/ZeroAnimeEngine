@echo off
setlocal
cd /d "%~dp0"
if not exist "assets\scenes\asterfall.zascene" (
    python -B builder\build_asterfall.py || exit /b 1
)
call "Play ZeroAnime.cmd" --scene assets/scenes/asterfall.zascene %*
