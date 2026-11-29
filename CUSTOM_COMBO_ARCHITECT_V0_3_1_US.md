# TMNT2 Custom Combo Architect v0.3.1 (Debug Tools v1.2.32, US) — crash fix

## Your report

The game crashed while you were playing v0.3.0 (`TMNT2_crash_20261129_215749_984`).

## Cause (from the crash dump)

`EXCEPTION_ACCESS_VIOLATION`, read of address 0x4 at RVA 0x146A63 =
`CCharacter::GetBonePositionOfPositionCheck`. Call stack (from the dump's memory list and the build map):

```
CStageBaseSequence -> CGameStage::Period -> CGameObjectManager -> CGimmick::Run
-> CEnemyGeneratorBase::generate -> CSettingEnemyGenerator::OnGenerate -> CEnemy::New
-> C083Hun::C083Hun -> CBaseHunChr::CBaseHunChr -> CThinkingStatusObserver::CThinkingStatusObserver
-> CEnemyUtils6045::EntryTraceEffect(WHITESMOKE, TRACE_BODY) -> CEffectManager::PlayTrace
-> NotifyCoolLighting -> CEffect::GetPositionFromObject -> CEnemyTracer6045::GetPosition
-> CCharacter::GetBodyPosition -> GetBonePositionOfPositionCheck   (model = null)
```

**Hun's smoke effect** is started inside Hun's own constructor, before he has a model. Cool Lighting
v1.0.0 asked every new effect for its position at once, through the tracer, and the tracer read the missing
model. Retail never asks there: the effect places itself on its first update, when the model exists.

**Not caused by Custom Combo Architect.** The combo log shows no string running; Leonardo was running and
dashing. The bug has been in every core with Cool Lighting since Cool Lighting v1.0.0 and Enhanced Graphics
v1.1.5. It only triggers when Cool Lighting is enabled and a Hun spawns.

## Fix

* `NotifyCoolLighting` no longer reads the tracer. A traced effect's light starts as *pending*.
* Cool Lighting keeps a pending light dark until the effect has run (about 3 frames) and placed itself, then
  lights it from there. A light whose effect has already ended is dropped.
* `CEffectManager::GetEffectPosition` (Cool Lighting's per-frame follow) returns the position the effect set
  in its own `Run`, instead of querying the tracer a second time. Cool Lighting now reads no object outside
  the game's own access pattern.
* Visible difference: a light that follows a character starts about 3 frames later.

## Package

`Custom_Combo_Architect_v0.3.1_US.t2mod`, core priority 166, replaces v0.3.0. Everything else is as in v0.3.0.

**Note:** the Enhanced Graphics v1.1.5 core (priority 165) still has this bug. It is used when the Custom
Combo Architect package is disabled. Keep Custom Combo Architect enabled, or disable Cool Lighting when you
run without it, until Enhanced Graphics / Cool Lighting get the same fix.

## Validation

| Level | Result |
|---|---|
| Crash cause from your dump (stack + build map) | identified, see above |
| Router + board tests | PASS 59/59 |
| Forced MinGW release build (611 units) | PASS |
| Package applied to the genuine retail EXE (b8274784…) → core a3d31f33… | PASS |
| In game | **pending**: play the stage where it crashed (a Hun spawns) with Cool Lighting on |
