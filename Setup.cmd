@echo off
setlocal
pushd "%~dp0"
py -3.12 -V >nul 2>&1
if errorlevel 1 (
    python -B build.py %*
) else (
    py -3.12 -B build.py %*
)
set "status=%errorlevel%"
popd
if "%~1"=="" pause
exit /b %status%
