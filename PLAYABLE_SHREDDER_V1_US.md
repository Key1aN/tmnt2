# TMNT2 Playable Ultimate Shredder v2.2.0 (US)

Mega Shredder, also known as Ultimate Shredder, is an additional Leonardo-column
character on the cumulative T2 Core. It uses the final boss `enemy090`, not the
limited regular-Shredder character.

v2.2.0 corrects the final-boss controls and collision behavior. It retains
v2.1.1's stage-opening crash fix and 128-entry bounded PC texture-set pool.

## Selection

Highlight Leonardo and press **Up/Down** to cycle among **Leonardo, Slashuur,
and Ultimate Shredder**. Slashuur remains selectable, and R1 remains Samurai
Leonardo.

## Controls and final-boss moves

- **A, A:** native `A` into `AA`, including the three-way Tengu Sword blast.
- **Guard + A:** native boss `B1`-`B4` charge attack.
- **Guard + Triangle:** native boss `C`, firing two four-blob volleys followed
  by two fast finishing projectiles. The small blobs home toward living enemies
  for their full lifetime. Normal Triangle throws one real shuriken.
- **Guard + heavy attack:** native `Nage1`/`Nage2` grab and throw. Ungrabbable
  bosses receive the `Nage2` force-throw impact instead of ignoring the move.
- **Heavy attack / charged heavy release:** native `E` thunder attack.
- **Guard + Dash:** native `F1` launch, `F2` air phase, and `F3` landing with
  the boss Wind Press effect.
- **Guard + Jump:** the normal universal guard break, unchanged from the other
  playable characters.

The ground combo plays 18 percent faster. The player-owned AA Tengu blast uses
the all-target collision path, so it can hit enemies, breakable map objects,
shots, and teammates while explicitly excluding its owner from both the flying
wave and its impact explosion. Enemy boss magic is unchanged.

The persistent Tengu Sword lightning uses enemy090's exact retail bone-7 tracer,
offset, and direction, keeping the lightning on the sword instead of floating
beside the character.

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
