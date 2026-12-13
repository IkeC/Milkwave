# IkeC presets

Working notes for the `IkeC - ...` presets in `Release\resources\presets\Milkwave\Conv`.
Reference preset: `cope - strange attractor [flexis let it grow mix] (Jelly 5.56 [volume noise zoom-in]).milk`.

Update at the end of every session. Describe only the presets that exist **right now**: current state,
plus rules/gotchas that still change a decision. No history (it lives in `Conv\intermediate`), no
changelogs, no superseded verdicts. Compress instead of appending.

## Toolchain (`.local\shader-tools`, use these, do not hand-roll)

```powershell
# read / write the comp code (set renumbers comp_1..N, strips the trailing newline)
powershell -NoProfile -File .local\shader-tools\compcode.ps1 -Mode get -Milk <abs.milk> -Txt $env:TEMP\c.txt
powershell -NoProfile -File .local\shader-tools\compcode.ps1 -Mode set -Milk <abs.milk> -Txt $env:TEMP\c.txt
# compile (60 s, kill on TIMEOUT): prints "COMPILE OK (...)"/"COMPILE FAILED"/error line
$exe='.local\shader-tools\check\bin\Debug\net8.0\shadercheck.exe'
$p=Start-Process $exe -ArgumentList @("`"<abs.milk>`"") -PassThru -NoNewWindow -RedirectStandardOutput $env:TEMP\sc.out
if(-not $p.WaitForExit(60000)){Stop-Process -Id $p.Id -Force;'TIMEOUT'}else{Get-Content $env:TEMP\sc.out}
.ipc: ipc-send.ps1 -TargetPid <pid> -Messages 'VAR_TIME=1','CAPTURE' -WaitMs 250
# measure a capture: black/lit disc radius in r units + centre pixel, MAPD between two frames, luma/detail
disc-radius.ps1 -Path <png> -Mode black|lit    # r = radius_px / image_height (0.5 = half height)
imgdiff.ps1 -PathA <png> -PathB <png>           # MAPD 0..255 + identical-pixel %
framestat.ps1 -Path <png>                       # luma/detail (spot a blown-out or flat frame)
regionstat.ps1 -Path <png> -RMin 0 -RMax 0.35   # luma/sd(contrast)/detail/colour inside an r band

audio-verify.ps1 -Preset <abs.milk> -Version 1|2|3 -Bands '0,1,1;2,1,1' -LoadWaitSeconds 16
```

- `.milk` must be **UTF-8 without BOM**, `comp_N=` sequential, no trailing newline, `warp_1=` on its own
  line. A BOM silently disables the comp shader (black frame, no error).
- **Never split or insert a raw line inside a `.milk`** (e.g. python `replace` that adds `\r\n`): the new
  line has no `comp_N=` prefix, the reader stops at that gap and the shader is truncated (`undeclared
  identifier`). Always edit the extracted text, then `-Mode set`.
- PowerShell here-strings drop the final newline; joining two blocks merges the last comment line with
  the next code line. Append with an explicit `` `r`n `` between the parts and re-read the result.
- The Event Horizon seed carries **CR CR LF**: normalise `\r\n` then stray `\r` before splitting.
- `shadercheck` only compiles the comp shader; a broken warp shader passes. Only a capture proves a preset.

## Deterministic time sampling (the fastest loop)

```powershell
# 1. factor FIRST (0.04, i.e. 0.01 effective), 2. zero the clock, 3. THEN load the preset (this makes
# fStartTime = 0), 4. SET_TIME = T / (0.25*factor)  ->  shader time == T
ipc: VAR_TIME=0.04 ; SET_TIME=0 ; PRESET=<abs.milk>
ipc: SET_TIME=100*T ; CAPTURE           # wait ~350 ms before reading the PNG
# T is the preset's *engine* time (Event Horizon: black phase 132 s -> T = 132*u, inverted phase
# 29.4 s -> T = 132 + 29.4*u).
```

- `GetTime() = m_time*factor*0.25 + offset` (the Time factor is a multiple of the default speed) and the
  preset reads `time = GetTime() - fStartTime`, where
  `fStartTime` is the clock at load. Setting `VAR_TIME` **after** loading leaves `fStartTime != 0` and
  every sampled phase is silently offset - this faked a "loop seam discontinuity" for a whole round.
- `VAR_TIME=0` breaks it (`GetTime` stays 0). `VAR_TIME` is a user setting: it is written to
  `Release\settings.ini` (`fTimeFactor`) and `audio-verify.ps1` resets it to `1`. Re-set it afterwards.
- Do **not** sample with a large factor: at `VAR_TIME=1` the clock advances a full second per wall second, so
  the `fStartTime` of two separate runs differs by up to 1 s and a seam comparison then compares different
  phases (MAPD looked like 53 that way).
- `PRESET_CHANGE_WITH_SONG=1` (the user's setting) changes the preset when a song changes: send
  `PRESET_CHANGE_WITH_SONG=0` for a measuring session and `=1` back, or a capture silently shows
  another preset.
- Capture filenames have 1 s resolution and the PNG can hold the previous frame: poll for a new file,
  then wait 350 ms.
- Frames are exactly reproducible at a given `SET_TIME`, so a repeat measurement must give the same
  numbers; if it does not, suspect the capture, not the shader.

## Where versions live

| Folder | What it is |
| --- | --- |
| `Conv` | working set: each preset's seed file plus its current variations |
| `Conv\intermediate` | **every** intermediate version ever produced, flat, append-only, nothing deleted or replaced |

- Name: `IkeC - <Preset> <NN> <variant>[- <label>].milk`, `NN` = round, `<variant>` = number or `base`.
- **Save before overwriting**: any round that replaces `Conv` is first copied into `intermediate`;
  saving a round is a copy, never a move of the only copy.
- **"Keep version X"**: copy it byte for byte to `IkeC - 0 KEPT <Preset> vX - <label>.milk` (the `0`
  sorts it to the top) and never touch it again; the next round derives from it.
- **"Dump these"**: copy to `IkeC - <Preset> <NN> dumped <variant>[- <label>].milk`, next free `NN`.
- Some files there are the broken attempts of their round and do not compile; `Conv` is always valid.

## Current state

`Conv` holds each preset's seed (`IkeC - <Preset>.milk`) plus its current numbered variations.
The Visualizer's animation speed default is **0.20x** since v4.3, so one Event Horizon cycle (161.4 s of
engine time) takes about 13.5 min on screen; raise `VAR_TIME` while judging motion (2.7 min at 1.00x) and
play a long cycle at 1x only once at the end.

| Preset | What it is |
| --- | --- |
| `IkeC - Event Horizon` (single file) | Lensed liquid fall cycle, 161.4 s of engine time: the **black phase lasts 132 s** and the inverted phase 29.4 s (`period`/`durA`/`tc` + `u = lerp(tc/durA, (tc-durA)/(period-durA), inv)`), so the horizon grows at about a **fifth** of its old rate - that is the only slow part, and slowing the whole preset instead was rejected. `RsA = Rh*exp(1.611*pow(u,2.637))`: the `u^3.8` exponent keeps the old pace up to ~100 s and then accelerates into a ~1.3 s full black (a `u^2` exponent felt too linear and made the full black too long; the user asked twice for more acceleration). **The breathing zoom is the only thing slowed down** (`zoomF = 1+0.030*sin(time*0.0245)`, a quarter of the old rate, ~256 s per breath) - slowing the whole preset with its own time scale made the lens and the field feel dead and was rejected. **Black phase** (`inv=0`): `RsA = Rh*exp(2.35*pow(u,3))`, `Rh = 0.120` - appears at full size (no ramp - the user rejected it) with the interior exactly 0 and a sharp edge; the `u^3` tail keeps the near-black window at ~1.5 s (a `u^2` exponent made the full black feel too long). **Inverted phase** (`inv=1`): filled circle swells out of a dot (`grow = lerp(0.12,1.0,smoothstep(0,0.03,u))`), bursts, fills the frame by `u=0.62` (`RsB`), then a **white circle** swells up *inside* the content at `Rw = 0.140 + 0.055*wGrow` (it briefly expands
to ~0.195 just before the loop end and recedes into the new horizon, reading as a supernova flash): `insideW = 1-smoothstep(Rw-0.022, Rw+0.048, r)`,
`wCol = lerp(float3(1.10), colC, 0.30*(1-blendW))` (texture while it swells, **solid white at the peak**),
`col = lerp(col, wCol, saturate((white+blendW)*insideW))`; the next cycle darkens it into the sharp horizon. `white = (1-inv)*(1-smoothstep(0,0.02,u))` (phase A), `blendW = inv*smoothstep(0.86,0.965,u)` (quick swell; a long slow ramp read as a pop and was shortened). Loop seam: the field is cross-faded to its cycle-start state (`fieldCol()` helper, `seamW = inv*smoothstep(0.78,0.995,u)`, second call with `time-58.8235`, `if (seamW > 0.002)`) and the horizon glow fades in after the seam (`hzIn = lerp(smoothstep(0,0.045,u), 1.0, inv)` multiplies every additive glow) -> MAPD ~4. Sphere/lens: `pSphere = c*0.55 + dirS*0.55*pow(saturate(r/Rs), 6.0)` - a **constant** sample scale, because `c*(0.55/Rs)` magnified the interior 5x while the disc was small and the lens only became visible once the disc was big; `wS = inv*edgeFade` with `edgeFade = saturate((1.02*corner-Rs)/(0.08*corner))` (a wider band faded the lens out too early), `kE = 0.195*aLens`. The infalling bubbles grow slightly with the audio band that matches their hue (see below). |
| `IkeC - Photon Sphere 1..5` | Procedural warped bands, palette across the radius. 1 wide slow orbit, 2 tighter bands, 3 inward drift, 4 most colourful, 5 silver sheen. |
| `IkeC - Singularity 1..5` | Slow liquid swirl, rotated and anisotropically scaled so shapes are not rectangular. 1 slowest drift, 2 wide colour bands, 3 slowest clock, 4 fastest/most colourful, 5 wide bands, quicker flow. |
| `IkeC - HAL 1..5` | Machined lattice, zoom 1.8-5.5 %, slow x/y drift, wandering pulsing red core. 1 circular, 2 diagonal, 3 wide slow, 4 figure-of-eight, 5 slowest zoom. |
| `IkeC - Collapse Cycle 1..5` | One-way spectral fall, no push-pull. 1 blue/violet, 2 teal/gold, 3 magenta/green, 4 warm/cool, 5 silver. |

`Event Horizon` is **one file** (`IkeC - Event Horizon.milk`). The user prunes variations themselves;
do not add `1`/`2` unless they ask, and never change its colours.

## Taste rules for new work

- Iridescent silver/white filaments on deep black, chromatic fringes, cool metallic violet/blue. Not
  flat neon, not pastel mush. The surface must flow and smear (liquid), never fine speckle.
- **Always the variations the user asked for** (default: 5 loadable `.milk` files), differing in
  motion, palette or structure - not just a number. Never reuse the reference's attractor shape.
- Slow, calm motion; large, few shapes.
- **No push-pull** unless asked: one-directional motion (orbit, fall, drift). A radial term times an
  audio level is always a push-pull. A slight breathing zoom (2-4 %) + slow pan is allowed only when
  asked, applied to the **field sample** so a disc stays fixed.
- **Several colours**: derivable from the noise field alone it collapses to one hue - spread the hue
  with the radius.
- **No straight edges** (screen border, mirror seam, polar branch cut, snapped-lattice border): remove
  the cause, do not hide it.

## Gotchas that changed decisions

- `comp_1..N` are read until the first gap -> see the toolchain rule above.
- **The noise field does not repeat with the cycle**, so a seam that shows the field jumps (MAPD ~60 with
  the field visible, luma 95 vs 140). Two working cures: fade the field out around the seam
  (`col *= lerp(smoothstep(0,0.06,u), 1.0-smoothstep(0.94,1.0,u), inv)`, apply the disc colour after it,
  gate MAPD < 1) or, when the content must stay visible, **cross-fade the field time** to the cycle start over
  the last ~20 % (`fieldCol()` helper called twice, second with `time-58.8235` inside `if (seamW > 0.002)`,
  gate MAPD ~5). Anything that only exists at one side of the seam (the horizon glow/rim, the white circle)
  must be faded in/out explicitly (`hzIn`, `white`, `blendW`), or the seam shows as a brightness step.
- The **lens of a growing disc** must not be scaled by `1/Rs`: `pSphere = c*(0.55/Rs)` magnifies the
  interior ~5x while the disc is small (smooth blur, no lens), so the effect only reads once the disc is
  big - the user then says it "appears too late". Use a constant sample scale plus the radial
  `dirS*pow(q,P)` bulge, and keep `edgeFade` narrow (0.08 of the corner) or the lens fades out before the
  circle reaches the screen edge.
- A disc that **pops in** is scaled by a ramp (`grow = lerp(0.12,1.0,smoothstep(0,0.03,u))` times the
  radius), never only faded, and the mask fade stays at or below the ramp. Use it for a disc that
  starts small (the inverted fill). **A ramp on the full-size black disc looked wrong to the user - the
  black horizon appears at r 0.12.** During the ramp give any `r/Rs` mapping its own floor
  (`RsS = max(Rs,0.055)`) or the centre samples outside the buffer.
- **Wide additive glows wash out the filled phase.** `edge` and the `0.34*exp(-max(r-Rs,0)*3.2)` halo are 1
  *inside* the disc, so they add a constant ~(0.3,0.4,0.7) over the whole interior and the fill reads pale,
  flat and colourless next to the outside field. Multiply every wide term by `shadow`; only the narrow
  `ring`/`ring2`/`rim` highlights stay unshadowed. Gate with `regionstat.ps1`: interior luma/sd/detail must be
  in the same league as an annulus of the field.
- A disc preset must cut **every** additive term: `exp(-max(r-Rs,0)*k)` is 1 inside and the wide halo
  floods the interior. Multiply the finished colour once, `col *= shadow` with
  `shadow = smoothstep(Rs-0.0035, Rs+0.0035, r)`, after all glows.
- Zoom/pan a disc preset by moving the **field sample**, never `uv`/`c` before `r` (the disc must stay
  fixed while the liquid moves).
- Anything sampled outside the buffer returns black: keep pans ~0.02 of the frame in a feedback warp
  (a wider drift needs a lower frequency), fade snapped lattices back to the plain sample in a border
  band.
- Avoid `atan2` (branch cut): use `cc.x/rr`, `cc.y/rr` as phase. `length()`/`normalize()` can fail in
  the legacy compiler - use `lenv(v) = sqrt(max(dot(v,v),1e-6))`. `smoothstep(a,b,x)` needs `a<b`.
  No `mix()` - it is `lerp()`. Never reuse the wrapper names `uv`, `uv_orig`, `ang`, `rad`, `hue_shader`.
- `pal = 0.5+0.5*cos(...)` needs phase offsets ~1/3 apart, else the palette turns grey/white.
- Feedback gain stays < 1; if it rides a noise field, tone-map **and** floor it, or the same preset
  looks white-hot in one capture and black in the next.
- The debug HUD (`N`) breaks the audio gate (v3 frames differ by ~0.1): `SEND=0x4E` off, measure, on again.

## Infalling bubbles (Event Horizon black phase)

`bubbleLayer(float2 c, float r, float Rs, float corner, float tNow)` -> `float4(additive rgb, occlusion)`:
18 bubbles, polar `bRad = corner*1.15*pow(1-u,0.55)` with `u = frac(bubT*(0.0175+0.00875*h2))` (a trip takes 40-80 s of engine time). `bubT` is the **phase-relative** time (`tc - durA`), not `time`: with a random phase offset the first frame of the black phase showed bubbles in mid-flight near the centre. Every bubble must start its trip at the phase start, when it is still outside the frame..
**The exponent must be < 1** so the radius falls slowly at first and then rushes - `pow(1-u,1.4)`
decelerates and reads as drifting, not as being pulled in.

- Motion is a **spiral**, not a straight radial drop: `bAng = 6.2831*h1 + sgn*(0.6+0.5*h3)*corner*0.6 /
  max(bRad,0.03)` winds up as the bubble closes in, and the streak axis `eax/eay` is tilted by
  `tw = 0.4*sgn` off the radius to keep the motion blur tangential.
- Shape: radial/tangential split `dr = dot(dv,eax)`, `dt = dot(dv,eay)`, `e = sqrt((dr/el)^2+dt^2)`.
  `el = 1 + 1.5*grav^2` **elongates along the fall only** (grav `= 1-smoothstep(Rs*1.02+0.01, Rs*2.0+0.06, bRad)`, i.e. only the last stretch before the horizon),
  so a bubble is round far out and oval when pulled in. `el` > ~2 reads as a comet streak.
- `size = 0.0035 + 0.042*pow(saturate(bRad/corner), 1.5)`: big at the screen edge (~0.045), tiny at the hole (0.0035).
- Randomness from a **golden-ratio sequence** (`frac(fk*0.618...)`), not `sin(k*12.9898)*43758.5453`:
  the sin hash clusters the angles on one side of the disc - the bubbles all appeared at the right edge.
- The trip is a fixed radial fall from `corner*1.15` (`bRad`); `grav`, `size` and the spiral all key
  off `bRad/corner` or `Rs`. Remapping the trip onto the *remaining* band (spawn at the rim, `path`)
  looked wrong early on - the bubbles crowded the hole - so keep the plain radial law and accept that
  with a very large hole only the outer band carries bubbles.

## Orbiting bubbles (filled sphere)

`orbitLayer(float2 c, float Rs, float corner, float tNow, aBass, aMid, aTreb)` -> same `float4`
convention: 32 bubbles at `orbRad = Rs*(0.05+0.87*h2)` (right through the centre - a 0.30 inner limit left the middle empty), angle `+ sgn*tNow*(0.030+0.045*h3)` (a full
orbit every ~45-90 s), no inward pull. They must look like they sit *inside* the sphere, so each one
gets a **depth** `dep = frac(fk*0.382+0.43)` that drives size
(`(0.002+0.042*pow(saturate(Rs/corner),1.7)) * (0.55+0.45*h2) * szA * lerp(0.40,1.0,dep)`) and opacity
(`alpha = lerp(0.10,1.0,pow(dep,0.55))` - the 0.55 exponent keeps more of them nearly opaque, and the
  0.10 floor leaves a few barely visible ones for depth): big and solid in front, small and see-through behind. They therefore
start tiny when the sphere is small and reach at most the infalling bubbles' size.

The **supernova swallows them all at once** (the user asked for that explicitly): `nova =
smoothstep(0.940,0.985,u)` (only at the very end of the flash; they must still be lit while the
supernova disc is on screen, so their own fade runs to `u = 1.0`) lerps the layer to `float3(1.45)*saturate(orb.a*2.2)` and
`orb *= 1-smoothstep(0.94,0.995,u)`, so they light up together and vanish together instead of each
fading on its own. The white circle itself fades out fast in the next cycle
(`white = (1-inv)*(1-smoothstep(0,0.010,u))`, ~1.3 s of engine time).
- Colour: **white rim, translucent hued interior** (the user corrected a all-white and then an
  all-hued version): `acc += rimB*1.70*float3(1.04,1.04,1.08)*on` plus
  `acc += fillB*lerp(1.0,3.2,grav)*fillC*on`, with `fillC = lerp(float3(1), 0.5+0.5*cos(6.2831*
  (float3(0,0.33,0.67)+h3)), 0.95)` - one random hue per bubble, strong (the user asked for "less
  transparency" twice). Rim width comes from `exp(-abs(e-size)*700)`; a lower constant (520) reads as
  a thick tube. **No specular spot** (removed by the user); `occ` <= ~0.45.
- `grav` also turns the bubble solid white (`bubC` lerped to `float3(1.12)` and the fill scaled
  `lerp(0.9, 3.2, grav)`, which saturates past 1.0), and kills the specular.
- Bright fields swallow additive sprites: return an `occ` mask and composite
  `col = col * (1.0 - 0.20*bub.a) + bub.rgb`. Keep `occ` <= ~0.45 or it looks like a hole.
- Gate: `(1.0 - inv)*smoothstep(0.0,0.05,u)` (black phase only, after the loop seam) and let the
  `col *= shadow` mask cut them at the horizon.
- **Audio: size only, per hue** (blue = bass, green = mid, red = treb). `bubbleLayer` also takes
  `aBass, aMid, aTreb`; the band is picked from the bubble's own hue:
  `wgt = saturate(hueC-0.42); wgt /= sum(wgt); aBand = wgt.r*aTreb + wgt.g*aMid + wgt.b*aBass;`
  then `szA = 1 - 0.35*saturate(1-aBand) + 0.75*saturate(aBand-1)` multiplies `size` (~0.92 .. 1.21).
  The three factors follow the preset's `#ifdef bass_smooth` / `(int)vis_version > 2 ? 1.0` pattern, so
  version 3 stays bit-identical (gate: one MD5).

**Helper pitfalls (cost me three compile rounds).** A function parameter may **not** be called `time`
(the wrapper expands it, error `unexpected token '.'`); local names `ang`, `rad`, `uv`, `uv_orig`,
`hue_shader` are reserved too. Edit `.milk` patches from a **temp `.py` file** rather than an inline
here-string - PowerShell mangles long escaped strings, and `"\\r\\n"` in the Python source writes a
literal backslash-`r` into the shader, which the compiler reports as `unexpected token '\'` on the
merged line.

**A full black window at the end of the black phase.** Without one the corners stay lit by the wide
halo (`0.34*exp(-max(r-Rs,0)*3.2)), so the frame never goes completely black before the inversion. Fade
everything out over the last ~0.5 s of the phase A: `col *= lerp(1.0 - smoothstep(0.990, 0.9962, u),
1.0, inv);` right before `ret`. Gate: a capture at `u ~ 0.998` must give luma 0.0.

## Mouse (Event Horizon)

Hold a button and move the pointer to look around: `look = (mouse.xy*2-1)*0.22*saturate(mouse.z)` is
subtracted from `c` before `r` is computed, so the disc, the bubbles and the plasma pan together like a
camera (shifting only the field `pan` was rejected). Never scale `uv`/`c` before `r` for
zoom/breathing. Gate: `released` must be bit-identical to `baseline`
(`mouse.z = m_mouseDown ? 1 : 0`, `mouse.y` is flipped by the engine) and two pointer positions must
give different frames - `mouse-gate.ps1` does this, but it loads the preset only once and the
auto preset rotation (60 s) can swap it mid-run; re-send `PRESET=` before every capture when the
visualizer is left running.

## Workflow

1. Load by **absolute path** (`PRESET=`), wait, `CAPTURE`, read the newest PNG. Relative paths do not load.
2. Verify with `shadercheck`, then with captures: geometry (`disc-radius`), seam (`imgdiff`), audio gate
   (`audio-verify` v1 reacts / v3 one MD5), mouse gate if the preset uses `mouse`.
3. Archive the round into `intermediate`, refresh `preset-variants\index.html` (the page the user keeps
   open; images named `EH *.png` etc.), then update this file.
4. Leave the Visualizer clean: `HUE_AUTO=0`, `AUDIO_TEST=off`, `VAR_FRAME=1`, `VAR_VERSION=1`,
   `VAR_TIME=1` (the user's speed - it persists into `settings.ini`), preset reloaded. **Never send
   `PRESET_CHANGE_WITH_SONG`** as part of the cleanup: it is the user's setting. Toggle it only while
   measuring (`=0` keeps a song change from swapping the preset mid-capture) and afterwards restore the
   value found in `settings.ini`, never a hard-coded 1.
