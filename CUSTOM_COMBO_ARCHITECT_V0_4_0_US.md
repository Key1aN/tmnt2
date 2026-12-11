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

The cumulative core also includes Karai Boss Variant v1.5.0. Its core priority is higher than the standalone Karai package, so enabling both keeps Karai's v1.5 combat changes while running this all-character architect.

## Character-correct combat data

The router no longer assumes Leonardo's timing. v0.4.0 embeds the verified retail US chain point, last active hit, motion duration, hit count, base power and reaction for every supported ground move for all eight characters (88 move variants plus the empty row).

Some characters' retail follow-up points occur before their final hit sphere closes. That is valid in their authored retail tree, but an arbitrary custom follow-up could overlap the outgoing hit. Custom routing therefore waits until the later of the authored chain point and the final active hit. Finishers still use Full or Short recovery as selected.

The board move card and reaction marker now reflect the selected character, including launch, stun, dindle, sleep and freeze reactions.

## Bug fixes

- An AI companion sharing the human player's numeric slot can no longer replace or disable the human router state.
- The live Combo HUD and board no longer dereference a player object retained from the previous stage, fixing the access violation seen while a Nexus game loaded its next level.
- Malformed profile lines missing one or more of the six serialized slots are rejected instead of being partly accepted.
- The v0.3.1 Cool Lighting fix for the Hun constructor smoke effect remains included.

## Settings migration

`TMNT2_combos.ini` now writes `profile_leo`, `profile_rap`, and equivalent per-character keys, plus per-character `preset_*` and `buildN_*` keys. Existing v0.3.x `profile`, `preset` and `buildN` entries are migrated to Leonardo when loaded. Custom combos still start OFF each run.

## Validation

| Check | Result |
|---|---|
| Retail LPAC move-data verification | PASS — 88/88 character move variants |
| Router / board host tests | PASS — 71/71, including retained-player transition safety |
| Full Win32 Release build | PASS — 611 translation units; x86 PE linked |
| Package self-check | PASS — payload round-trip reproduced the core EXE byte-for-byte |
| T2 Mod Manager v0.2.2 integration | PASS — activated together with Karai Boss Variant v1.5.0 from a copied verified retail US install, selected the v0.4 cumulative core, preserved `TMNT.DAT`, and restored retail on deactivation |
| Live in-game acceptance | Pending — test every character before release |

Package: `Custom_Combo_Architect_v0.4.0_US.t2mod`  
SHA-256: `9a9727a2f49d5ba2b308e74ecaff52d29f7565d2a8bd11cd42abbfd9c5748e84`

## Required live test

For each character, test Showcase and Classic paths in Combat Lab, charge release, AAC/AABC/AABBB/AABBC, a repeated move, a cut link, getting hit mid-string, dash cancel, F5 during a string, and switching away and back. Pay special attention to Raphael's AAC grab, Karai's tap/hold Strong behavior, Slashuur's special effects, and pose transitions after non-retail cuts.
