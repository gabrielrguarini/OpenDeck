@echo off
setlocal
pushd "%~dp0.."
set "sdk=.deps\spout2"
set "rev=2bd42d21cd1825b2fd61224d914c555e59545ab5"
if not exist "%sdk%\.git" (
  git init "%sdk%" || exit /b 1
  git -C "%sdk%" fetch --depth 1 https://github.com/leadedge/Spout2.git %rev% || exit /b 1
  git -C "%sdk%" checkout --detach FETCH_HEAD || exit /b 1
)
set "actual="
for /f %%i in ('git -C "%sdk%" rev-parse HEAD') do set "actual=%%i"
if not "%actual%"=="%rev%" exit /b 2
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "toolchain=%%i"
call "%toolchain%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
if not exist out\spout-obj mkdir out\spout-obj
set "dx=%sdk%\SPOUTSDK\SpoutDirectX\SpoutDX"
set "gl=%sdk%\SPOUTSDK\SpoutGL"
set "binary=out\spout-probe.exe"
if "%~1"=="source" set "binary=out\spout-source-build-v3.exe"
cl /nologo /EHsc /std:c++17 /O2 /DSPOUT_BUILD_STATIC /DPRESENTATION_SPOUT /I"%dx%" /I"%gl%" /Foout\spout-obj\ /Fe"%binary%" engine\capture-probe.cpp "%dx%\SpoutDX.cpp" "%gl%\SpoutCopy.cpp" "%gl%\SpoutDirectX.cpp" "%gl%\SpoutFrameCount.cpp" "%gl%\SpoutSenderNames.cpp" "%gl%\SpoutSharedMemory.cpp" "%gl%\SpoutUtils.cpp" /link /MANIFEST:EMBED windowsapp.lib d3d11.lib dxgi.lib user32.lib shell32.lib advapi32.lib winmm.lib gdi32.lib version.lib
if errorlevel 1 exit /b %errorlevel%
exit /b %errorlevel%
