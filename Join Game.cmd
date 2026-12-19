@echo off
setlocal
pushd "%~dp0" || (echo Could not open "%~dp0". & pause & exit /b 1)
title Zero Hour join
powershell -NoProfile -ExecutionPolicy Bypass -File "scripts\join-match.ps1"
set RC=%ERRORLEVEL%
echo.
echo Zero Hour join finished (exit %RC%).
popd
pause
exit /b %RC%
