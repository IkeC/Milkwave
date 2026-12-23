::@echo off
rem Create a release zip named Milkwave-Portable-<version>.zip using 7-Zip.
rem This script excludes unwanted directories and includes only textures used by Milkwave presets.

rem Resolve script and release directories
set "VERSION=4.3"
set "SUBNAME=Minimal"

set "SCRIPT_DIR=%~dp0"
set "RELEASE_DIR=%SCRIPT_DIR%..\Release"
set "SEVENZ=C:\Program Files\7-Zip\7z.exe"

set "OUTPUT=%SCRIPT_DIR%\Milkwave-%VERSION%-%SUBNAME%.zip"

for %%F in (MDropDX12.exe settings.ini messages.ini sprites.ini) do (
  if not exist "%RELEASE_DIR%\MDropDX12\%%F" (
    echo ERROR: Missing Release\MDropDX12\%%F
    echo Run Build\release.cmd before creating the zip.
    pause
    exit /b 1
  )
)

if not exist "%RELEASE_DIR%\cache\compiled.txt" (
  echo ERROR: Missing Release\cache\compiled.txt
  echo Run /regen-release-cache ^(Build\regen-release-cache.ps1^) before creating the zip.
  pause
  exit /b 1
)

if exist "%OUTPUT%" del /f /q "%OUTPUT%" 2>nul

pushd "%RELEASE_DIR%"

echo Creating base archive (excluding all textures)...
"%SEVENZ%" a -tzip -mx=9 -mmt=on "%OUTPUT%" * ^
 -x!*.log ^
 -x!*error.txt ^
 -xr!log ^
 -xr!backup ^
 -xr!capture ^
 -x!resources\*.json ^
 -xr!resources\lyrics\* ^
 -xr!resources\textures\* ^
 -xr!resources\presets\BeatDrop ^
 -xr!resources\presets\Butterchurn ^
 -xr!resources\presets\CreamOfTheCrop ^
 -xr!resources\presets\IkeC ^
 -xr!resources\presets\Incubo_ ^
 -xr!resources\presets\Milkdrop2077 ^
 -xr!resources\presets\Milkwave\Conv ^
 -xr!resources\presets\Quicksave ^
 -xr!resources\presets\Quicksave2 ^
 "-xr!resources\presets\MilkDrop 135k+ Presets MegaPack 2026" ^
 

echo.
echo Adding textures used by Milkwave presets...
"%SEVENZ%" a "%OUTPUT%" "resources\textures\grace.jpg"
"%SEVENZ%" a "%OUTPUT%" "resources\textures\heartfelt2.jpg"
"%SEVENZ%" a "%OUTPUT%" "resources\textures\stoy_cubemap_uffizi_blurred.png"
"%SEVENZ%" a "%OUTPUT%" "resources\textures\stoy_london.jpg"
"%SEVENZ%" a "%OUTPUT%" "resources\textures\stoy_noise.jpg"
"%SEVENZ%" a "%OUTPUT%" "resources\textures\stoy_nyancat.png"
"%SEVENZ%" a "%OUTPUT%" "resources\textures\stoy_pebbles.png"

echo.
echo Created: "%OUTPUT%"
echo.
echo Archive contents:
"%SEVENZ%" l "%OUTPUT%"

popd
if /i not "%MILKWAVE_NO_PAUSE%"=="1" pause