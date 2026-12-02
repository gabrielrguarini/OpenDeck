@echo off
setlocal
pushd "%~dp0"
if not exist out\spout-probe.exe call scripts\build-spout.cmd
if not exist out\spout-probe.exe exit /b 1
if "%~1"=="" (
  powershell -NoProfile -STA -ExecutionPolicy Bypass -File scripts\probe-powerpoint.ps1 -Arena -ChooseFile
) else (
  powershell -NoProfile -STA -ExecutionPolicy Bypass -File scripts\probe-powerpoint.ps1 -Arena -Presentation "%~f1"
)
if errorlevel 1 pause
