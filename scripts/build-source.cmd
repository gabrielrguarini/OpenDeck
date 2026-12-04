@echo off
setlocal
pushd "%~dp0.."
set "ffrev=5b6e07840277df9ec35a228b9eb067636316350f"
if not exist .deps\ffgl\.git (
  git init .deps\ffgl || exit /b 1
  git -C .deps\ffgl fetch --depth 1 https://github.com/resolume/ffgl.git %ffrev% || exit /b 1
  git -C .deps\ffgl checkout --detach FETCH_HEAD || exit /b 1
)
set "actual="
for /f %%i in ('git -C .deps\ffgl rev-parse HEAD') do set "actual=%%i"
if not "%actual%"=="%ffrev%" exit /b 2
if not exist out\source mkdir out\source
call scripts\build-spout.cmd source || exit /b 1
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "toolchain=%%i"
call "%toolchain%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
set "ff=.deps\ffgl\source\lib"
set "gl=.deps\spout2\SPOUTSDK\SpoutGL"
set "glew=.deps\ffgl\deps\glew-2.1.0"
call powershell -NoProfile -ExecutionPolicy Bypass -File scripts\embed-thumbnail.ps1 || exit /b 1
if not exist out\source-obj mkdir out\source-obj
if not exist out\source mkdir out\source
cl /nologo /MP /MD /LD /O2 /EHsc /std:c++17 /DNOMINMAX /DGLEW_STATIC /DSPOUT_BUILD_STATIC /I"%ff%" /I"%glew%\include" /I"%gl%" /Foout\source-obj\ /Feout\source\PresentationSource.dll plugin\*.cpp "%ff%\ffgl\*.cpp" "%ff%\ffglex\*.cpp" "%gl%\*.cpp" /link /MANIFEST:EMBED /DEF:.deps\ffgl\build\windows\FFGLPlugins.def "%glew%\lib\Release\x64\glew32s.lib" opengl32.lib user32.lib shell32.lib advapi32.lib gdi32.lib winmm.lib d3d11.lib dxgi.lib version.lib winhttp.lib || exit /b 1

copy /y scripts\probe-powerpoint.ps1 out\source\ >nul || exit /b 1
copy /y out\spout-source-build-v3.exe out\source\spout-source-v3.exe >nul || exit /b 1
copy /y .deps\ffgl\LICENSE.md out\source\FFGL-LICENSE.txt >nul || exit /b 1
copy /y "%glew%\LICENSE.txt" out\source\GLEW-LICENSE.txt >nul || exit /b 1
copy /y .deps\spout2\LICENSE out\source\Spout-LICENSE.txt >nul || exit /b 1
copy /y docs\INSTALL.md out\source\README.txt >nul || exit /b 1
copy /y LICENSE out\source\LICENSE.txt >nul || exit /b 1
powershell -NoProfile -ExecutionPolicy Bypass -File scripts\clean-output.ps1 || exit /b 1
