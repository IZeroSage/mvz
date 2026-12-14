@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
title Magic VZ Zombies - Windows x64
set "UE=%~1"
if not defined UE set "UE=%UE_5_8%"
if not defined UE for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.8" /v InstalledDirectory /reg:64 2^>nul') do if "%%A"=="REG_SZ" set "UE=%%B"
if not defined UE set "UE=%ProgramFiles%\Epic Games\UE_5.8"
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" goto missing
set "PY=%UE%\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
if not exist "%PY%" goto missing
"%PY%" -I -B Tools\Release\package.py windows --engine "%UE%\Engine"
if errorlevel 1 goto failed
echo.
echo Ready: Saved\Release\Magic-VZ-Zombies-Windows-x64.zip
pause
exit /b 0

:missing
echo Cannot find Unreal Engine 5.8 and its bundled Python.
echo Drag the UE_5.8 installation folder onto Build-Windows.cmd to select it.
:failed
echo Build failed. See the messages above. Do not send an older ZIP.
pause
exit /b 1
