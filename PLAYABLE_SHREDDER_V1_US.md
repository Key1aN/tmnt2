# TMNT2 Playable Ultimate Shredder v2.4.0 (US)

Mega Shredder, also known as Ultimate Shredder, is an additional Leonardo-column
character on the cumulative T2 Core. It uses the final boss `enemy090`, not the
limited regular-Shredder character.

v2.4.0 replaces the approximate player Nage with enemy090's retail catch window,
Nage1-to-Nage2 chain point, hand-bone carry offset, 20-damage catch, sounds,
release timing, throw vector, and ending turn. The same choreography can grab
bosses that reject the retail throw result. It also extends normal shuriken life
to 9 seconds and improves forward smart aim. All v2.3.1 fixes remain.

## Selection

Highlight Leonardo and press **Up/Down** to cycle among **Leonardo, Slashuur,
and Ultimate Shredder**. Slashuur remains selectable, and R1 remains Samurai
Leonardo.

## Controls and final-boss moves

- **A, A:** native `A` into `AA`, including the three-way Tengu Sword blast.
- **Guard + A:** native boss `B1`-`B4` charge attack. The guard-time stick chooses
  its world direction, smart targeting assists toward an enemy near that direction,
  and the rush then commits to that heading without mid-rush reverse movement.
- **Guard + Triangle:** native boss `C`, firing two four-blob volleys followed
  by two fast finishing projectiles. The small blobs home toward enemy body
  positions, live longer, and use a larger impact sphere. Normal Triangle throws
  one real shuriken.
- **Guard + heavy attack:** enemy090's retail `Nage1`/`Nage2` sequence. The catch
  is active at 0.4333 seconds with 20 damage, carries the victim from hand bone 4
  with the original +0.3 offset, chains at 0.5667 seconds, and releases at the
  authored 0.5-second Nage2 event with the retail `(0, 0, -15)` throw vector.
  Bosses use the same sequence. Successful grabs have a 10-second cooldown;
  misses never enter Nage2.
- **Heavy attack / charged heavy release:** native `E` thunder attack.
- **Guard + Dash:** native `F1` launch, `F2` air phase, and `F3` landing with
  the boss Wind Press effect.
- **Guard + Jump:** the normal universal guard break, unchanged from the other
  playable characters.

Normal **Triangle** shurikens smart-aim at a living enemy within a 45-degree
forward cone and 35-metre range, and remain alive for 9 seconds so they travel
farther when no target is available.

The ground combo plays 18 percent faster. The player-owned AA Tengu blast uses
the all-target collision path, so it can hit enemies, breakable map objects,
shots, and teammates while explicitly excluding its owner from both the flying
wave and its impact explosion. Enemy boss magic is unchanged.

The persistent Tengu Sword lightning uses enemy090's exact retail bone-7 tracer,
offset, and direction, keeping the lightning on the sword instead of floating
beside the character. It is stopped on the character sleep event, so changing
away from Shredder cannot leave a frozen sword effect in the stage.

## Boss move audit

All native enemy090 attack families are used: `A`/`AA`, `B1`-`B4`, `C`, `E`,
`F1`-`F3`, and `Nage1`/`Nage2`. The retail low-health AI can repeat the same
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
