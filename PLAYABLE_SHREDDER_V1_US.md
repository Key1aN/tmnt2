# TMNT2 Playable Ultimate Shredder v2.1.1 (US)

Mega Shredder, also known as Ultimate Shredder, is an additional Leonardo-column
character on the cumulative T2 Core. It uses the final boss `enemy090`, not the
limited regular-Shredder character.

v2.1.1 fixes the confirmed stage-opening crash caused by the retail PC build's
32-entry texture-set pool becoming exhausted with Ultimate Shredder's resources
and the cumulative mod stack. The PC pool is expanded to 128 bounded entries,
matching the engine's existing fixed-pool design without changing retail assets.

## Selection

Highlight Leonardo and press **Up/Down** to cycle among **Leonardo, Slashuur,
and Ultimate Shredder**. Slashuur remains selectable, and R1 remains Samurai
Leonardo.

## Controls and final-boss moves

- **A, A:** native `A` into `AA`, including the three-way Tengu Sword blast.
- **A, A, B:** four-stage `B1`-`B4` charge rush combo shortcut.
- **A, A, C:** `C` electric-volley combo shortcut.
- **Guard + A:** native boss `B1`-`B4` charge attack.
- **Guard + Triangle:** native boss `C`, firing two four-blob volleys followed
  by two fast finishing projectiles. Normal Triangle remains the shuriken throw.
- **Guard + heavy attack:** native `Nage1`/`Nage2` throw path.
- **Heavy attack / charged heavy release:** native `E` thunder attack.
- **Guard + Jump:** native `F1` launch, `F2` air phase, and `F3` landing with
  the boss Wind Press effect.

The ground combo plays 18 percent faster. The player-owned AA Tengu blast uses
the all-target collision path, so it can hit enemies, breakable map objects,
shots, and teammates while explicitly excluding its owner. Enemy boss magic is
unchanged.

The persistent Tengu Sword lightning uses enemy090's exact retail bone-7 tracer,
offset, and direction, keeping the lightning on the sword instead of floating
beside the character.

## Boss move audit

All native enemy090 attack families are now used: `A`/`AA`, `B1`-`B4`, `C`,
`E`, `F1`-`F3`, and `Nage1`/`Nage2`. The remaining native motions are movement
and support states (`Dash`, `G`, `J`, damage, and death), not unused attacks.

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
