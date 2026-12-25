# `Key1aN/tmnt2` Project Rules

This repository is the unified US/NA PC modding fork of `xntrz/tmnt2` (*TMNT 2: Battle Nexus*, RenderWare v3.7 + CRIWARE + Direct3D 9 + ImGui).

## Branch & Workflow Rules
- **Canonical integration branch:** `dev/core-us` (contains all cumulative mods including Playable Ultimate Shredder v2.10.1, Nexus Chaos + Free Co-op Select, Custom Combo Architect v0.4.0, Enhanced Graphics v1.1.5, Cool Lighting v1.0.0, Karai Boss Variant v1.5.0, and Impact-Relative Parry Readability v1.2.44).
- **CI workflow:** Use `.github/workflows/build-tmnt2-core-us.yml` (do not create new per-version workflow copies).
- **No retail files in Git:** Never commit `TMNT2.exe`, `TMNT.DAT`, `TMNTE.DAT`, or `*.lpac` / `*.anm` / `*.chr`.

## Coding & Architecture Rules
- **Runtime feature gating:** Add a new `FLAG_*` + `Is*Enabled()` method in `src/System/PC/PCModFeatures.hpp` and parse `feature=<slug>` in `src/System/PC/PCModFeatures.cpp` for every new mod feature. Update `tools/CustomComboArchitect/tests/stub/System/PC/PCModFeatures.hpp` if needed so host tests stay green.
- **Win32 x86 C++11/17 MSVC compatibility:** The game builds as 32-bit x86 (`vs2022`, `-DOPT_EU_BUILD=OFF -DOPT_DEBUG_TOOLS=ON`). RenderWare v3.7 (`vendor/rwsdk37`) and CRIWARE (`vendor/cri`) are already vendored—do not add external engine installs.
- **Asset/LPAC modifications:** Follow the `tmnt2-lossless-assets` skill. Never rebuild full `TMNT.DAT`; splice only targeted AFS/LPAC entries.

## Local Paths & Verification
- Local test game install: `C:\TMNT2-CMM\TMNT2-Test`
- Local `.t2mod` package output: `C:\TMNT2-CMM\Mod-Packages`
- Local symbol archive (`.pdb`/`.map`): `C:\TMNT2-CMM\Symbols`
- Local DirectX SDK staging helper: `scripts/stage_local_dxsdk.ps1`
- Crash RVA resolver: `scripts/resolve_crash_rva.ps1`
- For detailed build, packaging, and crash-triage procedures, activate the `.agents/skills/tmnt2-build-and-triage/SKILL.md` skill.
