---
name: tmnt2-live-dev
description: Fast zero-restart TMNT2 Battle Nexus PC development via the Live Dev Bridge (127.0.0.1:20042), scripts/t2.ps1, loose-file dev_override/, hot shader reload, and LiveMod DLL hot-reloading. Use whenever iterating on a running TMNT2_Dev.exe before packaging a release .t2mod.
---

# TMNT2 Live Dev Pipeline

Always use this inner loop for active development, tuning, spawning, warping, shader edits, and prototyping. Only build `.t2mod` packages via T2 Mod Manager **once** when the user approves a finalized change.

## Hard Safety Boundaries
- Never overwrite `C:\TMNT2-CMM\TMNT2-Test\TMNT2.exe`, `TMNT.DAT`, or `T2-Mod-Manager-Data\state.json`. Dev builds deploy ONLY to `TMNT2_Dev.exe`.
- Never commit retail files (`TMNT2.exe`, `TMNT.DAT`, `TMNTE.DAT`, `*.lpac`, `*.anm`, `*.chr`) or scratch DLLs with hardcoded EXE addresses.
- All Live Dev code is `#if defined(TMNT2_DEBUG_TOOLS)` and **100% dormant** unless `-devbridge`, `-devoverride`, `-devdll`, or `-devstage` is passed.

## Local Incremental Build (~5–8s)
```powershell
Set-Location C:\TMNT2-CMM\tmnt2-build
cmake --build --preset vs2022-release --parallel
```
Output: `C:\TMNT2-CMM\tmnt2-build\bin\win\d3d9\release\TMNT2.exe` (+ `.pdb`, `.map`).

## Launch `TMNT2_Dev.exe`
```powershell
Copy-Item C:\TMNT2-CMM\tmnt2-build\bin\win\d3d9\release\TMNT2.exe C:\TMNT2-CMM\TMNT2-Test\TMNT2_Dev.exe -Force
powershell -ExecutionPolicy Bypass -File C:\TMNT2-CMM\tmnt2-build\scripts\tmnt2_dev.ps1 -NoBuild -Stage drako -Char shredder
```
With `-devbridge` active, the game keeps ticking in the background when Alt+Tabbed (without stealing keyboard/controller input), and warps skip movies, fade-out, and intro banners (~0.3s).

## Instant CLI (`scripts/t2.ps1`, ~50ms)
```powershell
$t2 = "C:\TMNT2-CMM\tmnt2-build\scripts\t2.ps1"
& $t2 ping
& $t2 state
& $t2 warp karai shredder
& $t2 reload
& $t2 box red          # bypasses IsAreaCrystalTaken() automatically
& $t2 item pizza
& $t2 enemy foot_sword 3
& $t2 hp 300
& $t2 god on
& $t2 tp 0 1 0
& $t2 gfxkeys          # list exact Enhanced Graphics key names + values
& $t2 gfx <key> <val>
& $t2 lgtkeys          # list exact Cool Lighting key names + values
& $t2 lgt <key> <val>
& $t2 reload-gfx
& $t2 reload-lgt
& $t2 shaders [dir]
& $t2 shot out.bmp
& $t2 dll [path.dll]
& $t2 overrides
```

## HTTP Endpoints (`http://127.0.0.1:20042`)
- **Status:** `GET /ping`, `GET /state`, `GET /override/list`
- **Warp/Stage:** `POST /stage/warp?stage=<name|id>&char=<name>&costume=<name>`, `POST /stage/reload`
- **Spawn:** `POST /spawn/box?item=<item>&dx=&dy=&dz=`, `POST /spawn/item?item=<item>`, `POST /spawn/enemy?id=<id>&count=1..6&dist=4.0`
- **Player:** `POST /player/set?hp=<n>&god=<0|1>&x=&y=&z=&dx=&dy=&dz=`
- **Graphics/Lighting:** `GET /graphics/keys`, `POST /graphics/set?key=&value=` (or `enabled=0|1`, `preset=0..3`), `GET /lighting/keys`, `POST /lighting/set?key=&value=` (or `enabled=0|1`), `POST /reload/graphics`, `POST /reload/lighting`, `POST /reload/shaders?dir=`
- **Other:** `POST /difficulty/set?setting=&value=`, `POST /combatlab/action?cmd=`, `POST /screenshot?out=`, `POST /override/set?dir=`, `POST /dll/reload?path=`, `POST /dll/unload`

## Built-In Aliases
- **Boss stages:** `drako`/`dorako` (`st60x_d10`), `karai` (`st57nb`), `leatherhead` (`st42nb`), `shredder`/`ultimateshredder` (`st58ob2`), `shredder1` (`st58ob1`), `hun` (`st56nb`), `slashuur` (`st50nb`), `usagi` (`st60x_d09`), `splinter` (`st60x_d07`), `traximus` (`st30nb`), `spasmosaur` (`st31nb`), `ultimateninja` (`st44nb`), plus any `st*` / `m*` shorthand or numeric `STAGEID`.
- **Characters:** `leo`, `rap`, `mic`, `don`, `sla`, `cas`, `kar`, `spl`, plus **`shredder`/`ultimateshredder`/`megashredder`** (`PLAYERID::ID_LEO` + `COSTUME_SHREDDER`).
- **Costumes:** `none`, `samurai`, `nexus`, `shredder`.
- **Items:** `red`, `green`, `white`, `orange`, `pizza`, `soda`, `shuriken`, `antique`, `invincible`, `comeback`, `none`.
- **Enemies:** `foot`/`foot_sword`, `foot_staff`, `foot_archer`, `foot_tech`, `foot_sumo`, `foot_mech`, `mouser`, `karai`, `hun`, `hun_b`, `leatherhead`, `drako`, `slashuur`, `shredder`, or numeric `ENEMYID`.

## Loose-File Override (`dev_override\`)
Drop a patched asset at `C:\TMNT2-CMM\TMNT2-Test\dev_override\common\...` (e.g. `common\stage\st42nb.lpac`), then call `& $t2 reload`. No `TMNT.DAT` patching required.

## Hot-Reloadable C++ LiveMod DLL (< 1s)
For prototyping new C++ logic without restarting `TMNT2_Dev.exe`:
```powershell
powershell -ExecutionPolicy Bypass -File C:\TMNT2-CMM\tmnt2-build\tools\LiveMod\build_livemod.ps1 -Source tools\LiveMod\MyMod.cpp -OutDll build\livemod\MyMod.dll -Reload
```
Uses `src/System/PC/PCDevModAPI.hpp` (pure C/C++11 ABI, shadow-copied before `LoadLibraryA`).
