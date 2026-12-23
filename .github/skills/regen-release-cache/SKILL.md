---
name: regen-release-cache
description: 'Regenerate the precompiled shader cache that ships in Release\cache: clear the cache, compile every preset under Release\resources\presets\Milkwave (recursively, except the Conv working folder), and keep only the cache files whose preset took more than 0.3 s to compile. Use when preparing a release, after presets or resources\data\include.fx changed, or when asked to regenerate/refresh/prune the release shader cache.'
argument-hint: '[optional minimum compile time in ms, default 300]'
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

## Excluded folders

`Release\resources\presets\Milkwave\Conv` is the **working folder** for presets that are still
being developed (including its `intermediate\` and `4.3\` subfolders). It is **not part of a
release**, so the script skips the whole folder — nothing under `Conv\` may end up in
`Release\cache` (neither a `.shader` file nor a line in `cache\compiled.txt`). The folder name is
the default of `-ExcludeDir` (relative to the preset root); do not remove that exclusion, and do
not list `Conv` presets in the cache exclusions file instead.

## Exclusion list

[Build/cache-exclusions.txt](../../../Build/cache-exclusions.txt) lists the presets that are known to
compile in 300 ms or less; the script skips them completely, so they are neither compiled nor
measured again. Format: one path per line relative to `Release`, `#` starts a comment, blank lines
are ignored. New presets are not listed and are always measured, and deleting a line (or the file)
puts that preset back into the measurement. Only add a preset when a run showed it below the
threshold; `-ExcludeList <path>` points the script at a different file.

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

   It takes roughly twice the compile time of the presets that are not in the exclusion list
   (about 10–20 minutes on this machine). Run it in the background and poll the shell, do not kill
   it mid-pass. The first lines report how many presets were found, how many were skipped in the
   excluded folder(s) (default `Conv`) and how many the exclusion list skipped.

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
   - `compiled.txt` contains **no** path under `resources\presets\Milkwave\Conv\` (grep for
     `\Conv\` — it must be empty); the `Conv` working folder is not part of the release.
   - The `.shader` count is greater than zero and belongs to the retained profiles the script
     reported (for example `ps_3_0`, `vs_3_0` on this AMD machine).
   - The `Compare-Object` prints nothing; a difference means the original `precompile.txt` was not
     restored.

## Report

```text
Presets compiled: <n> (<n> found, <n> skipped in Conv, <n> skipped by the exclusion list)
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
- Never add presets from `Release\resources\presets\Milkwave\Conv` to the cache: that folder is
  not part of a release. `-ExcludeDir` defaults to `Conv`.
- Add a preset to [Build/cache-exclusions.txt](../../../Build/cache-exclusions.txt) only when a run
  showed it below the threshold; delete its line to measure it again if it may have become heavy.
- Do not commit `Release\cache` or `Release\precompile.txt`; `/Release/*` is gitignored, and the
  cache is a release artifact.
- Do not change the Visualizer sources or the compile flags (`m_dwShaderFlags`) as part of this
  skill; a flag change would invalidate every entry and belongs to its own change.
- Do not ship an empty cache silently: if no preset exceeds the threshold, report it instead of
  claiming success.
