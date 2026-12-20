@echo off
if not defined QMAKE set "QMAKE=qmake"
for /f "delims=" %%i in ('""%QMAKE%" -query QT_INSTALL_BINS"') do set "QT_BIN=%%i"
if not defined QT_BIN exit /b 1
set "PATH=%QT_BIN%;%PATH%"
for /f "delims=" %%i in ('""%QMAKE%" -query QT_INSTALL_PLUGINS"') do set "QT_PLUGIN_PATH=%%i"
set "QT_QPA_PLATFORM_PLUGIN_PATH=%QT_PLUGIN_PATH%\platforms"
exit /b 0
