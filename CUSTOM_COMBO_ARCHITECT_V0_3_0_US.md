# TMNT2 Custom Combo Architect v0.3.0 (Debug Tools v1.2.31, US) — `Custom_Combo_Architect_v0.3.0_US.t2mod`

## Your question

How do you delete the connection Blow (slot 3 S) → Stun (slot 4 S) but keep Triple / Quadruple (slot 3 W) →
Stun (slot 4 S)?

That wasn't possible before: a slot held one move per button, and every path into it worked. v0.3.0 adds
**cut links**.

## Cut links

* **Mouse:** move over a link between two circles; it turns white and a tooltip names it
  ("Blow (slot 3 S) > Stun (slot 4 S)"). **Click** to cut it, click again to restore it.
* **Pad / keys:** select the circle the link starts from, press **Y** (Delete) for link mode. **Up/down**
  picks the link to the next slot's W or S, **A** (Enter) cuts or restores it, **left/right** moves along the
  string, **B** or **Y** goes back.
* A cut link is a **red dashed line with ×**. Pressing that button after that move **ends the string**, like
  an empty slot. The router reports `link cut: Blow > Stun` on the board and in red on the in-game strip
  (the reason now stays visible after the move plays out). Every other link into the same slot still works.
* Example (Showcase, all crystals): cut slot 3 S → slot 4 S, then
  W-S-S-S = Single > Triple > Blow, then stops ·
  W-S-W-S = Single > Triple > Quadruple > Stun (still works) ·
  W-S-S-W = Single > Triple > Blow > Aerial (still works).
* Cuts are saved with the board and with each build in `TMNT2_combos.ini`. The profile line gets
  `|c1,...,c6`, one bit mask per slot transition: 1 = W→W, 2 = W→S, 4 = S→W, 8 = S→S. Older files load
  with no cuts.

## Other changes

* **Y on the board** now opens link mode. Custom combos ON/OFF: **F5** or the first chip.
* "Reset board" also returns the board cursor to slot 1 W.
* Debug Tools menu v1.2.31. Everything from v0.2.1 is kept (board batching fix, frame-time graph and Turtle
  Companions OFF by default).

## Validation

| Level | Result |
|---|---|
| Router + board tests (`run_tests.sh`) | PASS 59/59 (+12: the cut example, other links kept, refusal reason, saved bits, pad link mode) |
| Move + hit tables vs. retail data | PASS 21/21 |
| Board render with a cut link and a hovered link (offline, real board code) | as expected |
| Forced MinGW release build | PASS (core `288d293955cd7626…`, 6,342,656 bytes) |
| Package applied to the genuine retail `TMNT2.exe` | PASS (package `635a05773d0cfc97…`) |
| In game | **pending** |

## Package

Core priority 166, same package id (replaces v0.2.x). Branch `claude/custom-combo-architect-v0.3.0-us`;
package branch `build-drops/custom-combo-architect-v0-3-0-package-us`.

## Next

Real branching, where a slot plays a different move depending on the path (Blow → S = Stun but
Quadruple → S = Charge), would make the board a full tree (up to 2 + 4 + 8 … nodes). Cut links cover the
"stop this path" case without that. If you want different moves per path, say so and I'll design the tree view.
