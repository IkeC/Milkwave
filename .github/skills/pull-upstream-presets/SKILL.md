---
name: pull-upstream-presets
description: 'Pull updated MilkDrop presets from the BeatDrop upstream checkout into Release and the Visualizer. Use when presets should be refreshed from upstream, after BeatDrop releases new presets, or when asked to sync/pull upstream presets.'
argument-hint: '[optional notes]'
---

# Pull upstream presets

Refreshes the Milkwave preset folders from the sibling `BeatDrop-Music-Visualizer` checkout:

1. [1-copy-presets-beatdrop-to-release.cmd](../../../Build/1-copy-presets-beatdrop-to-release.cmd)
   pulls upstream and copies new/modified presets into `Release\resources\presets`.
2. [2-copy-presets-release-to-visualizer.cmd](../../../Build/2-copy-presets-release-to-visualizer.cmd)
   mirrors `Release` into `Visualizer\resources\presets` and copies the textures.

A preset is only pulled when its referenced textures are either already shipped or small enough:
**a new or modified preset is skipped when it needs a texture that is not in
`Release\resources\textures` yet and whose file is bigger than 50 KB.** Referenced textures at or
below 50 KB are cherry-picked; upstream textures are never copied wholesale.

## Procedure

1. Set the repo root and run unattended from it (`NO_PAUSE` suppresses the script's `pause`):

   ```powershell
   $root = (git rev-parse --show-toplevel).Replace('/', '\')
   $env:NO_PAUSE = '1'
   cmd /c "`"$root\Build\1-copy-presets-beatdrop-to-release.cmd`""
   if ($LASTEXITCODE -ne 0) { throw "preset pull failed (exit $LASTEXITCODE)" }
   ```

   The script runs `git pull --ff-only` in `..\BeatDrop-Music-Visualizer`. If that fails, stop and
   report the checkout problem; do not force, reset, stash, or rebase it.

2. Copy the release result into the Visualizer:

   ```powershell
   cmd /c "`"$root\Build\2-copy-presets-release-to-visualizer.cmd`""
   if ($LASTEXITCODE -ne 0) { throw "visualizer copy failed (exit $LASTEXITCODE)" }
   ```

3. Verify:

   ```powershell
   $bd = "$root\..\BeatDrop-Music-Visualizer"
   powershell -NoProfile -ExecutionPolicy Bypass -File "$root\Build\sync-upstream-presets.ps1" `
       -UpstreamRoot "$bd\resources\Milkdrop2\presets" -ReleasePresetRoot "$root\Release\resources\presets" `
       -UpstreamTextureRoot "$bd\resources\Milkdrop2\textures" -ReleaseTextureRoot "$root\Release\resources\textures" -DryRun
   ```

   - Confirm the second run reports `modified=0`, `textures=0`, and that every remaining `new`
     preset is one of the skipped (oversized texture) or removed (missing texture) entries. Skipped
     presets stay listed on every run by design.
   - Confirm `Release\resources\textures` and `Visualizer\resources\textures` contain the same files
     (`Compare-Object (Get-ChildItem ... ) (Get-ChildItem ...)`).
   - Confirm no skipped texture exists in `Release\resources\textures`, and that every file the sync
     reported as copied is at most 50 KB.
   - Count the Visualizer changes with `git status --short -- Visualizer/resources/presets`.

## Report

Always finish with a report. Use the `SUMMARY ...` line from step 1 plus the cleanup count:

```text
Presets pulled from upstream: <new> new, <modified> modified
Skipped (texture bigger than 50 KB): <skipped>
Removed (exclusions / missing textures): <removed>
Small textures copied: <textures>
Visualizer copy: <files copied>
```

List each skipped preset with the blocking texture(s). Do not claim success when step 1 or 2 exited
non-zero.

## Boundaries

- Only the preset folders `BeatDrop`, `Butterchurn`, `Incubo_`, `Milkdrop2077` are refreshed;
  `Milkwave`, `IkeC`, `CreamOfTheCrop`, `Quicksave2` are local and must not be overwritten.
- Never copy an upstream texture bigger than 50 KB. The limit is enforced by
  [sync-upstream-presets.ps1](../../../Build/sync-upstream-presets.ps1); pass
  `-MaxTextureSizeKB` only when the user explicitly asks for a different limit.
- Do not edit the BeatDrop checkout or commit its changes.
- Do not lower the size limit to make a skipped preset fit; report it instead.
