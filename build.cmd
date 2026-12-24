@echo off
setlocal
cd /d "%~dp0"

set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" (
    echo [error] vcvars64.bat not found at %VCVARS%
    exit /b 1
)
call "%VCVARS%" >nul || exit /b 1

if not exist "build\obj" mkdir "build\obj"

rem Keep Shader Model 5 builds usable without the Windows SDK DXC tool.
set "DXC=%WindowsSdkDir%bin\%WindowsSDKVersion%x64\dxc.exe"
if exist "%DXC%" (
    if not exist "build\dxr" mkdir "build\dxr"
    for %%S in (cs_rt_shadow cs_rt_gi_refl) do (
        "%DXC%" -nologo -O3 -WX -T cs_6_5 -E %%S -DZA_DXR=1 -Fo "build\dxr\%%S.v2.dxil" shaders\rt_trace.hlsl || exit /b 1
    )
) else (
    echo [warning] DXC unavailable. Only Shader Model 5 shaders can be rebuilt.
    if /I "%~1"=="shaders" exit /b 1
)
if /I "%~1"=="shaders" exit /b 0

set "OPT=/O2 /fp:fast /arch:AVX2 /DNDEBUG"
if /I "%~1"=="debug" set "OPT=/Od /Zi /D_DEBUG"
set "OUTPUT=build\ZeroAnimeEngine.exe"
set "SOURCES=src\*.c"
if /I "%~1"=="tour" (
    set "OUTPUT=build\AsterfallTour.exe"
    set "SOURCES=src\za_*.c tools\asterfall_tour.c"
)
if /I "%~1"=="test" (
    set "OPT=%OPT% /DZA_VALIDATE_GPU"
    set "OUTPUT=build\ZeroAnimeTests.exe"
    set "SOURCES=src\za_*.c tests\test_engine.c"
)

cl.exe /nologo /std:c11 /W4 /WX /MP /utf-8 %OPT% ^
    /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /DNOMINMAX ^
    /Iinclude ^
    /Fo:build\obj\ /Fd:build\obj\ ^
    /Fe:%OUTPUT% ^
    %SOURCES% ^
    /link /SUBSYSTEM:CONSOLE /DELAYLOAD:D3DCOMPILER_47.dll /DELAY:UNLOAD delayimp.lib ^
    d3d12.lib dxgi.lib dxguid.lib d3dcompiler.lib winmm.lib ws2_32.lib user32.lib gdi32.lib ole32.lib uuid.lib psapi.lib

if errorlevel 1 exit /b 1
rem Stage portable bytecode at build time to keep the first local game launch fast.
if "%~1"=="" "%OUTPUT%" --bake-shaders
if /I "%~1"=="test" "%OUTPUT%"
exit /b %ERRORLEVEL%
