@echo off
setlocal
pushd "%~dp0"
if not exist out\spout-probe.exe call scripts\build-spout.cmd
if not exist out\spout-probe.exe goto :failed
if not exist out\movimento.mp4 (
  ffmpeg -loglevel error -n -f lavfi -i testsrc2=size=640x360:rate=30 -f lavfi -i sine=frequency=440 -t 8 -c:v libx264 -pix_fmt yuv420p -c:a aac out\movimento.mp4 || goto :failed
)
powershell -NoProfile -STA -ExecutionPolicy Bypass -File scripts\probe-powerpoint.ps1 out\movimento.mp4 -Arena -WaitForClip
if errorlevel 1 goto :failed
exit /b 0
:failed
echo Falha no ensaio. Confira a mensagem acima.
pause
exit /b 1
