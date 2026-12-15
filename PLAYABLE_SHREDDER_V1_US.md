# TMNT2 Playable Ultimate Shredder v2.0.0 (US)

Mega Shredder, also known as Ultimate Shredder, is an additional
Leonardo-column character on the cumulative T2 Core. This version replaces the
incorrect regular-Shredder implementation; it uses the final boss `enemy090`.

## Selection

Highlight Leonardo and press **Up/Down** to cycle among **Leonardo, Slashuur,
and Ultimate Shredder**. Slashuur remains selectable, and R1 remains Samurai
Leonardo. Ultimate Shredder keeps `ID_LEO` internally for team-slot compatibility
and uses the existing private Shredder costume identity.

## Native final-boss moves

- **A, A:** native `A` into `AA`, including a three-way Tengu Sword wave from
  the real sword bone.
- **A, A, B:** native four-stage `B1`-`B4` charge rush.
- **A, A, C:** native `C` electric attack with three timed projectile volleys.
- **B / charged B release:** native `E` thunder special, striking active enemies.
- **Shuriken:** Tengu Sword wave while preserving the normal shuriken economy.
- **Jump and landing:** native `J1`, `J2`, and `J3`; double/wall jump safely reuse
  `J2`, and aerial attack uses native `F2`. Velocity is reset after finishers so
  the character cannot remain immovable after landing.
- Dash, guard, walk, throw setup, and damage reactions use enemy090's own
  compatible final-boss motions. Only absent player-only states are aliased.

All boss magic is player-owned and retargeted to enemies only. Enemy versions of
Tengu Sword, electric balls, and thunder remain unchanged.

Custom Combo Architect yields to this variant because Leonardo's editable motion
timings do not describe enemy090's native boss sequences.

## Assets

`scripts/lpacview/build_playable_shredder_lpac.py` reads only the verified US
retail DAT. It preserves all 52 Samurai Leonardo chunks in AFS entry 134 byte for
byte and appends 50 records copied from ST58OB1 entry 88: enemy090 texture/model,
32 motions, motion parameters, and seven final-boss effect pairs. Output: 102
chunks, 1,398,400 bytes, SHA-256
`6601f9d2ed889c30b43e74154cdef88048c73e5e76247c61d6c892c70ab6555f`.

The character-select builder preserves both original records byte for byte and
appends the retail Shredder database-art texture dictionary. Output: 3 chunks,
5,419,008 bytes, SHA-256
`3458a9d2b4d128a01597fb0d00bbcf551fb8ad9b7aca0e09f3cc2e1aabb76861`.

## Validation status

- Incorrect regular-Shredder package deactivated through T2 Mod Manager.
- Lossless enemy090 LPAC build and untouched-chunk comparison: passed.
- Source/build, package validation, and live selection/combat acceptance are
  required before release acceptance.
