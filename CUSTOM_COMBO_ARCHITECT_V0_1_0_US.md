# TMNT2 Custom Combo Architect v0.1.0 (Debug Tools v1.2.28, US) — `Custom_Combo_Architect_v0.1.0_US.t2mod`

A combo editor in the style of God Hand's, for Leonardo's ground string. Every position of the string
(slot) has one move for **Weak (A)** and one for **Strong (B)**. Pressing W S W S plays slot 1 Weak,
slot 2 Strong, slot 3 Weak, slot 4 Strong. Each input moves the string on by one slot.

Status: **compiles (forced MinGW release build); router logic passes 32 automated tests; not yet
played in the game.** Wine can't start in this build environment, so there is no in-engine run.
See *Validation* for what is and isn't proven. Phase One research:
`LEONARDO_ATTACK_LIBRARY_AND_COMBO_FEASIBILITY.md`.

## Install and switch

1. In T2 Mod Manager v0.2.5, add `Custom_Combo_Architect_v0.1.0_US.t2mod` and enable it **together
   with Debug Tools v1.2.27** (feature `debug-tools-f4`; the editor lives in the F4 menu).
   Enhanced Graphics v1.1.5 and Cool Lighting v1.0.0 can stay enabled.
2. The manager should pick core priority **166** (this package's core contains every earlier feature).
3. In game: **F5** = custom strings ON / OFF (badge: `CUSTOM COMBOS ON - LEONARDO` /
   `CUSTOM COMBOS OFF - RETAIL TREE`). Or Debug Tools (F4) → **COMBO EDITOR** → first row.
4. The router starts **OFF**. With it OFF, or with the package disabled, Leonardo uses the retail tree.

| Switch | Controls |
|---|---|
| F5 / COMBO EDITOR row 1 | custom router ↔ retail combo tree (Leonardo) |
| F6 (unchanged) | Combat Overhaul BEFORE ↔ AFTER |
| Package disabled in the manager | the EG 1.1.5 core (priority 165) is used: no router code at all |

For a fair BEFORE / AFTER video, keep F6 the same in both takes and switch only F5. Use the
**Classic path** preset to show the retail A A B B B string through the new router. With other mods
still enabled, the game as a whole is not vanilla; only the attack routing is.

## COMBO EDITOR tab

| Row | Values |
|---|---|
| Custom combos (F5) | ON / OFF |
| Character | Leonardo (others: retail) |
| Preset | Showcase mix · Classic path (A A B B B) · Custom (after any edit) |
| String length | 3 – 6 slots |
| Slot N Weak / Slot N Strong | motion identifier + data summary, e.g. `AAB  2 hits, knock, 5+5`; `[LOCKED]` = crystal missing, `[TEST]` = experimental; `-` = string ends |
| Crystal unlocks | Retail (respect upgrades) · Sandbox (all moves) |
| Finisher recovery | Full (90% of motion) · Short (after last hit) |
| Same move in a row | max 1 – 5 · no limit |
| Experimental moves (B, Run) | OFF / ON |
| Combo HUD | ON / OFF (string + last router decision, bottom left) |
| Live status | attack routing mode + Overhaul BEFORE/AFTER, last string, last router result |
| Actions | Reset combo to default · Restore original combat (router OFF) |

Left / right cycles a slot's move. X resets the selected row, Y resets the tab (as on the other tabs).

### Default preset: Showcase mix (4 slots)

| Slot | Weak | Strong |
|---|---|---|
| 1 | A | B (hold) = retail charge attack |
| 2 | AA | AAB |
| 3 | AABB | AAC |
| 4 | AABBB | AABC |

W-W-S = A > AA > AAC · S-W-W = B > AA > AABB · W-S-W = A > AAB > AABB · S-S-W = B > AAB > AABB ·
W-W-W-W = A > AA > AABB > AABBB · W-S-S-S = A > AAB > AAC > AABC.

## Rules (how a move is chosen)

1. A Weak / Strong press during a move is kept for the next slot. The first press is kept; a Strong
   press replaces a kept Weak one; the A+B chord counts as Strong (the retail latch rule).
2. At the current move's **connect point** the next slot's move for that button starts. Moves with a
   retail follow-up use their authored chain time (A 0.233 s, AA 0.200, AAB 0.433, AABB 0.467). Retail
   finishers (AAC, AABC, AABBB, AABBC, B, RunAttack) wait for 90% of their motion (or, Short, their last
   hit + 1 frame). The connect point is never before the last hit and never later than one frame before
   the motion ends.
3. No press by the connect point: the string closes (retail). Combo Assist / Overhaul 17 keep it open
   for their window (0.30 s).
4. The press is not used, and the string ends, when the slot is empty, past the string length, locked by
   a crystal (Retail unlocks), experimental while those are off, or over the repeat limit.
5. Slot 1: if it holds the retail opener (Weak = A, Strong = B (hold)), the retail code plays it, with
   the charge, the run attack after a 1 s run and Overhaul's attack out of guard or dash. Any other
   opener is played directly. A long run always keeps the retail Run Attack.
6. A hit, dash cancel, guard, character switch, motion end or F5 ends the string. The next press starts
   at slot 1.

Unchanged per move: motion, hit spheres, damage, knockback, slash trails, voices, AABBB flash, AABBC
charge wave, technical-action events, crystal power multipliers, Overhaul aim / lock-on / steering /
dash cancel. Nothing is faster or stronger than in retail.

## Architecture

| Piece | Where | Role |
|---|---|---|
| Move library (`MOVEINFO`) | `CustomComboArchitect.cpp` `s_aMove` | per move: motion id, data summary, retail status, chain time, last hit end, length, opener / follow-up / experimental. Numbers from the retail data; `tests/verify_move_table.py` checks them |
| Profile (`PRESETDATA`) | `s_aPresetData`, `STATE::m_profile` | length + `[slot][Weak/Strong] → move` |
| Router | `OnPlayerRun` → `Route` | per player: chain state, connect point, late window, latch |
| Validator | `PreviewRoute` | empty / past length / opener-follow-up / experimental / crystal / repeat |
| Player | `PlayMove` | `ForceChangeStatus(move.status)`; restart on a repeat; B starts its own motion |

### Engine hooks (all inside `TMNT2_DEBUG_TOOLS`, no class layout changes)

| File | Change |
|---|---|
| `PlayerStateMachine.{hpp,cpp}` | `ForceChangeStatus`: ChangeStatus without the entry rule |
| `PlayerCharacter.{hpp,cpp}` | `ForceChangeStatus`; `CheckAttackConnect` returns no request while the router owns Leonardo; `Run` calls `CCustomComboArchitect::OnPlayerRun` after Combat Overhaul |
| `Manipulator.cpp` | `OnManipulatorInput` (human / AI / demo, press latch) before Combat Overhaul; `TryOpener` in `RunGrounding` |
| `PCModFeatures.{hpp,cpp}` | `feature=custom-combo-architect` → `IsCustomComboEnabled()` |
| `DebugToolsProcess.cpp` | COMBO EDITOR page (after TEAM, before the add-on tabs), F5, badge + HUD, menu v1.2.28 |

`TMNT2_combo.log` (next to the game) gets one line per OPEN / ROUTE / REFUSED / CLOSED / END, with the
time and the motion time the transition happened at.

## Package

* `Custom_Combo_Architect_v0.1.0_US.t2mod`, core priority **166**, capabilities: intro-skip, msaa,
  brutal-difficulties, widescreen, ultimate-slashuur, debug-tools-f4, karai-boss-variant, combo-assist,
  enhanced-graphics, cool-lighting, custom-combo-architect. Feature flag: custom-combo-architect.
* Core EXE SHA-256 `883d3cf6161d9d68de1fec56962aaf97b57d50c933771f84aefa7f1727df7967` (6,306,304 bytes).
* Package SHA-256 `9e1b1671bae6d9935a3d403da4678df9c574cf54ad9fd5b610d3cb846f085bd4`.
* T2DELTA1 stream of DATA instructions only: no retail EXE or DAT bytes.
* Branch `claude/custom-combo-architect-v0.1.0-us` on `b2063df` (Enhanced Graphics v1.1.5, now also on GitHub as
  `claude/cool-lighting-v1-0-0-us`). Package: `build-drops/custom-combo-architect-v0-1-0-package-us`.

## Validation

| Level | Result |
|---|---|
| Move table vs. retail data (`verify_move_table.py`, retail-hash DAT) | PASS 10/10 moves (chain time, last hit end, length) |
| Router simulation (`run_tests.sh`, real router code, simulated Leonardo at 60 fps) | PASS 32/32 |
| Forced full MinGW i686 release build (611 units) | PASS; byte-identical to the incremental build |
| Same toolchain on the unmodified `b2063df` | reproduces the released EG 1.1.5 core (`ada99408…`, 6,285,312 bytes) except 129 bytes: the embedded build path and the PE checksum |
| Package: delta applied to the genuine retail `TMNT2.exe` (`b8274784…`) | PASS, output = core SHA above |
| GitHub Actions MSVC build (`build-custom-combo-architect-v0-1-0-us.yml`) | PASS, run 46287543059 (scope check, hook-guard check, Win32 Release build, output markers) |
| Wine | not possible here (Wine aborts during its own start-up in this sandbox) |
| Your GTX 1660 Ti PC | **pending** — see the test plan |

Router tests cover: OFF = no routing · package off = F5 refused · the four Showcase 3-hit strings and two
4-hit strings · 5th press past 4 slots dropped · restart at slot 1 · press used at the connect point, not
before · late press dropped (retail) / kept (window) · mashing = one follow-up · Strong replaces Weak ·
chord = Strong · repeat limit · crystal lock / sandbox · hit interrupts · AI companion and Raphael not
routed · custom opener · validator · every connect point after the last hit · F5 OFF mid-string · log.

## Test plan on your PC (Combat Lab)

Start `CombatLab.exe` (Leonardo is the default). Set Difficulty as usual. Open COMBO EDITOR to watch
*Last string* / *Last router result*, or keep the HUD on. After the session, send `TMNT2_combo.log`.

| # | Test | Expected |
|---|---|---|
| 1 | F5 off: A A B B B on a Foot Ninja | retail string; COMBO EDITOR says RETAIL COMBO TREE |
| 2 | F5 on, Showcase: W-W-S, S-W-W, W-S-W, S-S-W | the moves in the table above; HUD shows them |
| 3 | W-W-W-W and W-S-S-S | 4-hit strings; AABBB flash/voice, AABC stun |
| 4 | Normal hit / missed attack (air) / blocked (Guard frequency 3.00x) | same routing; damage numbers as retail per move |
| 5 | Knockback: W-W-S (AAC launches) | AAC flings the enemy; no follow-up after slot 4 |
| 6 | Get hit mid-string | string ends ("interrupted by a hit"), no move after the hit |
| 7 | Mash W fast | one move per slot, no skipped or double hits |
| 8 | Repeated Weak (set slots 2-4 Weak = A) | A A, third A refused (repeat limit 2) |
| 9 | Late press (just after the connect point) with Overhaul 17 on / off (F6) | kept with AFTER, dropped with BEFORE (unless the Combo Assist package is enabled: its 0.30 s window applies too) |
| 10 | Timeout: one W, then nothing | string closes, Leonardo returns to idle |
| 11 | Dash, then W during the dash recovery | string starts at slot 1 (Overhaul 13) |
| 12 | Lock-on (R3 / T), switch targets mid-string | each move aims at the lock |
| 13 | Moving targets, several enemies, smart targeting | each move turns to the best enemy |
| 14 | Crystals: new save without upgrades, Retail unlocks | AAC/AABB/AABC/AABBB show [LOCKED], string stops there; Sandbox plays them |
| 15 | Boss fight as Leonardo (e.g. Battle Nexus) | same as 2-6; boss reactions retail |
| 16 | Turtle Companions on, switch to Raphael / Mikey / Don, and to Leonardo again | others: retail tree; Leonardo: custom; AI Leonardo: retail |
| 17 | Karai / Slashuur variants: tap / hold Strong, A+B | unchanged |
| 18 | F5 off mid-string, F6 BEFORE / AFTER | retail behaviour back at once |
| 19 | Experimental ON: B and RunAttack in slots 2-4 | B: uncharged swing, no charge glow; watch for pose pops |

Please note especially: pose pops at non-retail cuts, AABBB/RunAttack drift, B from slot 2+.

## Known limits

* Leonardo only. Other characters, AI companions and demos keep the retail tree.
* Not played yet: cut blending (blend time 0, as retail) may pop between motions not authored to follow
  each other. Strings that launch (AAC, B, RunAttack) usually make the next move miss.
* RunAttack in a string skips the per-hit Overhaul aim (retail `CAttackRun` does not call it either).
* Charging is only possible in slot 1. B in a later slot is the uncharged swing.
* Settings are not saved between runs (like the Overhaul tab). One profile per session.
* The A+B chord in a string is Strong. There is no third "special" column yet.
* The manager must write `feature=custom-combo-architect` from the package's featureFlags, as it does for
  `cool-lighting`; if the tab says "package not enabled", check `.t2-mod-manager\features.txt`.

## Next milestone

1. Play-test this build; tune the cut points (Full/Short) and drop or keep B / RunAttack.
2. Save/Load (`TMNT2_combos.ini`), several presets per character.
3. Character adapters: the same move library for Raphael (his AAC grab), Michelangelo (Overhaul speed),
   Donatello, then the boss variants (Karai's tap/hold B, Slashuur), using each character's own statuses.
4. Optional per-transition blend time for non-retail pairs if pops show up.
5. A third column for the A+B chord, aerial strings (JAttack enders), and Balanced vs Sandbox rule sets.
