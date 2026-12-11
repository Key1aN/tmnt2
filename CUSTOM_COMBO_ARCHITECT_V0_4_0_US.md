# TMNT2 Custom Combo Architect v0.4.0 (US) — all playable characters

## What changed

Custom Combo Architect now supports every playable character:

- Leonardo
- Raphael
- Michelangelo
- Donatello
- Slashuur
- Casey
- Karai
- Splinter

Each character has an independent Combo Board, preset selection and three saved builds. Choose the character from the COMBO EDITOR character row or the board's `Character` chip. F5 still enables or disables custom strings globally; AI companions and recorded demos continue to use the retail combo tree.

## Character-correct combat data

The router no longer assumes Leonardo's timing. v0.4.0 embeds the verified retail US chain point, last active hit, motion duration, hit count, base power and reaction for every supported ground move for all eight characters (88 move variants plus the empty row).

Some characters' retail follow-up points occur before their final hit sphere closes. That is valid in their authored retail tree, but an arbitrary custom follow-up could overlap the outgoing hit. Custom routing therefore waits until the later of the authored chain point and the final active hit. Finishers still use Full or Short recovery as selected.

The board move card and reaction marker now reflect the selected character, including launch, stun, dindle, sleep and freeze reactions.

## Bug fixes

- An AI companion sharing the human player's numeric slot can no longer replace or disable the human router state.
- Malformed profile lines missing one or more of the six serialized slots are rejected instead of being partly accepted.
- The v0.3.1 Cool Lighting fix for the Hun constructor smoke effect remains included.

## Settings migration

`TMNT2_combos.ini` now writes `profile_leo`, `profile_rap`, and equivalent per-character keys, plus per-character `preset_*` and `buildN_*` keys. Existing v0.3.x `profile`, `preset` and `buildN` entries are migrated to Leonardo when loaded. Custom combos still start OFF each run.

## Validation

| Check | Result |
|---|---|
| Retail LPAC move-data verification | PASS — 88/88 character move variants |
| Router / board host tests | PASS — 70/70 |
| Full Win32 Release build | PASS — 611 translation units; x86 PE linked |
| Package self-check | PASS — payload round-trip reproduced the core EXE byte-for-byte |
| T2 Mod Manager v0.2.2 integration | PASS — activated from a copied verified retail US install, preserved `TMNT.DAT`, and restored retail on deactivation |
| Live in-game acceptance | Pending — test every character before release |

Package: `Custom_Combo_Architect_v0.4.0_US.t2mod`  
SHA-256: `5ba6ac91eb009715ba5ed9760588e175e66e8e7c2eae59f8631cb4ab66c1f899`

## Required live test

For each character, test Showcase and Classic paths in Combat Lab, charge release, AAC/AABC/AABBB/AABBC, a repeated move, a cut link, getting hit mid-string, dash cancel, F5 during a string, and switching away and back. Pay special attention to Raphael's AAC grab, Karai's tap/hold Strong behavior, Slashuur's special effects, and pose transitions after non-retail cuts.
