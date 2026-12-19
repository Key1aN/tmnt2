# TMNT2 Playable Ultimate Shredder v2.5.0 (US)

Mega Shredder, also known as Ultimate Shredder, is an additional Leonardo-column
character on the cumulative T2 Core. It uses the final boss `enemy090`, not the
limited regular-Shredder character.

v2.5.0 separates every attack input, extends Nage to normal enemies and bosses,
adds proper Nage2 damage and fall reactions, moves the F attack to airborne Basic,
adds tiered heavy-charge lightning, allows B2-only Charge Rush steering, and lets
Tengu wave/impact friendly fire hit companions without damaging Shredder himself.

## Selection

Highlight Leonardo and press **Up/Down** to cycle among **Leonardo, Slashuur,
and Ultimate Shredder**. Slashuur remains selectable, and R1 remains Samurai
Leonardo.

## Controls and final-boss moves

- **A, A:** native `A` into `AA`, including the three-way Tengu Sword blast.
- **Guard + A:** native boss `B1`-`B4` charge attack. The guard-time stick chooses
  its initial direction and smart targeting assists toward a nearby enemy. The
  stick can steer freely and responsively during moving `B2`; attack animations
  `B1`, `B3`, and `B4` stay committed and cannot rotate.
- **Triangle / Guard + Triangle:** unassigned; both do nothing.
- **Guard + heavy attack:** enemy090's retail `Nage1`/`Nage2` sequence. The catch
  is active at 0.4333 seconds, carries the victim from hand bone 4
  with the original +0.3 offset, chains at 0.5667 seconds, and releases at the
  authored 0.5-second Nage2 event with the retail `(0, 0, -15)` throw vector.
  Normal enemies and bosses use the same sequence. Nage2 applies 20 damage and
  enters the victim's supported thrown/flyaway fall before recovery. Successful
  grabs have a 10-second cooldown; misses never enter Nage2.
- **Heavy attack:** one four-blob homing lightning volley.
- **Charge level 1 heavy:** two large homing lightning blobs.
- **Charge level 2 heavy:** three large homing lightning blobs.
- **Full-charge heavy:** native `E` Thunder attack.
- **Jump, then Basic Attack in the air:** native `F2` air phase and `F3` landing.
  Its full visible impact radius damages enemies and destructible boxes. No other
  airborne attack button starts F.
- **Guard + Jump:** the normal universal guard break, unchanged from the other
  playable characters.

The ground combo plays 18 percent faster. The player-owned AA Tengu blast uses
the all-target collision path, so it can hit enemies, breakable map objects,
shots, local multiplayer allies, and AI companions while explicitly excluding
its owner from both the flying wave and its impact explosion. Enemy boss magic
is unchanged.

The persistent Tengu Sword lightning uses enemy090's exact retail bone-7 tracer,
offset, and direction, keeping the lightning on the sword instead of floating
beside the character. It is stopped on the character sleep event, so changing
away from Shredder cannot leave a frozen sword effect in the stage.

## Boss move audit

The playable mapping uses `A`/`AA`, `B1`-`B4`, `E`, `F2`/`F3`, and
`Nage1`/`Nage2`. Boss `C` is intentionally no longer mapped because Triangle
and Guard+Triangle are explicitly unassigned; its homing-projectile behavior is
instead used by Heavy and its first two charge levels. `F1` is omitted because
F now starts only after a normal jump. The retail low-health AI can repeat the same
`B1`-`B4` charge three times; this is a behavior loop, not a hidden animation or
separate attack. The remaining motions are movement and support states (`Dash`,
`G`, `J`, damage, and death), not unused attack families.

## Assets

The lossless player LPAC contains the preserved Samurai Leonardo records plus
the retail enemy090 model, textures, motions, motion parameters, and effects.
SHA-256: `6601f9d2ed889c30b43e74154cdef88048c73e5e76247c61d6c892c70ab6555f`.

The character-select LPAC preserves the original records and appends the retail
Shredder database-art texture dictionary. SHA-256:
`3458a9d2b4d128a01597fb0d00bbcf551fb8ad9b7aca0e09f3cc2e1aabb76861`.

## Validation status

Source compilation, package validation, manager installation, and live combat
acceptance are required before release acceptance.
