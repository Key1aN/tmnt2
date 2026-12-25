---
name: tmnt2-build-and-triage
description: Build TMNT2 Unified Core US (local MSVC or GitHub Actions via gh CLI), run unit tests, package .t2mod files, and resolve TMNT2_crash_*.log RVAs against .map/.pdb symbols. Use for C++ build/test loops, CI runs, .t2mod packaging, or crash debugging in Key1aN/tmnt2.
---

# TMNT2 Build, Package & Crash Triage

## 1. Local Fast Build (when VS 2022 Build Tools + CMake are installed)

1. Ensure `DXSDK_DIR` is staged (one-time):
   ```powershell
   powershell -ExecutionPolicy Bypass -File scripts/stage_local_dxsdk.ps1
   ```
   This stages verified Windows SDK DirectX 9 headers and x86 libs into `C:\TMNT2-CMM\_toolchain\dxsdk` and sets user `DXSDK_DIR`.
2. Configure & build US Win32 Release:
   ```powershell
   cmake --preset vs2022 -DOPT_EU_BUILD=OFF -DOPT_DEBUG_TOOLS=ON
   cmake --build --preset vs2022-release --parallel
   ```
3. Run Combat Overhaul unit tests from a 32-bit MSVC Dev Prompt (`VsDevCmd.bat -arch=x86`):
   ```cmd
   cl /nologo /EHsc /std:c++17 /I src tools\CombatOverhaul\tests\AttackWarningGateTests.cpp /Fe:build\AttackWarningGateTests.exe && build\AttackWarningGateTests.exe
   cl /nologo /EHsc /std:c++17 /I src tools\CombatOverhaul\tests\ImpactTimingTests.cpp /Fe:build\ImpactTimingTests.exe && build\ImpactTimingTests.exe
   ```

## 2. Cloud Build via GitHub Actions (`gh` CLI)

1. Push branch (`dev/core-us`, `feature/*`, or `antigravity/*`) to `origin`.
2. Watch the unified workflow:
   ```powershell
   gh run list --workflow build-tmnt2-core-us.yml --limit 5
   gh run watch --exit-status
   ```
3. Download the build artifact (contains `TMNT2_Core_Unified_US.exe`, `.pdb`, `.map`, and `SHA256SUMS.txt`):
   ```powershell
   gh run download <RUN_ID> -D C:\TMNT2-CMM\Symbols\run-<RUN_ID>
   ```
   Or fetch `origin/build-drops/dev-core-us`.

## 3. Crash Triage (`TMNT2_crash_*.log` + `.map`)

1. Inspect the newest `TMNT2_crash_*.log`, `TMNT2_fatal_*.log`, and `TMNT2_Slashuur_trace.log` in `C:\TMNT2-CMM\TMNT2-Test`.
2. Match the active `TMNT2.exe` SHA-256 (from `TMNT2-Test\T2-Mod-Manager-Data\state.json`) against `SHA256SUMS.txt` under `C:\TMNT2-CMM\Symbols\`.
3. Resolve the crash `ModuleRVA` (or `ExceptionAddress`) directly against the matching `.map` file:
   ```powershell
   powershell -ExecutionPolicy Bypass -File scripts/resolve_crash_rva.ps1 `
     -MapPath "C:\TMNT2-CMM\Symbols\<build>\<name>.map" `
     -Rva "0x0004CF62"
   ```
4. Inspect the resolved C++ function and nearby calls, check `TMNT2_Slashuur_trace.log` for context before the fault, and never guess fixes without verifying the exact faulting instruction or null pointer path.

## 4. Packaging `.t2mod` & Validation

- Package scripts live in `scripts/package_*.ps1` and `tools/*/pack_t2mod.py`.
- Always verify:
  - PE32 x86 architecture of the packaged `TMNT2.exe`
  - SHA-256 manifest hashes and ZIP allowlist
  - All cumulative `feature=*` flags remain intact
  - No retail files entered Git (`git status` + `git ls-files`)
- Drop finalized packages into `C:\TMNT2-CMM\Mod-Packages\` and archive matching `.pdb`/`.map` into `C:\TMNT2-CMM\Symbols\`.
