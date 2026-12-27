@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "flags="
if /i "%~1"=="--no-browser" set "flags=--no-browser"
if exist "python\python.exe" (
    if not exist "platform-tools\adb.exe" goto missing
    "python\python.exe" -I -X utf8 -B start.py %flags%
) else (
    if exist "WINDOWS.txt" goto missing
    where py >nul 2>&1
    if errorlevel 1 (python start.py %flags%) else (py -3 start.py %flags%)
)
if errorlevel 1 goto failed
popd
exit /b 0
:missing
echo Please extract the entire ZIP to a new folder and run start.cmd again.
:failed
pause
popd
exit /b 1
