# Preset conversion tracker

The date is when the entry entered its current status. For candidates imported into this tracker,
the date is the tracking start date (not necessarily when the shader was first suggested). Among
candidate rows, the most recent date is the next one to convert; if dates tie, use the topmost row.
Put newly added candidates at the top. Track one row per source shader, not per working file version.

| Preset | Shadertoy | Status | Date | Notes |
| --- | --- | --- | --- | --- |
| Orbital Megastructure | [WlKXzm](https://www.shadertoy.com/view/WlKXzm) | skipped | 2026-11-28 | Single pass (Common + Image), CC0, `otaviogood` — but it is built on 32-bit integer maths: 36 `uint` refs, 20 shifts, 15 bit ops and GLSL `uint[](...)` array constructors, used both for the RNG and for the material-ID bit packing (`SetMatRGB`, `matmin/matmax(inout uint)`). The ps_3_0 legacy compiler rejects `uint` and every bitwise operator (`X3535`), so this would be a rewrite of the material system, not a conversion. Partial work kept in `.local\shadertoy\work\otaviogood + IkeC - Orbital Megastructure.milk`. |
| X33BRn | [X33BRn](https://www.shadertoy.com/view/X33BRn) | skipped | 2026-11-28 | 5-pass TAA + FSR pipeline with frame feedback (Buffer C accumulates its own history) and an external texture channel; the real work is a 1,443-line raymarch that also needs Buffer A's state texture. Redirected to the original `otaviogood` shader WlKXzm, which this fork only adds TAA/FSR to. |
| Eye of Phi | [7stfzB](https://www.shadertoy.com/view/7stfzB) | in progress | 2026-11-28 | Coordinate fix applied (`SCALE 8`, `/R.y`, y-flip); auto-drift of the virtual pointer inside the 0.3..0.7 box when no button is held (`0.141/0.087`); v1 amplitude raised (0.55, v2 0.58); the straight centre beams (`gm()` tangent/cotangent) thicken with bass via `wRay` (`0.35..1.65` on `w`) — the spirals stay fixed width. Waiting for the user's approval before it may be marked converted. |
| Weird Truchet \| New Keyboard | [4ccfRn](https://www.shadertoy.com/view/4ccfRn) | in progress | 2026-11-28 | Single pass, 112 lines, `byt3_m3chanic`, CC BY-NC-SA 3.0. Fixes: `p *= r90` → `mul(r90,p)`, scalar `lenv()` overload, `static float2x2`, loop counter back to `int i=0`, log-polar `uv` local rebuilt from `texsize` (engine owns `uv`). Refined: auto-rotation exactly 2π/60 (`T*0.10472`, clockwise, verified by frame correlation ≈8°/s over a 1 s gap), mouse spin 2.5x stronger (`(mouse.x-0.5)*4.0 + (mouse.y-0.5)*2.0`), bass widens the black outlines via `aOut` on the outline threshold (dark-pixel share 39.9 % → 47.7 % at bass 2) plus the existing stroke scaling. Gates: v1 R21.8/G1.8/B15.7, v2 R21.3/G0.2/B18.8, v3 byte-identical; mouse press≠baseline and released==baseline. Pre-refine copy kept as `… New Keyboard 2.milk`. Waiting for the user's approval before it may be marked converted. |
| 大龙猫 - Starfield | [lcjGWV](https://www.shadertoy.com/view/lcjGWV) | candidate | 2026-11-28 | |
| Starry planes | [MfjyWK](https://www.shadertoy.com/view/MfjyWK) | candidate | 2026-11-28 | |
| mrange - 4D Beats | [tfK3Dy](https://www.shadertoy.com/view/tfK3Dy) | converted | 2026-11-28 | |
| bitless - Cyberspace data warehouse | [NlK3Wt](https://www.shadertoy.com/view/NlK3Wt) | converted | 2026-11-27 | Multiple iterations retained. |
| mrange - Another day, another glowmarcher | [t3GfDd](https://www.shadertoy.com/view/t3GfDd) | converted | 2026-11-27 | |
| byt3_m3chanic - Sliced Gyroid Fly Though | [dssXzN](https://www.shadertoy.com/view/dssXzN) | converted | 2026-11-27 | |
| mrange - More cubes for the cube lovers | [mslfR2](https://www.shadertoy.com/view/mslfR2) | skipped | 2026-11-27 | Engine-path compile exceeded 60 seconds after one cheaper restructure. |
| mrange - Saturday cubism experiment | [ftGfDK](https://www.shadertoy.com/view/ftGfDK) | skipped | 2026-11-27 | Engine-path compile still exceeded 60 seconds after reducing march bounds. |