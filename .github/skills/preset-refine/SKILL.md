---
name: preset-refine
description: 'Refine an existing Milkwave .milk preset instead of converting a new shader: retune the audio reaction (calmer/stronger, smooth vs attack, hue/colour amplitude), add or adjust a mouse tilt/camera reaction, fix a preset that is too extreme or too static, or verify and redeploy an edited preset. Applies the preset skill''s version contract, toolchain and verification gates. stop after 3 passes/attempts to avoid endless cycles and get user feedback. running this skill shouldnt take longer than 3 minutes.'
argument-hint: 'Path of the .milk preset + what should change (e.g. "v2 too strong", "hue towards pink", "add mouse tilt")'
---

# Milkwave preset refinement

Changes an existing preset in place — its audio reaction, colour behaviour, mouse reaction or a
specific visual parameter — without re-converting the shader.

The conversion contract, code shapes, pitfalls and harness details live in the companion
**preset** skill. Read the relevant parts before editing; do not invent a second convention:

- `../preset/SKILL.md` — procedure, hard rules, symptom table (step 6 audio, step 7 mouse)
- `../preset-convert/references/audio-reactivity.md` — version/intensity/shift contract, amplitudes
- `../preset-convert/references/hlsl-pitfalls.md` — compiler errors and the mechanical fix pass
- `../preset-convert/references/preset-format.md` — file format and verification gates

## Inputs

- The `.milk` path (usually given as the `Release\resources\presets\...` file).
- The requested change in the user's words ("v2 is too extreme", "hue towards pink", "add mouse
  tilt", "reaction is invisible").
- If the request is ambiguous, state the interpretation you will implement, then do it — the
  gates below prove whether it works.

## Live preset only

Edit the preset in `Release\resources\presets\<collection>\<file>.milk`.
Do not create or update a copy under `Visualizer\resources\presets\`.

The live file must remain BOM-free (`4D 49 4C 4B`), with `comp_1..N=` sequential and no trailing
newline.

## Procedure

1. **Read the preset end to end** and list every reaction point it already has (audio `#ifdef`
   blocks, colour terms, mouse use, zoom/pan). Use the code, not the comments — comments drift.
   ```powershell
   powershell -NoProfile -File C:\Source\Milkwave\.local\shader-tools\compcode.ps1 `
     -Mode get -Milk "<live .milk>" -Txt C:\Source\Milkwave\.local\shadertoy\work\refine.txt
   ```
2. **Plan the smallest change** that satisfies the request. Prefer retuning an existing
   parameter over adding a new effect; never add or remove geometry, and never let the base look
   (quiet, no button, version 3) depend on audio or mouse.
3. **Edit** the extracted text, then write it back (this renumbers `comp_N=`), strip the trailing
   newline and keep the file BOM-free:
   ```powershell
   powershell -NoProfile -File C:\Source\Milkwave\.local\shader-tools\compcode.ps1 `
     -Mode set -Milk "<live .milk>" -Txt C:\Source\Milkwave\.local\shadertoy\work\refine.txt
   ```
   Never renumber by hand, never `Set-Content -Encoding UTF8`.
4. **Keep the contract** (details in the preset skill):
   - v1 = `*_smooth` (calm), v2 = `*_att` (accent), v3+ = static; every audio term inside
     `#ifdef vis_version … #else … #endif`, every branch ending in `* vis_intensity + vis_shift`.
   - `vis_version`, `vis_intensity`, `vis_shift`, `bass_smooth`, `mid_smooth`, `treb_smooth`,
     `vol_smooth` are Milkwave-only defines: nothing outside the `#ifdef vis_version` block may
     name them (not a declaration, ternary or helper), and the `#else` branch is the version-2
     behaviour without the intensity/shift tail, so the preset still compiles and reacts in
     other MilkDrop variants.
   - Mouse terms never inside the audio guard, always scaled by `saturate(mouse.z)`.
   - Prefer tilting the scene / turning the camera over global zooms.
5. **Compile** before rendering anything (60 s limit, kill on `TIMEOUT`):
   ```powershell
   $exe = 'C:\Source\Milkwave\.local\shader-tools\check\bin\Debug\net8.0\shadercheck.exe'
   $p = Start-Process $exe -ArgumentList @("`"<live .milk>`"") -PassThru -NoNewWindow `
          -RedirectStandardOutput "$env:TEMP\sc.out"
   if (-not $p.WaitForExit(60000)) { Stop-Process -Id $p.Id -Force; 'TIMEOUT' } else { Get-Content "$env:TEMP\sc.out" }
   ```
   Add `'--dump','wrapped.fx'` to inspect which preprocessor branch was compiled.
6. **Verify the audio gates** on the live copy:
   ```powershell
   powershell -File C:\Source\Milkwave\.local\shader-tools\audio-verify.ps1 `
     -Preset "<abs Release .milk>" -Version 1 -Bands '0,1,1;2,1,1'
   ```
   Repeat with `-Version 2` and `-Version 3`. Expected: v1/v2 differ per band setting, v2's
   spread is only *slightly* larger than v1's, v3 gives one MD5 for every setting. Record the
   numbers — they are the before/after evidence. Use `-LoadWaitSeconds 16`: a shorter wait can
   still catch the pre-load transition and report a bogus spread (a v1 term once measured 0.15
   when the real value was 2.23, and v3 looked like it was reacting). If a number does not move
   after a coefficient change, re-measure before editing again.
7. **Verify the mouse gates** if the reaction uses `mouse`: freeze (`VAR_TIME=0`,
   `AUDIO_TEST=1,1,1`, `HUE_AUTO=0`, `COL_HUE=0`), make the window topmost, then send
   `WM_RBUTTONDOWN`/`WM_RBUTTONUP` (0x0204/0x0205) with `SendMessage`, **not** `mouse_event`.
   Expected: `released` = `baseline` (same MD5) and two different pointer positions give
   different frames. Heavy raymarchers (128-iteration Mandelbrot, AA loops) need **1.2 s+ after
   `CAPTURE` before reading the newest PNG** — a 900 ms wait reads the *previous* frame and fakes
   `left != right: False` / `released == baseline: False`. If both fail at once, suspect timing
   first, then add a temporary 4x-amplified coefficient to prove the uniform arrives.
   Restore topmost, the clock and the pointer afterwards, and finish with
   `HUE_AUTO=0` — auto-hue must be **off** when the session ends (never send `HUE_AUTO=1` to
   "restore" it; the user expects it off after preset work).
8. **Report**: confirm the live file is valid and report the measured before/after table plus
   anything you deliberately left alone.

## Calibration defaults (the fixes that keep coming up)

- **"v2 is too extreme"** — the usual overshoot. `aRng` goes from `0.45` to `0.34` (leave v1 at
  `0.34`, not `0.26`), colour scales go down by roughly 20 %, and hue/colour swings are capped at
  about `1.5 rad` (~85°). v2 should read as an accent, not a jump.
- **"v1 is too subtle"** — the most frequent complaint on this project, and usually the preset's
  fault, not the user's: `*_smooth` bands are averaged, so the same numeric amplitude moves far
  less than in v2. Do **not** start v1 at `aRng 0.26` — that reads as almost static in music.
  Start at `0.34` and check the gate: v1's spread should be at least ~`0.7x` v2's, and if it is
  below half, raise the coefficient until it is not (on `Blue Red Shiny 2` the tube-radius v1
  term needed `1.0` against v2's `0.5`). Only then consider raising `vis_intensity` for the user.
- **"reaction is invisible"** — wrong `smoothstep` argument order (`smoothstep(0,2,x)`), an `_att`
  band in the v1 branch, the block outside `shader_body`, or `vis_intensity` applied twice.
- **"make it hue towards <colour>"** — rotate around the grey axis instead of scaling channels
  (channel gains cannot create a hue that is not there; a blue scene has no red to boost):
  ```hlsl
  float3 hueRotate(float3 c, float a)
  {
    float3 k = float3(0.57735027, 0.57735027, 0.57735027);
    float ca = cos(a), sa = sin(a);
    return c * ca + cross(k, c) * sa + k * dot(k, c) * (1.0 - ca);
  }
  ```
  Drive it with `saturate(aBe) * k`, where the resulting angle `saturate(aBe) * k` stays at or
  below about `1.5 rad` (~85°); `hueRotate(c, 0)` is exactly `c`.
- **"add mouse support"** — camera yaw/pitch or a `uv` tilt, gated by `saturate(mouse.z)`; no
  re-normalize after the rotation, otherwise the un-pressed frame is no longer bit-identical.
- **"mouse is too tame"** — the recurring default. `mouse.x/y` only spans `0..1`, so a factor of
  `0.3` means barely `±0.15 rad` at the pointer's usual range. House values in `Milkwave\42`:
  `uv` tilt `0.5`, camera yaw `0.7 .. 1.3`, pitch `0.45 .. 0.75`. To fix an existing preset raise
  its constants by about `1.7x` (keep the `saturate(mouse.z)` gate and the no-re-normalize rule),
  then re-run the mouse gate (`released` must still equal `baseline`).
- **"it should move/change on its own, within a mouse range"** — feed the shader a *virtual* pointer
  driven by `time` and fall back to the real one while the button is held. A sine amplitude of `a`
  covers the normalized box `0.5±a`, so `a = 0.4` spans exactly `0.3 .. 0.7`:
  ```hlsl
  float2 drift = float2(0.4*sin(time*0.141), 0.4*sin(time*0.087 + 1.7));
  float2 mp = (mouse.z > 0.0) ? mouse.xy*2.0 - 1.0 : drift;             // m-space, ±1
  ```
  The frequencies are in *shader* time, and Milkwave's clock runs faster than the wall clock (the
  debug HUD shows the factor — 3.01x in the session that tuned this), so `0.141/0.087` is a
  shader-time period of ~45 s / ~72 s and ~15 s / ~24 s on screen. `0.047/0.029` was judged too
  slow, `0.141/0.087` right; treat `0.05 .. 0.15` as the usable band and expect the user to ask for
  "n x faster" rather than for absolute numbers. Keep the debug-only parts (grid, pointer overlay)
  behind `mouse.z > 0.0`. The frozen-clock mouse gate still applies unchanged: with `VAR_TIME=0`
  the drift is constant, so `released` == `baseline`.
- **"audio should affect <thing>, and the current size is the maximum"** — the house
  `aFac = (1 - aRng*0.5 + smoothstep(0,2,band)*aRng)` form is centred on `1` at *mid* level, so it
  reaches its maximum at half volume and then clamps: useless for a "swells up to the current look"
  request. Map the band directly instead and keep the contract in the tail:
  `float sz = saturate((0.50 + 0.50*smoothstep(0,2,band)) * vis_intensity + vis_shift);` — `0.5` at
  silence, exactly `1.0` (the untouched preset) at `band >= 2`, and the mid range still moves. For
  a glow that falls off as `1/theta^2` (`baseCol/(1.00001 + dot(rd, l))` in the eel shader),
  multiplying the amplitude by `sz*sz` scales the visible radius by `sz`, so the "sun" keeps its
  shape instead of just dimming; the static branch is the plain `1*vis_intensity+vis_shift` tail,
  which makes version 3 bit-identical to the pre-refinement preset.
- **v1, v2 and v3 all report nearly the same spread** — before touching the shader, suspect a stale
  frame: re-run the gate. One `-Version 3` run here reported B spread 19.38 (same as v1/v2) while a
  repeat on the identical file gave one MD5 and spread 0.
- **"still reacts at version 3"** — a second audio block without the `> 2` branch, or an audio
  term used outside the guard.
- **Know which line family you are widening.** In `Eye of Phi`-style shaders the picture has two:
  `gm()` draws the raster/straight lines (the "laser" beams from the centre) and its 4th argument is
  an *exponent* — `(1.0-pow(abs(s), w))`, so a **larger** `w` thickens and brightens them; `ds()`
  draws the spirals and takes a real width in uv/pixel units (`px*2.0` is 2 px). Multiplying the
  `ds()` width, as a first attempt here did, thickens the swirls and not the beams the user meant.

## Guardrails

- Never create or update a Visualizer copy, and never change the attribution/license header.
- Do not touch `.vscode\tasks.json`, `settings.ini`, `precompile.txt`, or other preset folders.
- For a large rewrite, keep a numbered copy in the live preset folder (`… 2.milk`) until the user
  has seen the result.
- A big reaction change is not a licence to change the composition; compare a capture before and
  after with `render-test.ps1` + `stats.ps1`.
- After 5 failed attempts on the same symptom, stop and report what was tried.
- Leave the Visualizer in a clean state: `HUE_AUTO=0`, `VAR_TIME=1`, `VAR_FRAME=1`,
  `AUDIO_TEST=off`, `VAR_VERSION=1`, window topmost state and pointer position restored.
  Auto-hue left on is the most common leftover.
