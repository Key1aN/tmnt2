# TMNT2 Cool Lighting v1.0.0 (US) — `Cool_Lighting_v1.0.0_US.t2mod`

Lighting overhaul in the style of GTX 1660 Ti-era games (2019–2021) on top of the 2003 cel look.
Feature `cool-lighting`, composable core priority **163** (above Debug Tools / Turtle Companions
1.2.27 = 162), so it carries everything that core has: Debug Tools v1.2.27, Turtle Companions v1.0.2,
Enhanced Graphics v1.1.3 code (with the sRGB "white screen" fix). Core EXE SHA-256
`c5e5b9eb22132a0b2f0e7d6bd7e66c66ac1bc6d0ecd6584e0fd73b8b4bb2b3ac`.

## What it adds

| Feature | How it works in TMNT2 | Default |
| --- | --- | --- |
| **Effect lights** | 45 effect types give off coloured light while they play: hit sparks, guards, counters, fire and explosions, KO flashes, lasers, Shredder's electricity, dark/energy attacks, every turtle's special, charge-ups, torches, crystals and pickups. Nearby characters get a lit side facing the light (an extra cel-shaded pass through the game's own toon shader, so the light follows the 2003 shading bands), and the floor gets a soft additive light pool. Up to 24 lights, two per character. | ON, intensity 1.0, floor glow 0.6 |
| **Rim light** | A back light from behind and above each character, coloured by the stage mood: bright edges on heads, shoulders and the far side so characters pop from the background. | ON, 0.80, width 0.35 |
| **Light shafts** | Screen-space light shafts: bright parts of the frame (flashes, fire, highlights) streak toward the stage light, or downward from above the screen when that light is off screen (usual with TMNT2's camera). Only real streaks, no haze over bright floors. | ON, 0.60, length 0.7 |
| **Filmic tone curve + eye adaptation** | A curve made for an LDR game (mid grey stays, deeper shadows, soft highlight roll-off instead of clipping) and exposure that follows the picture brightness over about half a second (0.75x–1.45x). | ON, strength 0.7, adaptation 0.45 |
| **Stage moods** | Colour for the rim light, the shafts and a light overall tint. Battle Nexus: cool day. Sewers (m41n / m42n, the Leatherhead stages): sodium orange. Every other stage: worked out automatically from the colour of the stage's own baked lighting (warm / cool / neutral). | ON, 1.0 |

**F11** = ON / OFF at any time, **Ctrl+F11** = reload `TMNT2_lighting.ini`.
(F6, F7, F8 and F9 were already taken by Combat Overhaul, the camera, Enhanced Graphics and Turtle
Companions.)

## LIGHTING tab (Debug Tools, F4)

New tab after REMASTER, same controller-friendly controls: D-pad / stick to move and change, A to run,
X reset item, Y reset tab, LB/RB tabs; sliders with the mouse. Rows: master switch, stage mood and
effect-light readouts, every setting above, **Save to TMNT2_lighting.ini**, **Reload**, **Reset to
defaults**. Each row has a help line.

## Install

1. Add `Cool_Lighting_v1.0.0_US.t2mod` from `C:\TMNT2-CMM\Mod-Packages` in T2 Mod Manager and enable it.
2. Keep Debug Tools 1.2.27 enabled (for the LIGHTING tab and the companions), and Enhanced Graphics if you
   want its toon/water/bloom too. Cool Lighting also works without Enhanced Graphics.
3. The game trace shows `BUILD TMNT2_Core_Cool_Lighting_v1_0_0_TC_v1_0_2_EG_v1_1_3_US`; the log is
   `TMNT2_graphics.log` (or `TMNT2_lighting.log` without Enhanced Graphics), lines start with `LIGHTING`.

Uninstall: disable the package; the manager goes back to the 1.2.27 core.

## Test results

| Check | Result |
| --- | --- |
| Full MinGW release build (forced full rebuild), stripped | PASS |
| New shaders compile for ps_3_0 (luminance, adaptation, light shafts, composite) | PASS |
| Manager code: T2Delta.ApplyAsync on your genuine retail TMNT2.exe rebuilds the core byte for byte | PASS |
| In game (your TMNT.DAT, Battle Nexus Combat Lab, Wine): feature detected, mood "Battle Nexus (cool day)", F11 on/off, Ctrl+F11 reload, LIGHTING tab present | PASS |
| Effect lights fire in combat (log: 67 lights in the first 10 s of the fight) | PASS |
| Rim light visible on characters (A/B with the game paused) | PASS |
| Tone curve: no washed-out picture (an early version brightened mid tones and added haze; both fixed and re-measured) | PASS |
| Light shafts from a hit flash visible in combat | PASS |
| GTX 1660 Ti frame time; physical controller on the tab | **NOT VERIFIED** (needs your PC) |

Measured detail worth knowing: the extra character pass did not match the main pass's depth exactly under
Wine (it was rejected by the depth test), so it is drawn with a small depth bias (-0.0003). On a real GPU
the match is probably exact; if you see light bleeding onto a character standing right in front of
another, tell me and I will lower it.

## Limitations

* Characters only get light through the cel shader's lit band (no per-pixel point lights; TMNT2's toon
  pipeline only uses one light direction per pass). The world itself is prelit, so walls are not lit by
  effects; the floor pools stand in for that.
* No SSAO and no water reflections yet (planned as a second update).
* Stage moods are hand-tuned only for the Battle Nexus and the sewers; the rest are automatic.
