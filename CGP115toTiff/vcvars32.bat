@echo off
echo :: Set Visual Studio environment ::
set "VCVARS32="
if not exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" (
    echo ERROR: Visual Studio Installer's vswhere.exe was not found. 1>&2
    exit /B 1
)
for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -products * -prerelease -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find VC\Auxiliary\Build\vcvars32.bat`) do (
    if not defined VCVARS32 set "VCVARS32=%%I"
)
if not defined VCVARS32 (
    echo ERROR: No Visual Studio installation with x86 C++ build tools was found. 1>&2
    exit /B 1
)
call "%VCVARS32%"
exit /B %ERRORLEVEL%
