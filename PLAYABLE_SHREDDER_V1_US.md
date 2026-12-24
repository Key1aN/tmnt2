# TMNT2 Playable Ultimate Shredder v2.10.1 (US)

Mega Shredder, also known as Ultimate Shredder, is an additional Leonardo-column
character on the cumulative T2 Core. It uses the final boss `enemy090`, not the
limited regular-Shredder character.

v2.10.1 compensates for the enemy thrown-state velocity multiplier so playable
Nage tosses enemies at the same effective speed as the boss tosses a player.
Charge Rush keeps the corrected guard-stick direction and adds only a small,
eight-degree target-assist cap. Enemy090's retail C Lightning Blobs remain
unchanged.

## Selection

Highlight Leonardo and press **Up/Down** to cycle among **Leonardo, Slashuur,
and Ultimate Shredder**. Slashuur remains selectable, and R1 remains Samurai
Leonardo.

## Controls and final-boss moves

- **A, A:** native `A` into `AA`, including the three-way Tengu Sword blast.
- **Guard + A:** native boss `B1`-`B4` charge attack. The guard-time stick chooses
  its initial direction even if it returned to neutral on the exact attack
  trigger frame. A nearby enemy can adjust that direction by at most eight
  degrees, so assist cannot override the player's chosen side. The stick can
  steer during `B1` and moving `B2`; `B3` and `B4` stay direction-locked.
- **Triangle:** native boss `C`: two volleys of four slow homing blobs followed
  by two fast straight finishing projectiles. The slow balls use the boss's
  nearest-target list and four spatial target slots, including its original
  odd-target duplication rule. Their exact boss values are speed `4.0`, lifetime
  `3.5`, damage `5`, scale `1.0`, and knock status. The straight finishers use
  scale `4.0`, speed `23.0`, and damage `12`, with no custom lifetime or homing.
  The body and hand lightning effects use the boss's original timing sequence.
- **Guard + Triangle:** unassigned.
- **Guard + heavy attack:** native boss `Nage1`/`Nage2`. `Nage1` must actually
  connect with a retail-throwable enemy; only then is the target caught and
  carried at hand bone 4 with offset `(0, 0.3, 0)`. At the original chain point
  Shredder enters `Nage2`, then its timing event releases the enemy. Enemy throw
  status multiplies horizontal velocity by 20, so the player adaptation sends
  `(0, 0, -0.75)` to produce the boss's effective `(0, 0, -15)` toss speed.
  A miss does not fake a grab or play
  the throw-away phase. There is no proximity search, substitute knockdown, or
  cooldown.
- **Heavy attack:** native `E` Thunder attack, immediately.
- **Charged heavy:** disabled for Shredder for now.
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

The playable mapping uses `A`/`AA`, `B1`-`B4`, `C`, `E`, `F2`/`F3`, and the
retail `Nage1`/`Nage2` sequence. `F1` is omitted because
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
