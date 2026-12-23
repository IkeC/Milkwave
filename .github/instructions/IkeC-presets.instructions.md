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
  then wait 350 ms. A file is only new if the *name* changes, so two captures inside one second
  overwrite each other - give consecutive shots >1 s or the second one silently reuses the first.
- **A `PRESET=` sent inside a multi-message `ipc-send.ps1` burst (500 ms apart) can be dropped**
  (the capture then still carries `szPresetStartup`'s name, here `CaYaDev - Event Horizon`). Send the
  preset on its own with `-WaitMs 1000` or use `eh-shot.ps1`, and always check the capture's file
  name before trusting a measurement.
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
| `IkeC - Event Horizon` (single file) | Lensed liquid fall cycle, 161.4 s of engine time: **black phase 132 s**, inverted phase 29.4 s (`period`/`durA`/`tc`, `u = lerp(tc/durA, (tc-durA)/(period-durA), inv)`). `RsA = Rh*exp(gA + extraA*smoothstep(0.90,0.993,u))` with `gA = 1.611*pow(u,2.637)`, `gEnd = 1.611*pow(0.993,2.637)`, `extraA = log(cover/Rh) - gEnd` (`Rh = 0.120`): the old slow-then-rushing curve up to `u 0.90`, then the horizon **flies past the frame corner** so the hole itself swallows the screen - ~1.6 s of complete black (luma 0.2) with no fade (`zoomFly = 1 + 0.55*(1-inv)*smoothstep(0.90,0.99,u)` zooms the field sample too so the background rushes out); the interior is exactly 0 (`col *= shadow` after every glow) and the disc appears at full size (a ramp was rejected). **Inverted phase**: filled sphere out of a dot (`grow = lerp(0.12,1.0,smoothstep(0,0.030,u))`, `RsB = 0.050+(cover-0.050)*(1-pow(1-tGrow,2.2))*grow`, `tGrow = saturate(u/0.62)`) that bursts and fills the frame, then a **white circle** swells inside the content at `Rw = 0.060+0.135*wGrow`, `wGrow = lerp(1-smoothstep(0,0.035,u), smoothstep(0.86,0.975,u), inv)`: `insideW = 1-smoothstep(Rw-0.022,Rw+0.048,r)`, `wCol = lerp(float3(1.10,1.10,1.16), colC, 0.30*(1-blendW))` (textured while it swells, **solid white at the peak**), `col = lerp(col, wCol, saturate((white+blendW)*insideW))`, `white = (1-inv)*(1-smoothstep(0,0.010,u))`, `blendW = inv*smoothstep(0.860,0.965,u)`. Sphere/lens: `pSphere = c*0.55 + dirS*0.55*pow(saturate(q),6)` - a **constant** sample scale (scaling by `1/Rs` magnified the interior and made the lens appear too late); `wS = inv*edgeFade` with `edgeFade = saturate((1.02*corner-Rs)/(0.08*corner))`, `kE = 0.195*aLens`. Field time `tm = time*0.026`, breathing zoom `zoomF = 1+0.030*sin(time*0.098)`, pan `panF` at 0.055/0.047. Loop seam: the field is cross-faded to the cycle-start state (`seamW = inv*smoothstep(0.78,0.995,u)`, second `fieldCol` call with `tm - 161.4*0.026`) and every glow is gated by `hzIn = lerp(smoothstep(0,0.045,u), 1.0, inv)`. Also carries the infalling bubbles (below), the orbiting bubbles (below) and a mouse look-around that pans the whole scene (`look = (mouse.xy*2-1)*0.22*saturate(mouse.z)` subtracted from `c` before `r`). |
| `IkeC - Photon Sphere 1..5` | Procedural warped bands, palette across the radius. 1 wide slow orbit, 2 tighter bands, 3 inward drift, 4 most colourful, 5 silver sheen. |
| `IkeC - Singularity 1..5` | Slow liquid swirl, rotated and anisotropically scaled so shapes are not rectangular. 1 slowest drift, 2 wide colour bands, 3 slowest clock, 4 fastest/most colourful, 5 wide bands, quicker flow. |
| `IkeC - HAL 1..5` | Machined lattice, zoom 1.8-5.5 %, slow x/y drift, wandering pulsing red core. 1 circular, 2 diagonal, 3 wide slow, 4 figure-of-eight, 5 slowest zoom. |
| `IkeC - Collapse Cycle 1..5` | One-way spectral fall, no push-pull. 1 blue/violet, 2 teal/gold, 3 magenta/green, 4 warm/cool, 5 silver. |
| `IkeC - Energy Bliss` (single file) | Recreation of Windows Media Player 10's Energy Bliss (Averett & Associates; reference: `ryancircelli/wmp-legacy-visualizers` -> `averett/mp10`). Deep blue sky gradient to a pale horizon glow, drifting translucent clouds, soft caustic water shimmer and the 36-column equalizer panel along the bottom. Audio drives the bars, the cloud brightness and the caustic (v1 calm, v2 snappy, v3 static). Hold the right mouse button and move the pointer: clouds parallax, sky/caustic pan. See the Energy Bliss section below. |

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
  the last ~20 % (`fieldCol()` helper called twice, second with `tm - 161.4*0.026` inside
  `if (seamW > 0.002)`, gate MAPD ~5 at equal dt). Anything that only exists at one side of the seam (the horizon glow/rim, the white circle)
  must be faded in/out explicitly (`hzIn`, `white`, `blendW`), or the seam shows as a brightness step.
- Measure a seam like for like: `imgdiff` across the seam must be compared with a pair the same `dt`
  apart inside a phase (0.04 s here = MAPD 5.5 inside the supernova, ~57 across the seam). The ~57 is
  not the field: `blendW` reaches 1 at the peak so the white disc is solid white just before the flip
  and textured (`0.30*(1-blendW)`) right after - the same value in round 39, so not a regression.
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
- **The user's album cover overlay is drawn into captures**: `CoverStyle=3` (fullscreen) at
  `CoverOpacity=12` puts a 12 % photo over the frame (looks like big soft blobs - it was mistaken for
  clouds for a while). Send `COVER_DISPLAY_MODE=2` and `SONG_DISPLAY_MODE=2` while measuring and
  restore `=0`/`=0` afterwards (`CoverDisplayMode=0`, `ShowSongInfo=1` in settings.ini).
- `sampler_noisevol_hq` is 32^3 with `zoom_factor=4` (8 cubic lattice cells) AND its bytes wrap
  (`rand()%216 + 108` -> 0..67 | 108..255): thresholding it gives giant blobs with hard contour
  edges, not clouds. For clouds/caustics use own `hash21` value noise:
  `hash21(p) = frac((p3.x+p3.y)*p3.z)` with `p3 = frac(float3(p.x,p.y,p.x)*0.1031); p3 += dot(p3,
  p3.yzx+33.33);` (no sin). Keep the octave loop (`for (int o=0; o<4; o++)`): unrolled 4 octaves x
  4 clouds compiled in 23 s, looped in 5 s (and 17.5 kB vs 24.5 kB).
- **Desktop Mode (`WindowDesktopMode=1`) hides the real render window**: the process'
  `MainWindowHandle` is a 1x1 `MilkwaveDesktopController`; the actual window is a
  `Direct3DWindowClass` child of `Progman\SHELLDLL_DefView` (rect 0,0,1280,800). `mouse-gate.ps1`
  sends WM_RBUTTON* to MainWindowHandle, so it reports `left != right: False` even when the mouse
  code is right - send them to the Direct3D window instead (and verify mouse.x/mouse.y with a
  `ret = mouse` probe). In a remote/sandbox session `SetCursorPos` can snap back within ~0.5 s: move
  the pointer right before the CAPTURE write, not before a sleep.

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
convention: 32 bubbles at `orbRad = Rs*sqrt(0.02+0.93*frac(fk/32+0.137))` (area-uniform, stratified
over the radius - a plain `0.05+0.87*h2` uniform-in-radius list clumped them toward the middle and
was rejected as "not equally distributed"), angle `+ sgn*tNow*(0.030+0.045*h3)` (a full
orbit every ~45-90 s), no inward pull. They must look like they sit *inside* the sphere, so each one
gets a **depth** `dep = frac(fk*0.382+0.43)` that drives size
(`(0.002+0.042*pow(saturate(Rs/corner),1.7)) * (0.55+0.45*h2) * szA * lerp(0.40,1.0,dep)`) and opacity
(`alpha = lerp(0.03,0.80,pow(dep,1.5))` - the user asked twice for **more** transparency: the whole
sphere is dimmer now, the `1.5` exponent pushes most of them into the low range and the `0.03` floor
leaves a few that are almost invisible, while the 0.80 cap keeps a handful clearly solid): big and
solid in front, small and see-through behind. They therefore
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
  The three factors follow the preset's `#ifdef vis_version` block (see the rule below), so
  version 3 stays bit-identical (gate: one MD5).

## Energy Bliss

Single file `IkeC - Energy Bliss.milk`; reference screenshots in `preset-variants\Energy Bliss *.png`.
No frame feedback (warp `ret = 0`, comp ignores `sampler_main`).

- **Sky**: `t = uv.y`, glow centred `(0.5, 0.79)` with `exp(-(gx*gx*6 + gy*gy*18))`, `col = (0.071 +
  0.470 t^2 + 0.470 g, 0.157 + 0.588 t + 0.275 g, 0.471 + 0.431 t + 0.157 g)` (the `art.ts` sky of the
  reference, in the reference's byte/255 values). Keep the glow centre near 0.79 or the bottom is flat.
- **Caustic**: custom value noise (`hash21` Hoskins + bilinear `vnoise`), two layers `nA/nB`
  (frequencies 2.7/3.3 and 4.3/5.1, slow drift `tm*0.045`), `nn = 0.66 nA + 0.34 nB`, bright thin
  filaments `c = saturate(1 - abs(nn - 0.5) * 7); cau = c^3`, weighted by `water = smoothstep(0.25,
  0.98, uv.y)`, added `* float3(0.58, 0.66, 0.75) * 0.16 * aCau`; the same noise refracts sky and
  clouds (`refr = (float2(nA, nB) - 0.5) * 0.040 * (0.25 + 0.75 water) * aCau`). At `* 3.4`, pow 6,
  `0.11` it was invisible in captures.
- **Clouds**: 4 puffs with `q = (sc - cen)/sz`, `r = lenv(q.x, q.y*1.3)`, `e = 1 - r^2`, fbm = 4
  octaves of value noise (weights `0.46 * 0.58^o`) at `q*2.6`, `c = saturate((f - 0.40)*2.6)`,
  alpha = `c^2 * e^2` (c^4 was almost invisible); `sz` 0.15..0.23 in aspect-corrected height units
  (0.20 => ~15 % of the screen width). Each puff loops its own period (46/58/52/66 s): `ph =
  frac(tm/P + off)`, rises `cy0 - rise*ph`, shrinks `1 - 0.20*ph`, sways on a sine, fades in/out
  `smoothstep(0,0.15,ph) * (1 - smoothstep(0.72,1,ph))` (no pop at the wrap). Audio: alpha `* aCl^2`.
- **Equalizer panel** (the WMP 10 strip, from the reference's `eqpanel.ts`/`eqart.ts`): bottom
  `bandH = min(0.5, 0.20333*ratio)` of the frame is a 600x122 backdrop; `bx = uv.x*600`, `by =
  (uv.y-(1-bandH))/bandH*122`. 36 columns `bf = floor((bx-17)/15)+1` (skip 19, 20), `px = 17 +
  15*(bf-1)`, `p = 0.028..0.972` from outer edge (low freq) to the centre gap (high freq). Pads
  10x10, rows `y = 75 - 12.2*r` (r=0 bottom green to r=5 top red: `eqLit`), rounded `rr = 2`, shade
  `1.25-0.6t` + glint on the top 30 %. Draw row r when `lv > eqNeed(r)` (`0.0157, 0.153, 0.310,
  0.467, 0.584, 0.702`) and colour it lit when `lv > eqOn(r)` (`0.157, 0.314, 0.392, 0.431, 0.470,
  0.510`), else dim `(0.157, 0.220, 0.282)`. White peak pad (`0.910, 0.941, 1.0`) at `topY - 13`
  (13 = the reference's `cap - 8` offset). Reflections (10x8, flipped, LIT0, fades 0.45/0.30/0.18) at
  y = 90/100/110 when `lv > 0.0157 / 0.310 / 0.388`. Level `lv = 0.38 * (wB*eqB + wM*eqM + wT*eqT)`
  with gaussian column weights (bass outer, mid 0.55, treb centre), `* (1.25-0.5p)`, deterministic
  per-column sine detail and a +-6 % slow time wobble.
- **Audio** (`#ifdef vis_version` block): v1/v2 `eqB/eqM/eqT = 0.62 + 0.40..0.42 * smoothstep(0, 2,
  band)` (NEVER the raw band: with `bass_smooth = 0` in silence the bars vanished -> base look must
  not depend on audio); `aCl` (clouds, `mid`) and `aCau` (caustic, `treb`) the same shape; v3+ all 1.0
  so the panel shows a fixed calm pattern. Gates (run): v1 R/G/B spread 0.31/0.07/0.92, v2
  0.32/0.13/0.92, v3 one MD5; mid band 0.19/0.34/0.79.
- **Mouse**: `look = (mouse.xy*2-1)*saturate(mouse.z)`; clouds `cen -= look*float2(0.12..0.20,
  0.09..0.14)` (parallax), sky `uv - look*(0.045,0.030)`, caustic `sc0 - look*(0.06,0.04)`. All zero
  when `mouse.z = 0` -> released frame bit-identical (verified).

## Milkwave-only preset variables (hard rule)

`vis_version`, `vis_intensity`, `vis_shift`, `bass_smooth`, `mid_smooth`, `treb_smooth` and
`vol_smooth` are Milkwave defines (`Release\resources\data\include.fx`). Every use of them must sit
inside one `#ifdef vis_version … #else … #endif` block; when `vis_version` is missing (MilkDrop 2
/ ProjectM / NestDrop / BeatDrop / MilkDrop 3) **none of those names may appear in the compiled
code**, so the `#else` branch is the whole preset for them and must be the **version-2 behaviour**
(`bass_att`/`mid_att`/`treb_att` at the v2 amplitudes, no `vis_intensity`/`vis_shift` tail). The
Milkwave Shader presets (`Milkwave\Shader`, all 60) are the reference - Event Horizon follows
this since round 42.

- Do not guard on `#ifdef bass_smooth` (older Conv presets: `Cloudy Circles`, `Collapse Cycle`,
  `HAL`, `Singularity` still do) and do not use the `#ifndef vis_intensity` / `#define vis_intensity 1`
  trick - neither keeps the names out of the source for other visualizers.
- Nothing leaks: a `(int)vis_version == 1 ? … : …` in a declaration, a `bubK = vis_version == 1 ? …`
  helper after the `#endif`, or `aLens = aLens*vis_intensity + vis_shift` applied outside all break
  it. Declare the target (`float aLens;`) before the block and only assign inside it.
- Verify with a compile against an include that has the seven `#define`s removed - the normal
  compile proves nothing, Milkwave always defines them:
  `shadercheck.exe "<preset.milk>" "$env:TEMP\include-novis.fx"` (drop the 7 `#define` lines from a
  copy of `Release\resources\data\include.fx`). Gate: COMPILE OK on both.
- Behaviour stays the same for Milkwave users: v1 = smooth bands, v2 = attack bands, v3+ = static
  (`1.0 * vis_intensity + vis_shift`), all three verified with `audio-verify.ps1` (v3 one MD5).

**Helper pitfalls (cost me three compile rounds).** A function parameter may **not** be called `time`
(the wrapper expands it, error `unexpected token '.'`); local names `ang`, `rad`, `uv`, `uv_orig`,
`hue_shader` are reserved too. Edit `.milk` patches from a **temp `.py` file** rather than an inline
here-string - PowerShell mangles long escaped strings, and `"\\r\\n"` in the Python source writes a
literal backslash-`r` into the shader, which the compiler reports as `unexpected token '\'` on the
merged line.

**A full black window at the end of the black phase - by flying into the hole, not by fading.**
Without one the corners stay lit by the wide halo (`0.34*exp(-max(r-Rs,0)*3.2)`), so the frame never
goes black before the inversion. A global fade (`col *= lerp(1-smoothstep(0.975,0.991,u), 1.0, inv)`)
does produce a black window, but the user rejected it: "the black phase must happen by fully
zooming/flying into the hole, not blending". So make `RsA` end **above the frame corner**: keep the
normal growth curve and add `extraA = log(cover/Rh) - 1.611*pow(0.993,2.637)` times
`smoothstep(0.90,0.993,u)` to the exponent, so `Rs` reaches `cover` (`1.03*corner`) at `u 0.993`.
`shadow = smoothstep(Rs-0.0035, Rs+0.0035, r)` then zeroes the whole frame because every glow is
multiplied by it, and `zoomFly` zooms the field as the disc grows. A 0.5 s window is invisible at the
1x clock - measure black in seconds of engine time, not in `u`. Gates (640x336, `corner = 1.075`):
T=128.4 mostly covered with the rim at the corners, T=129.5 luma ~1 (corner slivers), T=130.4 /
131.0 / 131.5 all luma 0.2.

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
