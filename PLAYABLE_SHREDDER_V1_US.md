# TMNT2 Playable Shredder v1.1.1 (US)

Playable regular Shredder is an additional Leonardo-column character on the cumulative T2 Core
(Karai Boss Variant 1.5.0, Custom Combo Architect 0.4.0, and the current Debug
Tools/graphics/combat features). Existing features remain off unless their own
packages are enabled.

## Selection

Highlight Leonardo and press **Up/Down** to cycle among **Leonardo, Slashuur,
and Shredder**. Slashuur remains selectable; Shredder is a third choice. R1
continues to select Samurai Leonardo and does not select Shredder.

Internally Shredder keeps `ID_LEO` for team-slot and gameplay compatibility,
but uses a dedicated private costume identity so it cannot collide with R1.

## Moves

- A strings: Shredder's native electric melee attack, chained through the normal
  input tree with boss hit data retargeted to enemies at 65% power. A-A-B is an
  advancing claw finisher; A-A-C is an electric projectile finisher. Both are
  available without Leonardo's crystal unlocks.
- B / charged B: native electric attack animation plus two player-owned electric
  balls. Player-owned balls hit enemies; enemy Shredder's projectiles are unchanged.
- Shuriken: one electric ball (uses one shuriken count, preserving the normal economy).
- Dash, guard, run, walk, and damage reactions use Shredder's native animations.
- Missing player-only animations (jump, wall-jump, throws, and extended damage
  reactions) have explicit safe aliases so the motion controller never receives
  an unknown name.

## v1.1 fixes

- Landing now uses a finite recovery motion, preventing Shredder from becoming
  immovable after a jump.
- A-A-B and A-A-C have dedicated Shredder behavior instead of appearing as
  repeated basic attacks. Version 1.1.1 also moves Shredder's chain point
  earlier so normal-speed button taps buffer correctly on his long boss motion.
- Charged electric attacks now release their projectiles even if the boss
  animation's original timing marker occurred while the button was held.

Custom Combo Architect deliberately yields to the Shredder variant because its
editable Leonardo timings do not describe Shredder's compact boss motion set.

## Assets

`scripts/lpacview/build_playable_shredder_lpac.py` reads only the verified US
retail DAT. It preserves all 52 Samurai Leonardo chunks in AFS entry 134 byte for
byte and appends 24 records copied from stage entry 65: Shredder texture/model,
14 motions, motion parameters, and the three electric effect pairs. Output:
76 chunks, 1,109,568 bytes, SHA-256
`61d378d2cbd0b45794ded5599fbb0d425b49b212ab5be370bfafe896ebecb603`.

`scripts/lpacview/build_playable_shredder_charselect_lpac.py` preserves both
original character-select records byte for byte and appends Shredder's retail
database-art texture dictionary to the existing selection texture set. Output:
3 chunks, 5,419,008 bytes, SHA-256
`3458a9d2b4d128a01597fb0d00bbcf551fb8ad9b7aca0e09f3cc2e1aabb76861`.

## Validation status

- Lossless LPAC build and untouched-chunk comparison: passed.
- Source/build and package validation: performed by the dedicated CI workflow.
- Hands-on three-state character-select, combat, stage-transition, and multiplayer acceptance:
  required before release acceptance.
