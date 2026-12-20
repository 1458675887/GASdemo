@echo off
setlocal
cd /d "%~dp0"
call QtEnv.cmd || goto error
if not exist build\release\SkillEditor.exe call Build.cmd || goto error
if "%~1"=="--self-test" (
    start "" /wait build\release\SkillEditor.exe --self-test -platform offscreen
    if errorlevel 1 exit /b 1
    exit /b 0
)
start "" build\release\SkillEditor.exe
exit /b 0
:error
echo Check Qt 5.15 x64 MSVC, QMAKE and Visual Studio installation.
pause
exit /b 1
