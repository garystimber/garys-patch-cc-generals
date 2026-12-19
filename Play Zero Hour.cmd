@echo off
setlocal
pushd "%~dp0" || (
  echo Could not open project directory "%~dp0".
  pause
  exit /b 1
)
if not exist "build\match-logs" mkdir "build\match-logs"
set "LOG=%CD%\build\match-logs\launcher-last.log"
> "%LOG%" echo Launcher started %DATE% %TIME%
where node >nul 2>nul
if errorlevel 1 (
  >> "%LOG%" echo Using PowerShell launcher.
  set "RUNNER=& .\scripts\local-match.ps1"
) else (
  >> "%LOG%" echo Using Node launcher.
  set "RUNNER=node scripts\local-match.cjs"
)
powershell -NoProfile -ExecutionPolicy Bypass -Command "& { %RUNNER% } *>&1 | ForEach-Object { $_; Add-Content -Encoding UTF8 -Path $env:LOG -Value ([string]$_) }"
set RC=%ERRORLEVEL%
>> "%LOG%" echo Launcher exit code %RC%
echo.
echo Launcher finished (exit %RC%). Output saved to %LOG%
popd
pause
exit /b %RC%
