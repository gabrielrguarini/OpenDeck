@echo off
setlocal
pushd "%~dp0.."
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "toolchain=%%i"
if not defined toolchain (
  echo MSVC x64 tools were not found.
  exit /b 2
)
call "%toolchain%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
if not exist out\tests mkdir out\tests
cl /nologo /EHsc /std:c++17 /O2 /DNOMINMAX tests\opendeck-thumbnail-tests.cpp plugin\thumbnail-http.cpp /Foout\tests\ /Fe:out\tests\opendeck-thumbnail-tests.exe /link winhttp.lib ws2_32.lib || exit /b 1
out\tests\opendeck-thumbnail-tests.exe
if errorlevel 1 exit /b %errorlevel%
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\clean-output.ps1 || exit /b 1
exit /b 0
