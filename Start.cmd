@echo off
setlocal
pushd "%~dp0"
set "compiler=%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
if not exist "%compiler%" (
  echo Windows x64 with .NET Framework 4.8 is required.
  goto :failed
)
"%compiler%" /nologo /optimize+ /target:winexe /platform:x64 /codepage:65001 /out:pvz2-launcher.exe /reference:System.Windows.Forms.dll /reference:System.Drawing.dll /reference:System.Web.Extensions.dll launcher\Launcher.cs launcher\Banner.cs launcher\Toolchain.cs
if errorlevel 1 goto :failed
if /i "%~1"=="--compile-only" goto :done
start "" "%CD%\pvz2-launcher.exe"
:done
popd
exit /b 0
:failed
echo Close any running launcher and retry. See README.md for setup help.
if "%~1"=="" pause
popd
exit /b 1
