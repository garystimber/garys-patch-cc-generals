@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 2
cd /d "%~dp0"
where cmake ninja cl
cmake --version
cmake --preset win32 -DRTS_BUILD_GENERALS=OFF -DRTS_BUILD_CORE_TOOLS=OFF -DRTS_BUILD_ZEROHOUR_TOOLS=OFF > build_configure.log 2>&1 || (echo CONFIGURE FAILED & powershell -c "Get-Content build_configure.log -Tail 30" & exit /b 1)
cmake --build build/win32 --config Release --parallel 8 > build_release.log 2>&1
set RC=%ERRORLEVEL%
echo BUILD EXIT %RC%
powershell -c "Select-String -Path build_release.log -Pattern 'error [A-Z]+[0-9]+' | Select -First 20 | %% Line; Get-Content build_release.log -Tail 5"
exit /b %RC%