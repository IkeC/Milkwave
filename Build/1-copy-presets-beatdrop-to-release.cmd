@echo off
setlocal

:: copy updated presets from the BeatDrop checkout to the Milkwave Release folder
:: set NO_PAUSE=1 to run unattended (used by the pull-upstream-presets skill)

set BEATDROP=%~dp0..\..\BeatDrop-Music-Visualizer
set SRCDIR=%BEATDROP%\resources\Milkdrop2\presets
set DESTDIR=%~dp0..\Release\resources\presets

pushd "%BEATDROP%"
if errorlevel 1 goto :nofolder

git pull --ff-only 2>&1
if errorlevel 1 (
    echo.
    echo ERROR: git pull failed in "%BEATDROP%". Fix the checkout and try again.
    popd
    exit /b 1
)
popd

if not defined NO_PAUSE pause

:: presets: new/modified only, skip presets that need a new texture bigger than 50 KB,
:: cherry-pick the small textures they reference, remove excluded names
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0sync-upstream-presets.ps1" -UpstreamRoot "%SRCDIR%" -ReleasePresetRoot "%DESTDIR%" -UpstreamTextureRoot "%BEATDROP%\resources\Milkdrop2\textures" -ReleaseTextureRoot "%~dp0..\Release\resources\textures"
if errorlevel 1 (
    echo.
    echo ERROR: syncing presets failed.
    exit /b 1
)

:: exclusions, because preset is referencing textures that we don't ship
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0remove-presets-with-missing-textures.ps1" -PresetRoot "%~dp0..\Release\resources\presets" -TextureRoot "%~dp0..\Release\resources\textures" -Folder "BeatDrop,Butterchurn,Incubo_,Milkdrop2077"
if errorlevel 1 (
    echo.
    echo ERROR: removing presets with missing textures failed.
    exit /b 1
)

if not defined NO_PAUSE pause
exit /b 0

:nofolder
echo.
echo ERROR: BeatDrop checkout not found: %BEATDROP%
exit /b 1
