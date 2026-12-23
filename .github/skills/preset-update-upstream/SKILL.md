---
name: preset-update-upstream
description: 'Sync the preset collections Milkwave ships from the upstream BeatDrop Music Visualizer (BMV) repository: copy BeatDrop/Butterchurn/Incubo_/Milkdrop2077 presets into Release and into the tracked Visualizer tree, apply the exclusions (name blacklist, oversized/missing textures), prove that no shipped preset references a texture we do not bundle, compile-check the new presets and report what was added or removed. Incremental by default: the last-run record limits the check to the presets upstream changed since the previous run. Use when asked to update/sync/refresh Milkwave presets from BeatDrop, when a preset reports a missing texture, or after presets were added upstream.'
argument-hint: '(optional) "since 2026-12-01", "full sync", "no compile check"'
---

# Milkwave preset update from upstream

Brings the BMV (BeatDrop Music Visualizer) preset collections into Milkwave. The upstream
repository is the source of truth for four collections; everything else in `resources\presets`
is Milkwave's own and must never be touched.

```
C:\Source\BeatDrop-Music-Visualizer\resources\Milkdrop2\presets
        |  Build\sync-upstream-presets.ps1    new/modified presets, name blacklist,
        |                                     textures <= 50 KB cherry-picked (> 50 KB: SKIP)
        v
C:\Source\Milkwave\Release\resources\presets\{BeatDrop,Butterchurn,Incubo_,Milkdrop2077}
        |  Build\remove-presets-with-missing-textures.ps1   (texture safety net)
        v
C:\Source\Milkwave\Visualizer\resources\presets\{...}   <- git-tracked deliverable
```

`Release\*` is gitignored, so only the tracked copy is a deliverable - but the running Visualizer
reads `Release\`, so both have to be updated or nothing is visible.

## Hard rules

- **Never touch** `Visualizer\resources\presets\Milkwave` or `...\Milkwave\Shader` - those are
  authored here, not synced. Same for `.vscode\tasks.json`, `settings.ini`, `precompile.txt`.
- **Never use `/MIR`** for the tracked copy: it intentionally keeps presets upstream later
  removed. Only the *excluded* presets must not ship; the deletion mirror in step 5 removes those.
- Do not run `Build\1-copy-presets-beatdrop-to-release.cmd` unattended: it starts with `git pull`
  and stops at `pause`. Call the two scripts it runs (`sync-upstream-presets.ps1` and
  `remove-presets-with-missing-textures.ps1`) directly, as shown below.
- A preset that needs a texture we do not ship is broken (missing-texture error, wrong look), so
  excluding it is not cosmetic. Never "fix" one by adding a texture, and never lower the 50 KB
  limit, unless the user asks.
- Do not force/reset/stash the BeatDrop checkout: `git pull --ff-only` only.

## The last-run record (incremental by default)

`.github/skills/preset-update-upstream/last-run.txt` remembers when the skill last ran:

```
# preset-update-upstream: rewritten after every successful run (commit it with the presets)
date=2026-12-22
upstream=dfa14376
```

- Read `date=` at the start and use it as the cutoff (`$since`): only presets upstream added or
  modified since that date are checked.
- An explicit request overrides the record (`only check changes after 01.12.2026` ->
  `$since = '2026-12-01'`; `full sync` -> no cutoff).
- No record file yet = full sync.
- After a successful run rewrite the file: `date=` today (`yyyy-MM-dd`) and `upstream=` the short
  hash of the upstream HEAD that was synced (step 1).

Without a cutoff the scripts hash and parse all ~12k upstream and ~12k release presets (minutes;
the texture scan alone takes ~70 s). With `-ChangedSince <date|commit>` they ask the upstream git
log for the changed preset paths and read only those (seconds). The cutoff never skips a content
check: a preset that is already synced compares equal and is counted `unchanged`.

## Procedure

### 1. Upstream state

```powershell
git -C C:\Source\BeatDrop-Music-Visualizer fetch --all
git -C C:\Source\BeatDrop-Music-Visualizer status -sb
git -C C:\Source\BeatDrop-Music-Visualizer pull --ff-only
git -C C:\Source\BeatDrop-Music-Visualizer rev-parse --short HEAD    # goes into the report
```

If the checkout is dirty or the pull fails, stop and report it.

### 2. Cutoff and what changed

```powershell
Get-Content C:\Source\Milkwave\.github\skills\preset-update-upstream\last-run.txt   # date=...
$since = '2026-12-22'   # date= from the record, or the cutoff the user asked for
git -C C:\Source\BeatDrop-Music-Visualizer --no-pager log "--since=$since" --name-status `
    --pretty='format:%h %ad %s' --date=short -- resources/Milkdrop2/presets
```

The log also lists upstream deletions (`D`) and renames (`R`): the sync copies new/modified
presets only, a preset upstream removed stays in Release (and therefore in the tracked tree).

### 3. Sync into Release

```powershell
$bd   = 'C:\Source\BeatDrop-Music-Visualizer'
$root = 'C:\Source\Milkwave'
& $root\Build\sync-upstream-presets.ps1 `
    -UpstreamRoot "$bd\resources\Milkdrop2\presets" `
    -ReleasePresetRoot "$root\Release\resources\presets" `
    -UpstreamTextureRoot "$bd\resources\Milkdrop2\textures" `
    -ReleaseTextureRoot "$root\Release\resources\textures" `
    -ChangedSince $since          # omit for a full sync; add -DryRun to preview
```

The script prints `SKIP <collection>\<preset> (new|modified) ==> <texture> (<size> KB)` for every
preset that needs a texture we do not ship and that is bigger than 50 KB (a skipped preset is not
excluded - it is retried when upstream changes it), and ends with:

```
SUMMARY new=.. modified=.. skipped=.. unchanged=.. removed=.. textures=..
```

`removed=` counts presets already in the release whose name matches `$ExcludePattern` in
`sync-upstream-presets.ps1` (the name blacklist: big-texture character families, Bing AI,
Tesla Coil, ...). To exclude a new preset add a pattern there - cmd-style wildcards, only `*` and
`?` are special, prefer the exact file name; every pattern is tested against the preset file name.

### 4. Texture safety net

```powershell
& $root\Build\remove-presets-with-missing-textures.ps1 `
    -PresetRoot "$root\Release\resources\presets" `
    -TextureRoot "$root\Release\resources\textures" `
    -Folder 'BeatDrop,Butterchurn,Incubo_,Milkdrop2077' `
    -ChangedSince $since -UpstreamRoot "$bd\resources\Milkdrop2\presets" -DryRun
```

It recomputes the texture dependency from the presets themselves (mirrors
`CShaderParams::CacheParams`: `sampler_`/`pw_`/`fc_` prefixes are stripped, `main`/`blur1-6`/`fft`/
`noise*` are built in, `randNN[_prefix]` resolves against the textures folder) and deletes presets
that reference a texture we do not ship. Must report `0 of N presets would be removed`; drop
`-DryRun` to delete. Anything listed must be reported (`<preset> ==> <textures>`): either the
preset was copied before its texture went missing, or `resources\textures` lost a file.

### 5. Deploy `Release` -> tracked `Visualizer`

```powershell
$rel = 'C:\Source\Milkwave\Release\resources\presets'
$vis = 'C:\Source\Milkwave\Visualizer\resources\presets'
foreach ($f in 'BeatDrop','Butterchurn','Incubo_','Milkdrop2077') {
    robocopy "$rel\$f" "$vis\$f" /NFL /NDL /NJH /NJS /NP
    if ($LASTEXITCODE -ge 8) { throw "robocopy failed for $f ($LASTEXITCODE)" }
}
```

Then mirror the deletions (`robocopy` does not delete):

```powershell
foreach ($f in 'BeatDrop','Butterchurn','Incubo_','Milkdrop2077') {
    $r = Get-ChildItem "$rel\$f" -Recurse -File -Filter *.milk |
         ForEach-Object { $_.FullName.Substring("$rel\$f".Length + 1) }
    Get-ChildItem "$vis\$f" -Recurse -File -Filter *.milk |
        Where-Object { $r -notcontains $_.FullName.Substring("$vis\$f".Length + 1) } |
        Remove-Item -Force
}
```

The counts of the four collections must match afterwards.

### 6. Verify

```powershell
& C:\Source\Milkwave\.github\skills\preset-update-upstream\scripts\verify-preset-sync.ps1 `
    -Compare -ChangedSince $since
```

- counts per collection, `Release` vs tracked, must be equal,
- the changed tracked presets must be byte-identical to their `Release` twin,
- the texture scan of the changed tracked presets must report 0.

Omit `-ChangedSince` for the complete check before a release: it hashes every preset of the four
collections and scans the whole tracked tree (minutes). `-Rehearse` runs the sync + scan pipeline
in a scratch tree without touching Release/tracked (add `-ChangedSince $since` to keep it fast) -
use it when the exclusion rules or the sync script changed.

Compile-check the newly added presets with
`.local\shader-tools\check\bin\Debug\net8.0\shadercheck.exe <preset> <include.fx>` (60 s per file,
`Visualizer\resources\data\include.fx`; rebuild with `dotnet build` in `.local\shader-tools\check`
if the exe is missing, skip the check when the folder is gone). Two results are normal:

- `shader_body not found` - no `comp_*` at all (classic MilkDrop preset, `per_frame_*`, `wave_*`):
  report "no shader, nothing to compile", never as a failure.
- A 60 s timeout - the shader just compiles slowly. Re-run it with a longer timeout and report
  the time; the Visualizer compiles it in the background anyway.

### 7. Finish the run

- Add / refresh the line under the current version in `Changes.md`:

  ```
    - Updated presets from BeatDrop, excluding those that need textures we don't ship
  ```

- Rewrite `.github/skills/preset-update-upstream/last-run.txt` with today's date and the upstream
  short HEAD (`date=...`, `upstream=...`).
- Report: `Release`/tracked counts per collection, the added presets (names), the skipped presets
  (blocking texture + size), the removed presets (name -> missing texture; usually none), the
  upstream commit that was synced, the cutoff that was used and anything upstream that was
  intentionally left out.

## Known traps

- **`Release` is a merge, not a mirror.** The sync copies new/modified presets and never deletes
  upstream removals, so `Release` can hold presets upstream no longer has; the tracked tree
  mirrors `Release` (step 5), not upstream.
- **Release holds local collections** (`Milkwave`, `IkeC`, `CreamOfTheCrop`, `Quicksave`,
  `Quicksave2`, `MilkDrop 135k+ Presets MegaPack 2026`). The scripts only ever touch the four
  synced collection folders - never clean the whole `resources\presets` root by hand.
- **Duplicated names** (`Se7enSlasher - Trap Nation Visualizer.milk` exists in the BeatDrop root
  and in `Incubo_`) mean one exclusion pattern hits two files; count files, not names.
- **`-Folder` defaults to every sub folder** - always pass the four collection names so `Milkwave`
  and `Milkwave\Shader` are not scanned; they may reference custom textures on purpose.
- Presets using a `randNN_` prefixed texture are only a problem when no file matches, so a texture
  folder cleanup can turn working presets into excluded ones - re-run the scan after touching
  `resources\textures`.
- **Counts drift** when a sync is not followed by step 5, or when a name that an old exclusion
  list had deleted became valid again (its textures were shipped later): Release has the preset,
  tracked does not. Step 5 brings them back together.
