# TMNT2 Custom Combo Architect v0.2.0 (Debug Tools v1.2.29, US) — `Custom_Combo_Architect_v0.2.0_US.t2mod`

Follow-up to v0.1.0. You confirmed the router works in the game (W W W S played A > AA > AABB > AABC),
but the editor was a text list. v0.2.0 replaces it with a **visual Combo Board**. The router itself is
unchanged (same rules, same connect points). Phase One research: `LEONARDO_ATTACK_LIBRARY_AND_COMBO_FEASIBILITY.md`.

Status: **compiles (forced MinGW release build); 47 router/board tests and 21 data checks pass; the
board was rendered offline from the real board code; not yet played.**

## What's new

* **Combo Board** (Debug Tools → COMBO EDITOR, or **F3** in game; the game pauses):
  * A tree that reads left to right: LEO → slot 1 → slot 2 … Every slot has a **W** circle (blue, Weak = A)
    and an **S** circle (orange, Strong = B). Curved links show every path. A link into an empty slot is faint,
    because the string ends there.
  * **The path you just played lights up** (cyan links and glowing circles); the move in progress pulses.
  * Each circle shows the move's in-game name with its motion ID under it. A coloured dot marks the
    reaction: orange = launch, purple = stun, teal = charge wave. Red rim + LOCKED = crystal missing;
    TEST = experimental.
  * **+ add slot** column, and **x** next to the last slot header removes it (3–6 slots).
* **Move picker**: a row of circles for the selected slot. **Click** one to place it. **Drag** a move
  from the picker or from another circle onto any circle to copy it there. **Right-click** a circle to clear it.
* **Move card** for the hovered / picked move: name, hits, power, reaction, the crystal it needs, and a
  **timing bar** with the hit windows coloured by reaction, the charge-wave tick and a green marker at
  "next move from X s" (the router's connect point under the current rules).
* **Pad / keyboard** on the board: D-pad / arrows move · **A** / Enter opens the picker on the selected
  circle, **A** again places the move and jumps to the next slot (fast building) · **B** / Esc closes the
  picker (only closes the menu from the board) · **X** / Backspace clears · **Y** / Delete switches custom
  combos ON/OFF · LB/RB or Q/E switch tabs. Down from the S row reaches the chip row.
* **Chip row**: ON/OFF · Preset (Showcase, Classic, saved builds) · **Save build 1/2/3** · Slots · Crystals
  · Finisher recovery · Same move limit · Experimental · HUD · Reset board. Right-click a chip to step back.
* **Saved**: the board, rules and three builds are written to `TMNT2_combos.ini` next to the game after
  every change and loaded at start. Custom combos still always start **OFF** (BEFORE/AFTER stays a
  deliberate switch).
* **In-game names**, without the word "Combo": AAB **Triple**, AAC **Blow**, AABB **Quadruple**, AABC
  **Stun**, AABBB **Aerial**, AABBC **Charge**. A and AA continue the series as **Single** and **Double**.
  B (hold) is **Charge Attack** (shown as "Hold B"); the experimental B and RunAttack are **Strong Attack** and
  **Run Attack**.
* **In-game HUD** is a small strip at the bottom centre instead of the text panel: one column per slot
  (W circle on top, S below), the played path lit with links, the move names underneath
  (`SINGLE > DOUBLE > QUADRUPLE > STUN`), and the reason in red when a press was refused. Modes: Off · Fade
  (default: hides 3 s after the string) · Always.
* The text rows still exist for the "Game font" menu style (ImGui unavailable).

## Install and switch

1. T2 Mod Manager v0.2.5: replace v0.1.0 with `Custom_Combo_Architect_v0.2.0_US.t2mod`. Keep **Debug Tools
   v1.2.27** enabled (F4 menu). Enhanced Graphics v1.1.5 / Cool Lighting v1.0.0 can stay enabled.
2. Core priority **166** (same package id, it replaces v0.1.0).
3. **F3** opens the board, **F5** switches custom strings ON/OFF, **F6** is still Combat Overhaul BEFORE/AFTER.

## Router rules (unchanged from v0.1.0)

A Weak/Strong press during a move is kept for the next slot (first press kept, Strong replaces a kept Weak,
A+B = Strong). At the current move's connect point the next slot's move for that button starts. That is the
authored chain time for Single/Double/Triple/Quadruple; otherwise 90% of the motion (Full) or the last hit
+ 1 frame (Short), never before the last hit. A press is not used, and the string ends, for an empty slot,
past the length, a locked move (Retail crystals), an experimental move while those are off, or over the repeat
limit. Slot 1 with the retail opener (Single / Hold B) runs the retail code (charge, run attack after a 1 s
run, Overhaul's attack out of guard/dash). A hit, dash cancel, guard, character switch, motion end or F5 ends
the string. Only Leonardo, only the human-driven turtle; others, AI companions and demos use the retail tree.

## Code changes since v0.1.0

| File | Change |
|---|---|
| `CustomComboArchitect.{hpp,cpp}` | names; per-hit table (`s_aHits`); builds + `TMNT2_combos.ini`; HUD state + fade; `BoardInput` (pad/keys); `DrawBoardImGui` (board, picker, card, chips; ImGui draw lists, drag and drop) |
| `DebugToolsProcess.cpp` | COMBO EDITOR tab draws the board (window widened once), board input before the list navigation, B/Esc closes the picker first, **F3**, circle HUD strip (Im2D disc/ring/line helpers), menu v1.2.29 |
| `tests/host_test.cpp` | +15 tests: pad editing, picker back/accept, clear, add slot, Y switch, settings file, builds, preset cycle, HUD state + fade, names |
| `tests/verify_move_table.py` | also checks the per-hit table (windows, power, reaction, wave time) |

## Package

* Core EXE SHA-256 `01dd21d2268a341794d83bf0ae251a950c1981043c519f4884d9785279308f3f` (6,337,536 bytes); package SHA-256 `f6cc11d7424024dcf3f6fd94e9da4225a5a43156120dd88d32f88506a486333e`.
* Branch `claude/custom-combo-architect-v0.2.0-us` (on v0.1.0). Package branch
  `build-drops/custom-combo-architect-v0-2-0-package-us`.

## Validation

| Level | Result |
|---|---|
| Move + hit tables vs. retail data (`verify_move_table.py`) | PASS 21/21 (10 moves, 11 hit sets) |
| Router + board tests (`run_tests.sh`) | PASS 47/47 |
| Board rendering | rendered offline from the real `DrawBoardImGui` with the vendored ImGui 1.91.9 (default font, so the in-game look differs a little) |
| Forced full MinGW i686 release build | PASS |
| Package applied to the genuine retail `TMNT2.exe` | PASS |
| GitHub Actions MSVC build | see the commit's CI run |
| In game on your PC | **pending** |

## What to check on your PC

1. F3 in a stage and in Combat Lab: the board opens and the game pauses; F3 again closes it.
2. Mouse: click circles, click picker moves, drag between circles, right-click to clear, + / x for slots.
3. Pad: D-pad around the board, A → picker → A places and jumps to the next slot, B backs out of the picker
   (a second B closes the menu), X clears, Y toggles ON/OFF, down to the chips.
4. Save build 1, change the board, Preset → Build 1 restores it; restart the game: board and builds are back,
   custom combos OFF.
5. Fight: the bottom strip lights the path and names the moves; a locked move shows the red reason.
6. Window size: the tab widens the Debug Tools window once; tell me if anything is cut off at your resolution
   or menu size.

## Known limits

Leonardo only · not played yet · no per-move animation preview (the card shows data, not motion) · cuts
between moves that weren't authored to follow each other may pop · charging only in slot 1 · the A+B chord
counts as Strong.

## Next milestone

Character adapters (Raphael, Michelangelo, Donatello, then Karai/Slashuur), animated move previews on the
card (a small 3D viewport playing the motion), and a third column for A+B.
