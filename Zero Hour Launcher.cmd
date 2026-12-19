@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not exist "build\launcher\ZeroHourCoopLauncher.exe" (
  powershell -NoProfile -ExecutionPolicy Bypass -File "tools\CoopLauncher\build-launcher.ps1" || (pause & exit /b 1)
)
start "" "build\launcher\ZeroHourCoopLauncher.exe"
popd
exit /b 0
