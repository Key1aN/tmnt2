# TMNT2 Custom Combo Architect v0.2.1 (Debug Tools v1.2.30, US) — `Custom_Combo_Architect_v0.2.1_US.t2mod`

Fix release for v0.2.0. Features, rules and controls are unchanged; see
`CUSTOM_COMBO_ARCHITECT_V0_2_0_US.md` for the Combo Board itself.

## Your feedback

* The COMBO EDITOR tab was empty in the game.
* The frame-time graph should not be on by default.
* Turtle Companions should not be on by default.

## Changes

* **Combo Board shows in the game.** The board is drawn as one ImGui command of about 34,500 indices over
  about 10,000 vertices; the other tabs stay far below that. The Debug Tools ImGui renderer passed every
  command to RenderWare in a single `RwIm2DRenderIndexedPrimitive` call covering the list's whole vertex
  range, and RW's Im2D path drops a call that doesn't fit its own vertex buffer. That left the tab blank.
  `PCDebugImGui::RenderDrawData` now sends a large command in batches of at most 2,048 vertices / 6,144
  indices, with the indices re-based to each batch's vertex window. Small commands are still one call, as before.
  Checked offline on the board's real draw data: 6 batches, every triangle sent exactly once.
* **In-game combo strip:** circles use 12 segments, so a 6-slot board stays inside the HUD's 1,800-vertex
  batch (with 20 segments some circles could have been dropped).
* **Frame-time graph starts OFF** (Debug Tools → TELEMETRY; "reset item" also returns it to OFF).
* **Turtle Companions start OFF.** Switch them on with **F9** or the TEAM tab, as before.
* Debug Tools menu v1.2.30.

## Package

* Core priority **166**; same package id, replaces v0.2.0. Keep Debug Tools v1.2.27 enabled.
* Branch `claude/custom-combo-architect-v0.2.1-us`; package branch `build-drops/custom-combo-architect-v0-2-1-package-us`.

## Validation

| Level | Result |
|---|---|
| Router + board tests | PASS 47/47 |
| Move + hit tables vs. retail data | PASS 21/21 |
| Batch splitting on the board's draw data (offline) | PASS (6 batches, all triangles, ≤ 2,048 vertices each) |
| Forced full MinGW release build | PASS (core `8e7f790dd0be8851…`, 6,337,536 bytes) |
| Package applied to the genuine retail `TMNT2.exe` | PASS (package `a5b77ee6078dfd62…`) |
| In game on your PC | **pending**: please confirm the board now appears (F3 or COMBO EDITOR) |

If the tab is still empty, tell me which menu style Debug Tools uses (ImGui or Game font)
and send `TMNT2_debugtools_imgui.ini` and a screenshot; the "Game font" style shows the text rows instead of
the board.
