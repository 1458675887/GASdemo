@echo off
setlocal
cd /d "%~dp0"
call QtEnv.cmd || exit /b 1
for /f "delims=" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
if not exist build mkdir build
cd build
"%QMAKE%" ..\SkillEditor.pro -spec win32-msvc "CONFIG+=release" "CONFIG-=debug" || exit /b 1
nmake /NOLOGO /S || exit /b 1
copy /Y ..\Dash.csv release\Dash.csv >nul
start "" /wait release\SkillEditor.exe --self-test -platform offscreen
if errorlevel 1 exit /b 1
echo Result: Succeeded
