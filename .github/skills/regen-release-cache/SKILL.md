---
name: regen-release-cache
description: 'Regenerate the precompiled shader cache that ships in Release\cache: clear the cache, compile every preset under Release\resources\presets\Milkwave (recursively), and keep only the cache files whose preset took more than 0.5 s to compile. Use when preparing a release, after presets or resources\data\include.fx changed, or when asked to regenerate/refresh/prune the release shader cache.'
argument-hint: '[optional minimum compile time in ms, default 500]'
---

# Regenerate the release shader cache

Produces a curated `Release\cache` that ships with the release: only the presets whose HLSL
compilation is slow stay in the cache, so users do not wait for them on first use.

## What the cache is

A cache file is `cache\<profile>-<flags>-<crc32>.shader` (for example `ps_3_0-10000-107EB6DD.shader`),
see [GetShaderCacheFileName](../../../Visualizer/milkwave/plugin_shaders.cpp):

- **profile** – `ps_2_0`, `ps_2_a`, `ps_3_0`, `vs_1_1`, `vs_3_0`, chosen per GPU and per preset,
- **flags** – `10000` in Release, `10001` in Debug, so a Debug-built cache is never used,
- **crc32** – of the assembled shader source (`resources\data\include.fx` + defines + preset code).

The file content is device-independent D3D9 shader bytecode, so it is valid on other computers;
entries whose profile or checksum does not match are simply recompiled there. Editing a preset or
`include.fx` invalidates its entries, which is why the cache is regenerated per release.
`cache\compiled.txt` is both a log and the marker that stops the Visualizer from precompiling on
startup, so it must ship with the cache.

## Prerequisites

- `Release\MilkwaveVisualizer.exe` from the current source (the cache must match the shipped
  `resources\data\include.fx` and the Release compile flags, `10000`).
- `ShaderCaching=1` in `Release\settings.ini`. `ShaderPrecompileOnStartup` does not matter: the
  script triggers the compile explicitly, because the shipped default is `0`.
- The script closes every running `MilkwaveVisualizer` process first — including a Debug build,
  which shares `Release\cache` — and leaves the Visualizer stopped. Do not run it while someone is
  watching a preset.

## Procedure

1. Run the script from the repo root. Pass the threshold only when the user asked for a different
   one (the argument of `/regen-release-cache` is the minimum compile time in ms):

   ```powershell
   $root = (git rev-parse --show-toplevel).Replace('/', '\')
   powershell -NoProfile -ExecutionPolicy Bypass -File "$root\Build\regen-release-cache.ps1"

   # different threshold, e.g. 1 s
   powershell -NoProfile -ExecutionPolicy Bypass -File "$root\Build\regen-release-cache.ps1" -MinCompileMs 1000
   ```

   It takes roughly twice the full compile time (about 15–30 minutes for the Milkwave folder,
   which currently holds ~285 presets). Run it in the background and poll the shell, do not kill it
   mid-pass.

2. The script does two passes and stops on any inconsistency:
   - **Pass 1** clears `Release\cache`, compiles the whole preset tree through
     `PRECOMPILE_CACHE`, and reads the per-preset time from `cache\compiled.txt`.
   - **Pass 2** clears the cache again and compiles only the presets above the threshold, so
     `cache\*.shader` contains those presets only. `cache\compiled.txt` is rewritten from the
     pass-1 timings, with paths relative to `Release`, so it matches the shipped set.
   - `Release\precompile.txt` is restored from `Build\precompile.txt` at the end (that is the file
     the release ships). Never leave the generated two-pass list behind.

3. Verify the result:

   ```powershell
   $root = (git rev-parse --show-toplevel).Replace('/', '\')
   $cache = Join-Path $root 'Release\cache'
   Get-ChildItem $cache -Filter *.shader | Measure-Object Length -Sum
   Get-Content (Join-Path $cache 'compiled.txt')
   Compare-Object (Get-Content (Join-Path $root 'Build\precompile.txt')) `
                  (Get-Content (Join-Path $root 'Release\precompile.txt'))
   ```

   - `compiled.txt` lists only presets above the threshold and no line at or below it.
   - The `.shader` count is greater than zero and belongs to the retained profiles the script
     reported (for example `ps_3_0`, `vs_3_0` on this AMD machine).
   - The `Compare-Object` prints nothing; a difference means the original `precompile.txt` was not
     restored.

## Report

```text
Presets compiled: <n>
Cached presets (><threshold> ms): <n>
Cache files: <n> (<MB> MB); profiles <ps_3_0=.., vs_3_0=..>
Slowest: <preset> <ms>, ...
```

Name the slowest presets and say that the cache is keyed to the profiles reported above, so other
GPU vendors or older shader models recompile their entries on first use. The installer
([Milkwave.nsi](../../../Install/Milkwave.nsi)) and both portable zips
([release-zip.cmd](../../../Install/release-zip.cmd), `release-zip-minimal.cmd`) ship `Release\cache`
as it is; they fail when `cache\compiled.txt` is missing, so regenerate the cache before packaging.

## Boundaries

- Do not edit presets, `resources\data\include.fx`, `settings.ini`, or `Build\precompile.txt`.
  Regenerate instead of patching the cache by hand.
- Do not commit `Release\cache` or `Release\precompile.txt`; `/Release/*` is gitignored, and the
  cache is a release artifact.
- Do not change the Visualizer sources or the compile flags (`m_dwShaderFlags`) as part of this
  skill; a flag change would invalidate every entry and belongs to its own change.
- Do not ship an empty cache silently: if no preset exceeds the threshold, report it instead of
  claiming success.
