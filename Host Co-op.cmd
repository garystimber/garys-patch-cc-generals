@echo off
setlocal
pushd "%~dp0" || (echo Could not open "%~dp0". & pause & exit /b 1)
title Zero Hour co-op host
powershell -NoProfile -ExecutionPolicy Bypass -File "scripts\host-match.ps1"
set RC=%ERRORLEVEL%
echo.
echo Zero Hour co-op host finished (exit %RC%).
popd
pause
exit /b %RC%
