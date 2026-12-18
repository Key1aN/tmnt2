# TMNT2 Playable Ultimate Shredder v2.3.1 (US)

Mega Shredder, also known as Ultimate Shredder, is an additional Leonardo-column
character on the cumulative T2 Core. It uses the final boss `enemy090`, not the
limited regular-Shredder character.

v2.3.1 corrects the charge-rush direction lock, makes small C blobs more reliable,
carries bosses during Nage1 before the Nage2 release, and fixes owner propagation
for both Tengu waves and their impact explosions. It retains v2.3.0's effect cleanup.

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
- **Guard + heavy attack:** native `Nage1`/`Nage2` grab and throw. `Nage2` starts
  only after a confirmed catch. Bosses that disable the normal throw states are
  attached to Shredder's hand during Nage1, then released during Nage2. Successful grabs have a 10-second
  cooldown; misses do not play the throwing-away animation.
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
