@echo off
setlocal

:: copy presets and textures from the Milkwave Release folder to the Visualizer codebase
:: set NO_PAUSE=1 to run unattended (used by the pull-upstream-presets skill)

set SRCDIR=%~dp0..\Release\resources\presets
set DESTDIR=%~dp0..\Visualizer\resources\presets

::presets
if exist "%SRCDIR%\BeatDrop" robocopy "%SRCDIR%\BeatDrop" "%DESTDIR%\BeatDrop"
if errorlevel 8 goto :failed
if exist "%SRCDIR%\Butterchurn" robocopy "%SRCDIR%\Butterchurn" "%DESTDIR%\Butterchurn"
if errorlevel 8 goto :failed
if exist "%SRCDIR%\Incubo_" robocopy "%SRCDIR%\Incubo_" "%DESTDIR%\Incubo_"
if errorlevel 8 goto :failed
if exist "%SRCDIR%\Milkdrop2077" robocopy "%SRCDIR%\Milkdrop2077" "%DESTDIR%\Milkdrop2077"
if errorlevel 8 goto :failed
if exist "%SRCDIR%\Milkwave" robocopy "%SRCDIR%\Milkwave" "%DESTDIR%\Milkwave"
if errorlevel 8 goto :failed
if exist "%SRCDIR%\Milkwave\Shader" robocopy "%SRCDIR%\Milkwave\Shader" "%DESTDIR%\Milkwave\Shader"
if errorlevel 8 goto :failed

:: textures
if exist "%SRCDIR%\..\textures" robocopy "%SRCDIR%\..\textures" "%DESTDIR%\..\textures"
if errorlevel 8 goto :failed

if not defined NO_PAUSE pause
exit /b 0

:failed
echo.
echo ERROR: copying presets to the Visualizer failed.
exit /b 1