# TMNT2 Core: Karai Boss Variant v1.5.0 (US)

T2 Core EXE, priority 167, built on Custom Combo Architect v0.3.1 (b7b01d9; Debug Tools v1.2.32,
Combat Overhaul v1.1.5, Turtle Companions v1.0.2, Enhanced Graphics v1.1.5, Cool Lighting v1.0.0 with
the Hun-spawn crash fix). Capabilities identical to the v0.3.1 core. LPAC v2 unchanged
(489d05e0..., AFS entry 145).

## Changes (boss variant only)

### Dash Strike: quick repeat

| | v1.4.1 | v1.5.0 |
| --- | --- | --- |
| Dash1 wind-up | full motion (1.0x) | 2.5x speed |
| Lunge | 5 u at 17 u/s, invincible | unchanged |
| After the lunge | rest of the Dash2 motion, then idle | 0.10 s, then idle |
| Dash pressed during a dash | ignored | buffered: the next Dash Strike starts as soon as the lunge ends, in the stick direction |

### Jump attack aim assist

At the start of the dive (JAttack2) she picks the closest enemy within 8 u toward the stick
(60 deg cone; 80 deg ahead of her when the stick is idle), weighted so enemies off the aimed line count as
farther away, turns to it and sets the dive's horizontal speed so she lands 0.8 u in front of it
(time to land from her height above the enemy, dive speed 9 u/s and game gravity; max 14 u/s).
No enemy in range: she dives in the stick direction with her current momentum, as before.
Crash-trace breadcrumb: `KARAI_BOSS jump_aim dist_cm= height_cm= speed_x100= stick=`.

The manipulator now stores the stick input on Karai each frame (`CKarai::SetStickInput`).

## Status

Built by CI; not yet tested in game.
