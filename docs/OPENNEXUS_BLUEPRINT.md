# OpenNexus — Master Architecture Blueprint

> **Status:** Locked architectural specification (pre-Phase 1). No copyrighted retail assets are included or permitted in this repository.

OpenNexus is a modernized, 64-bit, cross-platform engine port and modding platform for *Teenage Mutant Ninja Turtles 2: Battle Nexus* (2004), built directly on the decompiled C++ codebase in [`Key1aN/tmnt2`](https://github.com/Key1aN/tmnt2).

---

## 1. Identity, Repositories & Executables

- **Project Name:** **OpenNexus**
- **Canonical Branch:** `opennexus` on `Key1aN/tmnt2` (leave `master` untouched).
- **Companion / Legacy Repos:**
  - `Key1aN/T2-Mod-Manager` — frozen/maintained solely for legacy 2004 retail `TMNT2.exe` players.
  - **Standalone Legacy Mod Converter Tool** — separate tool outside the modern engine that converts legacy `.t2mod` / `.lpac` / x86 EXE-patched mods into modern OpenNexus mod folders with compatible Luau scripts and JSON patches.
- **Desktop Executables** (shared C++20 / SDL3 / Dear ImGui codebase):
  - `OpenNexus.exe` / `opennexus` — launches directly into the game (triggers First-Run Setup only if `base/` is missing; also exposes the in-game Mod Manager and toggleable Debug/Modder Dashboard).
  - `OpenNexus-Launcher.exe` / `opennexus-launcher` — dedicated pre-launch hub for First-Run Setup, `base/` verification & repair, Mod Manager, **`$0`-cost Dusklight-style Mod Browser** (curated GitHub Pages `catalog.json` + optional GameBanana tab), Mod Profiles/Modpacks, per-mod `config_schema.json` settings, Graphics API / Display / Save Profile pre-config, Safe Mode crash recovery, launching the game, desktop **`opennexus://` 1-Click Install** URI handling, and the main-page **"Make a Mod (with AI)" / "Connect an AI Assistant"** wizard.
- **Companion CLI / MCP Helper Binaries:**
  - `opennexus-check` — instant `<1s` headless CLI mod validator (JSON schemas, referenced IDs, Luau types & sandbox rules, GLSL shaders, glTF rigs) emitting structured JSON errors.
  - `opennexus-mcp` — tiny opt-in stdio MCP bridge binary letting desktop AI coding agents connect cleanly even before launching the game (paired with direct `127.0.0.1` Streamable HTTP while running).
- **Android Build:** Single unified **OpenNexus** APK (Launcher + Game).
- **Storage Paths:**
  - **Standard Install (default):**
    - Windows: `%APPDATA%/OpenNexus/`
    - Linux / Steam Deck: `~/.local/share/OpenNexus/`
    - Android: app user data directory
  - **Portable Install (`portable.txt`):** If an empty `portable.txt` marker sits beside the executable (created automatically when the user picks Portable Mode in Setup), all saves, config, mods, `modkit/`, and extracted `base/` data live inside the local game directory (ideal for USB drives and Steam Deck SD cards).
- **Modding & Netplay Identifiers:**
  - Luau API namespace: `onx.*` (e.g., `onx.player`, `onx.enemy`, `onx.combat`, `onx.ui`, `onx.audio`, `onx.render`)
  - Mod package extension: `.onx` (single-file `.zip` bundle with `mod.json` at root, mounted directly in VFS without unpacking alongside loose folders)
  - Desktop 1-Click Install URI scheme: `opennexus://`
  - Auto-exported Luau type definitions & AI workspace: `modkit/` (placed beside `mods/`), containing `onx_api.d.luau`, JSON Schemas, guides, templates, and local ID catalogs
  - Online Co-op room codes: `ONX-XXXX-XXX`

---

## 2. Strict Non-Negotiable Rules

1. **Zero AI-Generated Artwork ("No AI Slop"):**
   - Never autonomously generate backgrounds, logos, icons, banners, UI art, or textures.
   - Use clean, minimal, neutral styling during development and explicitly ask the user for artwork (or use user-provided files from `D:\OpenNexus\OpenNexus-Private\artwork\`), unless the user specifically asks for generated assets.
2. **Zero Copyrighted Retail Assets in Git:**
   - Never copy, stage, commit, or push retail `TMNT.DAT`, `TMNTE.DAT`, `TMNT2V00..05.DAT`, audio banks, `.sfd` movies, ISOs, `tmntsave.dat`, or extracted `base/` files into `Key1aN/tmnt2` or any public repo.
3. **Preserve the ~195k-Line C++ Gameplay Core:**
   - Keep `src/Game/Component/` and `src/Game/Sequence/` intact (~195,078 lines across 896 files) so authentic 2004 combat feel, frame data, AI, gimmicks, and stage flow are preserved.
   - Do **not** rewrite the game in Unity, Godot, or Unreal. Replace the layers underneath (`src/Game/System/` and `src/System/`).
4. **100% Pure 2004 Retail Gameplay Offline Baseline:**
   - Built into base engine: dynamic (unlimited) memory pools, Hor+ widescreen, built-in Crash Reporter, unconditional RenderWare evaluation watermark removal (`rwNoEvalCameraEndUpdate` in `src/System/Common/rweval.cpp`, later removed completely with RenderWare), and the hidden-by-default toggleable Debug/Modder Dashboard.
   - **All** gameplay/content mods — including *Cold Breath*, *Very Hard / Extreme / Souls Like*, *Ultimate Slashuur*, *Training / Practice Mode*, *Speedrun Timer / LiveSplit*, and *Replay Recorder UI* — ship as **separate compatible mods**, never baked into base gameplay.
5. **Vanilla-Only Base Difficulty Values:**
   - Base saves and imported legacy `tmntsave.dat` saves strictly normalize difficulty to vanilla values (`Easy = 0`, `Normal = 1`, `Hard = 2`).
   - Any legacy fork custom difficulty values (`3 = Very Hard`, `4 = Extreme`, `5 = Souls Like`) are cleanly clamped to vanilla `Hard` on import.

---

## 3. Target Platforms, Input & Android UX

- **First-Class Build Targets:**
  - **Windows x64**
  - **Linux x64 / Steam Deck**
  - **Android (ARM64)**
- **Toolchain & CI:** 64-bit C++20 CMake builds with GitHub Actions CI across Windows x64, Linux x64, and Android ARM64, plus synthetic unit tests and headless OpenGL (`llvmpipe`) rendering verification.
- **Input & Prompts:**
  - Full remapping for **Keyboard, Mouse, Xbox, PlayStation, Switch, and Touch**.
  - Automatic controller-prompt icon switching based on the active input device.
- **Android Experience:**
  - Full Bluetooth/USB gamepad support + customizable on-screen touch controls (auto-hidden when a controller is connected).
  - Android SAF file picker during First-Run Setup (PC folder, ZIP archive, or ISO).
  - Mobile-friendly compressed OGG/PNG base asset option to reduce storage footprint.
  - Optional **"Delete source archives after verified extraction"** toggle to free space after SHA/integrity verification succeeds.

---

## 4. First-Run Setup Wizard, Zero-Archive Asset Pipeline & Saves

### 4.1 First-Run Setup Wizard Flow
1. **Step 1 — Install Mode Prompt (Standard vs. Portable):**
   - Explicitly ask the player to choose **Standard Install** or **Portable Install**, with a clear side-by-side explanation (OS user directory surviving app updates vs. self-contained folder for USB/Steam Deck SD cards).
   - Choosing Portable creates `portable.txt` automatically.
2. **Step 2 — Multi-Source Detection & Extraction:**
   - **Priority 1 — Retail PC USA:**
     - Installed PC folder containing:
       - `TMNT.DAT` (common AFS archive, ~502 MB, SHA-256 `cadae3cea3ad60a1f61acf4984f47adb15efccc880fe82c254b332196caa04b2`)
       - `TMNTE.DAT` (English language AFS archive)
       - `TMNT2V00.DAT` .. `TMNT2V05.DAT` (cutscene `.sfd` AFS archives per `src/Game/System/Movie/MovieDataManagerTable_PC_NA.hpp`)
       - `WaveData.bin`, `TrSeData.bin`, `SeData.bin` (SFX wave banks per `src/System/Common/Sound/SdLoader.cpp`)
       - `strbgm.vas` (+ `strbgm1.vas` .. `strbgm3.vas` if present)
       - `voice0.bin` .. `voice15.bin` (voice banks)
     - **3-Disc PC ISO Set (CD1 / CD2 / CD3):** Embedded ISO9660 + InstallShield CAB extraction (no disc mounting or 2004 Windows installer required).
     - **PC ZIP Archive:** Ideal for Android SAF file picker and portable setups.
   - **Priority 2 — Retail PC EU:** Multi-language EU DAT support (`TMNTG.DAT`, `TMNTF.DAT`, `TMNTS.DAT`, `TMNTI.DAT`, etc.).
   - **Priority 3 — PS2 DVD ISO Importer Plugin:** Modular later importer decoding PS2-native VU1/VIF geometry, GS-swizzled CLUT textures, and SPU2 VAG ADPCM into the **exact same** `base/` format.

### 4.2 Open Standard `base/` Formats (Zero AFS / `.DAT` / `.LPAC` / CRIware at Runtime)
- **Textures:** `.png` (decoded from `.txd` / `RtPITexDictionary`).
- **3D Models, Skeletons, Animations, Maps & Collision Meshes:** **glTF 2.0 (`.glb`)** (converted from `.dff`, `.tdff`, `.anm`, `.bsp`, `.mdff`).
- **Audio:** Individual **`.wav` / `.ogg`** files extracted from `WaveData.bin`, `TrSeData.bin`, `SeData.bin`, `strbgm*.vas`, and `voice*.bin`, supporting standard `LOOPSTART` / `LOOPLENGTH` metadata for seamless custom BGM looping.
- **Cutscenes:** Fast-remuxed **MPEG + OGG** from `.sfd` (zero quality loss, zero CRIware Sofdec at runtime), plus **`.mp4` / `.webm`** mod video override support.
- **Gameplay & Data Tables:** Human-readable **JSON** (converted from `.epb`, `.chr`, `.mgd`, `.mpd`, `.ef`, `.cmd`, and localization string tables).
- **Menus & HUD (`.2d` Maestro):** Converted during Setup into readable **JSON UI timelines** with widescreen anchors (enabling custom character select slots, HUD edits, and menu redesigns).

### 4.3 Dynamic Engine Pools (Remove 2004 Static Limits)
Replace fixed-size pools and 16-char static name buffers across `src/Game/System/` and `src/Game/Component/` with dynamic containers (`std::vector`, `std::unordered_map`, `std::string`), including:
- `src/Game/System/Motion/MotionManager.cpp` — `CHAnimation m_aHAnimation[512]` (originally 384) & `m_aHAnimationSet[16]`
- `src/Game/System/Model/ModelManager.cpp` — `MODEL_CLUMP_NUM` (80 in release)
- `src/Game/System/Texture/TextureManager.cpp` — `TEXTURE_SET_NUM` (32 in release)
- `src/Game/Component/Enemy/EnemyParameter.cpp` — `ENEMYPARAM_MAX` (594)
- `src/Game/System/Map/MapClumpModelMan.cpp` — `m_aMapModelInfo[32]`
- `src/Game/System/DataLoader/DataLoader.cpp` — `REQUEST_POOL` (16 in release)
- 16-character static name buffers (`m_szName[16]`) across managers.

### 4.4 Saves & Legacy Save Importer
- **Modern Format:** Human-readable **JSON saves**.
- **Save Profiles:** Separate **Vanilla**, **Modded**, and optional **All-Unlocked Sandbox** profiles so modded runs never pollute vanilla progress.
- **One-Way Legacy `tmntsave.dat` Importer:**
  - Reads the exact `0x578`-byte (1,400-byte) `TMNT2_SAVE_DATA` binary layout defined in `src/Game/System/SaveLoad/SaveLoadTMNT2.hpp` (`FILENAME = "tmntsave.dat"` in `src/System/PC/SaveLoad/PCSaveLoadManager.cpp`), covering retail PC and legacy fork saves (options, items, antiques, database unlocks, Nexus records, area records, secrets).
  - Auto-detected and offered during First-Run Setup, and available anytime from `OpenNexus-Launcher`, the in-game Save Profiles menu, and Android's file picker.
  - Normalizes legacy fork custom difficulty values (`3/4/5`) cleanly to vanilla `Hard` (`2`).

---

## 5. Renderer (`IRenderBackend`), Two-Tier Options & GTX 1060-Tier Visuals

### 5.1 Dual Backend Strategy Behind `IRenderBackend`
1. **Primary / First Backend:** **SDL3 + OpenGL 3.3 Core (Desktop) / OpenGL ES 3.0 (Android)**
   - Fastest path to a working, testable renderer across Windows, Linux/Steam Deck, and older/budget Android devices.
   - Zero-friction GLSL mod shader hot-reload (plain `.vert`/`.frag` files compiled directly by the driver).
   - Clean headless software rendering (`llvmpipe`) on Linux CI.
2. **Second Backend:** **Vulkan (`SDL3 + SDL_GPU` — native Vulkan on Windows/Linux/Android + D3D12 on Windows)** behind the same `IRenderBackend` interface, selectable in Settings (`Auto / Vulkan / OpenGL`).

### 5.2 Clean Two-Tier Options Menu (Uncluttered for Casual Players)
- **Main Options Menu:**
  - **Graphics:** Graphics Preset (`Classic 2004`, `Vanilla+ Crisp`, `Modern Remastered [GTX 1060]`, `Ultra`, `Mobile / Battery Saver`), Graphics API (`Auto / Vulkan / OpenGL`), Resolution, Fullscreen / Borderless, Aspect Ratio, **UI Alignment (`Center 4:3 Safe` vs. `Widescreen Edge`)**, **Cutscene Aspect Ratio**, FPS Limit / VSync, Brightness, plus a single entry to open **Advanced Graphics**.
  - **Audio:** Master / Music / SFX / Voice volumes.
  - **Controls:** Full remapping (Keyboard, Mouse, Xbox, PlayStation, Switch, Touch), auto-switching prompt icons, Android touch layout customization.
  - **Game & System:** Language (**UTF-8 TrueType + RTL support** for Persian/Farsi, Arabic, Russian, Japanese, Chinese, etc.), Achievements notifications toggle, Discord Rich Presence toggle (PC/Linux), Quick Stage/Boss Restart & Skip Intro/Cutscenes toggles, Save Profile selector, Debug/Modder Dashboard toggle.
- **Collapsed Advanced Graphics Tab** *(every effect individually toggleable on/off)*:
  - **Image Quality:** Resolution scale (`50%–200%`), MSAA / SMAA, **Alpha-to-Coverage Transparency AA**, Anisotropic Filtering (`1x–16x`), Texture Filtering (`Nearest / Bilinear / Trilinear`), uncapped / `120+ FPS` rendering with smooth interpolation over the deterministic `60Hz` simulation tick.
  - **Cel-Shading:** Outline thickness slider, outline color/style presets, toon shadow bands/sharpness, classic vs. crisp resolution-independent outlines, custom mod GLSL post-processing & material shaders.
  - **GTX 1060-Tier Modern Lighting:**
    - Soft real-time **PCF Shadow Maps** (with toggle for classic circle shadows)
    - **Dynamic Point Lights** (projectiles, explosions, fire barrels, energy attacks, neon signs)
    - **Comic-style Fresnel Rim Lighting**
    - **Hemisphere sky/ground bounce lighting** (replacing flat 2004 ambient)
    - **Volumetric light shafts (god rays)** & **atmospheric height fog**
    - **SSAO**, **Bloom**, **Depth of Field**, optional **Motion Blur**
  - **Materials, Water & Post-Processing:**
    - **HDR Tone Mapping** (`ACES / Neutral`)
    - **Soft depth-faded particles**
    - **Emissive glow support** (auto-mask + optional `_emissive` texture overrides)
    - **Screen-Space / Planar reflections & wet specular sheen** (sewer water, rainy NY streets, Planet Zero ice)
  - **Camera:** FOV slider, camera zoom/distance slider, mouse camera control, camera shake toggle, free-cam **Photo Mode**.

### 5.3 Before / After Visual Showcase Mode *(Phase 7)*
- **Purpose & Placement:** Built specifically for trailer and preview video capture. Lives cleanly inside the **Debug/Modder Dashboard + Photo Mode** with quick hotkeys (`F8` / `F9`) so casual Main Options stay uncluttered.
- **Layout:** Live **Split-Screen Wipe / Curtain** with a **vertical, horizontal, or diagonal** divider — manually draggable **or** smooth automatic back-and-forth sweep (implemented cleanly via dual-FBO rendering of Preset A + Preset B composited in one lightweight pass on `IRenderBackend`).
- **Comparison Target:** Compare **any two full Graphics Presets** side-by-side in real time (e.g., `Classic 2004` vs. `Modern Remastered [GTX 1060]`, or `Vanilla+ Crisp` vs. `Ultra`).
- **Works Everywhere:** Live gameplay, paused/frozen **Photo Mode** (orbit the camera freely while sweeping the curtain), and looping **60Hz deterministic replays** (exact identical combat frames across passes).
- **Video-Capture Polish:** Clean customizable corner labels (e.g., `"Classic 2004"` | `"OpenNexus Modern"` — editable text, toggleable on/off) that automatically hide all ImGui/debug windows for clean OBS recording.

### 5.4 Modern Collision Engine
- Replace `RpCollision` with a modern **BVH triangle collision engine** preserving `src/Game/System/Map/MapCollision.cpp` material-name surface tags (`Wall-Jump`, `Ice`, `Water`, `Damage Floor`, `Death Pit`, camera areas), enabling direct **Blender -> glTF** custom stages.

---

## 6. Future-Proof Sandboxed Luau Modding Ecosystem

- **Scripting Language:** **Luau** (fast, optionally typed evolution of Lua).
- **Security Policy:** **Strictly sandboxed scripts only** — access limited to safe `onx.*` engine APIs and the mod's own directory. Zero arbitrary OS, filesystem, or network access; memory and instruction timeout limits; **no `.dll` / `.so` native plugins**.
- **Cross-Version Compatibility & Mod-to-Core Graduation:**
  - **Strict SemVer Mod API (`engine_api 1.x`)** using **stable string IDs** (e.g., `"player:slashuur"`, `"stage:st14n"`, `"se:scythe_slash"` — never raw array indices).
  - **Compatibility Shims & JSON Auto-Migrators** so existing mods keep working across engine updates.
  - **`core_modules/` Graduation with `superseded_by`:** Any future Luau+JSON mod can be promoted into an official engine release; older standalone copies installed by players automatically disable cleanly without duplicating or crashing.
- **VFS, Merging & Mod Management:**
  - Priority-layered VFS stacking **both** loose mod folders (`mods/<mod_id>/mod.json` mirrored over `base/` — best for live dev & OS File Watcher hot-reload) **and** single-file zipped packages (`.onx` / `.zip` with `mod.json` at root, mounted directly in memory without unpacking — cleanest for 1-click Mod Browser installs and Android).
  - **Deep per-ID JSON patching & additive registries** so multiple gameplay mods merge cleanly; exact same-field conflicts are surfaced clearly.
  - **Per-mod `config_schema.json`** auto-generating clean Settings UI inside the Mod Manager (inspired by `UnleashedRecomp`).
  - 1-click **`.onx` / `.zip` Install & Export** for sharing.
  - **Mod Profiles / Modpacks** (1-click switching + shareable `modpack.json` for online co-op friends).
  - **Dependencies & Compatibility Badges** (required mods, version ranges, conflicts, `Superseded by Engine`).
  - **In-Game Mod Update Checker** via optional GitHub release metadata in `mod.json` (inspired by `Dusklight`).
  - **Crash-Safe Mod Isolation & Safe Mode:** Crash Reporter pinpoints the exact faulting mod / Luau file + line and offers *"Relaunch disabling broken mod"*.
  - **Auto-Exported `onx_api.d.luau` & JSON Schemas** for full VS Code autocomplete and validation.
- **First-Class Moddability (No Engine Recompile Required):**
  - Unlimited custom playable characters & costumes (breaking the hardcoded 8-slot `PLAYERID` enum).
  - Custom enemies, bosses, and Luau-scripted AI behaviors.
  - Custom difficulties & scripted game modes (Boss Rush, Survival, Randomizer).
  - Custom Blender/glTF stages and custom Nexus tournaments.
  - Custom GLSL shaders and JSON UI timelines.
  - Built-in **Achievements** system (with popup notifications) extensible by mods via Luau.
  - **Discord Rich Presence** (PC/Linux) showing current stage, active character, and online co-op lobby slots.

### 6.1 Zero-Cost Dusklight-Style Mod Browser, Rich Mod Cards & AI-Assisted Flagging
Available in **both** `OpenNexus-Launcher` and the in-game Mods screen (neutral UI until user provides art) with **\$0 server hosting cost**:

- **Dual-Source Feeds + Custom Community Catalogs:**
  - **Official Curated Feed (GitHub Pages `catalog.json`):** Backed by a dedicated catalog repo (`Key1aN/opennexus-catalog`). Creators open a PR; GitHub Actions CI runs **`opennexus-check`**, a **retail-asset/copyright blocklist**, and **SHA-256 pinning** before merge.
  - **Optional GameBanana Tab:** Queries GameBanana's free unauthenticated public API so creators can also publish via a web UI without GitHub. Clearly tagged with an **"Unverified Community Source"** badge.
  - **Custom Community Feed URLs:** Players and friend groups can optionally add extra `catalog.json` URLs.
- **Rich Mod Cards & Detail Pages (Online & Installed Locally):**
  - **Card (Browse & Installed Grid/List):** Mod `icon`, `banner`, title, author (**Official / Verified** vs. **Unverified Community** badge), version, category/tags, short summary, file size, `engine_api` compatibility badge, and **`AI-Assisted`** badge when flagged.
  - **Detail Page:** Clickable **`screenshots[]` gallery** (full-size previews), full formatted description, changelog/release notes, dependency list, and 1-click **Install / Update / Enable / Configure / Uninstall**.
  - Remote images are cached locally for offline browsing. Mods display only real author-supplied imagery (clean neutral placeholder if omitted — zero AI-generated art).
- **Transparent `AI-Assisted` Flagging & Filtering:**
  - First-class `mod.json` and `catalog.json` fields: `"ai_assisted": true|false` plus optional `"ai_disclosure"` scope/note (e.g., code, JSON balancing, dialogue, shaders).
  - Clear **`AI-Assisted`** badge displayed on mod cards and detail pages (both Browse and Installed views), plus a Browser filter (**`All / Hide AI-Assisted / AI-Assisted Only`**).
  - Curated `opennexus-catalog` PRs enforce explicit AI disclosure.
- **Verification Pipeline & Browser UX:**
  - Client always verifies **SHA-256** (for curated feeds) and runs **`opennexus-check`** locally before enabling any downloaded mod.
  - **Automatic dependency installation:** Offers 1-click *"Install with required dependencies"*.
  - **Desktop `opennexus://` 1-Click Install URI handler:** Lets GameBanana's 1-Click Install button open `OpenNexus-Launcher` to download, validate, and install automatically.
  - **Offline catalog & thumbnail cache** + **large-download warning (`>50 MB`)** on Android mobile connections.

---

## 7. Zero-Relaunch Live Modder Studio & Stylized Debug Dashboard (Dear ImGui)

A custom TMNT-themed dark Dear ImGui dashboard (toggleable via hotkey/settings; neutral styling until user provides art). **Full studio is Desktop-focused** (Keyboard + Mouse + Gamepad, Steam Deck ready); **Android** ships a lightweight Debug Console + Mod Manager while seamlessly playing all Desktop-built mods and custom levels.

- **All Recovered Konami Debug Tools** (`src/Game/Sequence/Test/DebugMenuProcess.cpp`): God mode, HP control, frame-stepping, hitbox/collision visualizer, free-cam, stage/boss warper, enemy spawner, sound/movie tests.
- **Automatic OS File Watcher:** Save any `.luau`, `.json`, `.glsl`, `.png`, `.glb`, or `.wav`/`.ogg` in VS Code / Blender / Photoshop and OpenNexus hot-reloads it live in milliseconds (safely keeping the previous working version and displaying exact file + line errors on failure).
- **Interactive Developer Console + Live Luau REPL (`~`):** Run engine commands (`spawn`, `warp`, `god`, `timescale`, `reload`) or execute live Luau snippets inside the active match.
- **Live Entity & Scene Inspector:** Click any player, enemy, boss, gimmick, or projectile to inspect and edit HP, position, AI state, animation frame, and properties in real time.
- **Visual Hitbox & Move Frame-Data Editor:** Step frame-by-frame through any character/boss move, visually drag/resize attack hitboxes and active frame windows, test live on an enemy, and save straight back to mod JSON.
- **Texture Browser, Dumper, Exporter & Importer:** Browse every loaded character/stage/UI texture, **"Dump Seen Textures"** runtime dumper for HD packs, 1-click PNG export to a mod folder, and live hot-reload PNG/DDS/KTX2 importer (2x/4x HD supported).
- **Interactive 3D Model & Animation Viewer + `.glb` Export/Import:** Orbit/pan/zoom camera, browse characters/enemies/bosses/props, animation timeline scrubbing, wireframe/skeleton/hitbox/toon outline toggles, 1-click Blender-ready `.glb` export (rig + skin weights + textures + animations), and `.glb` importer with automatic bone/scale/material/outline validation & live preview.
- **Audio / Voice / BGM Browser, Exporter & Importer:** Preview, export WAV/OGG, live hot-reload replacements.
- **In-Game Mod Creator & Packager Wizard:** Scaffold `mod.json` + mirrored folders, export edited assets directly into it, and zip for sharing.
- **Before / After Visual Showcase Mode & Photo Mode Controls:** Configure Preset A vs. Preset B, vertical/horizontal/diagonal wipe divider (manual drag or smooth auto-sweep), customizable corner labels (auto-hiding ImGui chrome for OBS capture), and `F8` / `F9` quick hotkeys across live play, paused Photo Mode, and looping 60Hz replays.

---

## 8. Built-in Level Builder / Creative Sandbox Mode

- **Access & Format:** Opened from the Debug/Modder Dashboard (plus a clean **Custom Levels** menu entry when custom levels exist or Creative Mode is enabled). Levels save as standard shareable OpenNexus mods playable solo or in **1–4 player PC <-> Android Online Co-op**.
- **Creative Sandbox Mode:** Free-fly building mode booting straight into an empty Battle Nexus arena (no enemies), clean empty versions of other retail stages, or instant return to normal stages/menus.
- **Modular Building Kit + Unlimited Texture Picker:** Walls, floors, platforms, pillars, ramps/stairs, archways, and cubes styled with **every unpacked game texture + custom mod PNGs**, with per-piece UV tiling, scale, and offset.
- **Searchable Cross-Stage + Custom Prop Catalog:** On-demand library of all real stage props (doors, pillars, vehicles, decor, set pieces) plus custom mod `.glb` props, with live ghost preview and grid/angle/surface snapping.
- **3D Transform Gizmos & Non-Destructive Stage Reshaping:**
  - Blender/Unity-style visual Move / Rotate / Scale handles directly in the 3D viewport.
  - Per-piece collision behavior (`Solid Mesh`, `Box`, `Decoration-Only`) and real TMNT2 surface tags (**Wall-Jump, Ice, Water, Damage Floor, Death Pit**).
  - **Non-destructive triangle/section hiding + invisible Cutout Volumes** suppressing original visual and BVH collision triangles inside the box — lightweight JSON diff with instant full restore.
- **Encounter, Gimmick, Wave & Trigger Builder:**
  - 1–4 player spawns, enemy/boss spawns (including modded enemies), wave trigger zones.
  - Real TMNT2 gimmicks: breakable crates, explosive barrels, healing pizza, switches, elevators, moving platforms, wave-lock energy barriers.
  - Camera zones/rails, checkpoints, exit portals, and **custom Luau event hooks** attachable to any trigger zone or wave.
  - **Stage Atmosphere & Audio Panel:** Live directional light angle, hemisphere colors, dynamic point lights, fog, rain/snow weather, and stage BGM selector.
- **Instant Playtesting & Workflow:** 1-step switch between building and live gameplay with full BVH collision, selectable playtest camera (free 3rd-person / original / custom rails), selectable enemy AI mode, instant encounter reset, full Undo/Redo history, Eyedropper clone tool, and multi-select Blueprint copy/paste.

---

## 9. AI-First Modding SDK & Guided "Connect an AI Assistant" Wizard

Designed for **both** AI coding agents and casual players using browser chats, keeping docs permanently in sync with the engine via build-time reflection and Setup-time local catalog generation.

### 9.1 Main-Page "Make a Mod (with AI)" Hub & `"Connect Claude / ChatGPT / Antigravity / ..."` Wizard
- Placed cleanly on the main page of `OpenNexus-Launcher` (and accessible from the in-game Mods screen without cluttering gameplay Options). Uses neutral styling until the user provides artwork.
- **Dedicated Step-by-Step Setup Cards** for:
  - **Antigravity** (IDE / Desktop MCP + `modkit/` workspace)
  - **Claude** (Claude Desktop MCP + 1-line Claude Code CLI command)
  - **ChatGPT & Codex** (Codex CLI / Desktop MCP + 1-click Context Pack fallback for browser ChatGPT)
  - **Gemini** (Gemini CLI MCP + 1-click Context Pack fallback for browser Gemini)
  - **Cursor, Windsurf & VS Code (Copilot)** (MCP config + workspace setup)
  - **Any Other AI / Generic MCP** (Ollama, LM Studio, Cline, OpenCode — universal MCP JSON snippet + `AGENTS.md` path)
- **Guided 3-Step Connection Flow:**
  - Pre-filled **1-click Copy buttons** with real local machine paths already substituted.
  - Optional safe **"Auto-Configure for Me"** button for supported desktop AI apps: creates a backup of the external app's config file first, merges **only** the `opennexus` MCP entry, and includes a clean **1-click Disconnect** button.
  - Live green **"Connection Verified"** status badge once the AI pings the local bridge.
- **Quick Starter Prompt Builder:** Ends the wizard with a simple *"Pick What You Want to Mod"* selector (*Custom Move*, *Difficulty*, *Texture/Model*, *Boss AI*, *Custom Stage*, or custom idea) that copies a ready-to-paste first prompt so beginners know exactly what to send to their AI.
- **1-Click "Export AI Context Pack":** Available in both `OpenNexus-Launcher` and the Debug Dashboard — exports a compact, task-focused context bundle (*Character*, *Enemy/AI*, *Level*, *Shader*, or *Texture/Model*) ready to drop into ChatGPT, Gemini, Claude, or any browser chat.

### 9.2 Auto-Generated `modkit/` Directory (Always In Sync, Zero Copyrighted Binaries)
Lives cleanly beside `mods/`, auto-regenerated from engine reflection/metadata whenever OpenNexus updates and populated with local `base/` catalogs during Setup:
- **Universal AI Entrypoints:** `AGENTS.md`, `SKILL.md`, and `llms.txt` — token-efficient guides covering folder layout, sandboxed Luau rules, SemVer `engine_api`, stable string IDs, deep JSON patching, common pitfalls, and an explicit rule instructing AI agents/models (also included in templates and 1-click AI Context Packs) to automatically set `"ai_assisted": true` (plus an optional `"ai_disclosure"` note) in `mod.json` whenever they create or assist on a mod.
- **Typed API & Strict Schemas:** Auto-generated `onx_api.d.luau` (every `onx.*` function, event, hook, and enum with docstrings) + strict JSON Schemas (`schemas/*.schema.json`) for `mod.json`, `config_schema.json`, characters, enemies, difficulties, levels, UI timelines, and particles.
- **Modular Topic Guides:** `guides/characters.md`, `guides/enemies_ai.md`, `guides/levels.md`, `guides/shaders.md`, `guides/textures_models.md`, and `guides/ui.md`.
- **6 Minimal Verified Working Template Mods (`templates/`):** Cloneable starter mods verified by CI and `opennexus-check`.
- **Local Game ID Catalogs (`catalogs/`):** Compact searchable indexes extracted locally from the player's unpacked `base/` (stages, characters, enemies/bosses, per-character animation names, effects, sounds/BGM/voices, gimmicks, surface tags, props, and textures) so AI models never hallucinate asset or entity names.

### 9.3 Instant Headless CLI Mod Validator (`opennexus-check <mod_folder>`)
- Runs in `<1 second` with no game launch required.
- Validates `mod.json`, `config_schema.json`, JSON patches, referenced string IDs against `base/` + declared dependencies, Luau types & sandbox rules, `.glsl` shader compilation, and `.glb` rig/bone compatibility.
- Emits structured JSON errors (`file`, `line`, `code`, `suggested_fix`) so AI coding agents self-correct automatically before launching the game.
- Also runs automatically when casual users import a generated folder or `.zip` into **Mods**.

### 9.4 Opt-In Localhost AI Bridge & Dual MCP Transport (`--ai-bridge` / Dashboard Toggle)
- **Strict Security Boundary:** **Disabled by default**, bound exclusively to `127.0.0.1` localhost, and scoped solely to safe mod/test actions (query ID catalogs, validate & hot-reload mods inside `mods/`, read live Luau console logs & stack traces, warp to stages, spawn entities, capture screenshots — zero arbitrary OS, filesystem, or retail-file access).
- **Dual Transport:**
  - **`opennexus-mcp` stdio bridge binary** — works out of the box with every desktop MCP client, even before launching the game.
  - **Direct `127.0.0.1` Streamable HTTP** — active while `OpenNexus` or `OpenNexus-Launcher` is running with the bridge enabled.

---

## 10. PC <-> Android Cross-Play Online Co-op

Modeled natively in C++20 (no Win32 DLL hooks) on the MIT-licensed [`int3re/TMNT-2-BATTLE-NEXUS-COOP`](https://github.com/int3re/TMNT-2-BATTLE-NEXUS-COOP) architecture:

- **Deterministic 60Hz Lockstep:**
  - Unified `FrameInput` capturing all player inputs plus real-time queries (movie finished, voice playing, synchronous loading completion).
  - **Strict cross-architecture x86_64 <-> ARM64 determinism:** compile simulation with `-ffp-contract=off`, no `-ffast-math` in sim code, deterministic portable `Math::` trig/sqrt, deterministic Luau math, and per-frame desync hashing (RNG epoch/call-count/state hash + input hash).
- **Networking & Transports:**
  - **ENet** Direct IP / LAN + built-in **UDP Hole-Punching & lightweight open-source Relay client** (`ONX-XXXX-XXX` room codes with zero port-forwarding between Android and PC).
  - Optional **Steam lobbies / `ISteamNetworkingMessages` relay** for PC-to-PC / Steam Deck.
  - Automatic **mod-list hash handshake** ensuring all 1–4 players run matching active mods.
- **Lobby Options (Offline Stays 100% Pure Vanilla):**
  - Toggleable per lobby: **independent per-player camera**, **unlocked tether distance**, **separate HP bars & revive**, or **Classic Vanilla Shared-Screen**.

---

## 11. Execution Roadmap, Local Windows Layout & Known Technical Pitfalls

### 11.1 Nine-Phase Execution Roadmap (Core Libraries -> Playable v1.0.0)
1. **Phase 1 — Foundation, Setup Wizard, VFS & Launcher:** *(Core complete on `opennexus`)*
   - Dual-mode VFS (**both** loose `mods/<mod_id>/` folders and direct-mounted `.onx` / `.zip` bundles without unpacking, layered over `base/`) + dynamic pools + SemVer mod registry foundation (`engine_api 1.x` / `core_modules/` / `superseded_by`, `mod.json` fields including `icon`, `banner`, `screenshots[]`, `ai_assisted`, `ai_disclosure`) + early schema/ID-catalog export hooks for `modkit/`.
   - First-Run Setup Wizard (Standard vs. Portable prompt, USA PC folder / **3-CD ISO9660 + InstallShield CAB** / ZIP extractor).
   - `OpenNexus-Launcher` shell (neutral UI, ask user for art!), including the neutral-styled **"Browse Mods"** placeholder tab and main-page **"Make a Mod (with AI)" / "Connect AI"** placeholder slot.
   - Modern JSON saves, Vanilla/Modded/Sandbox Save Profiles, and vanilla-normalized legacy `tmntsave.dat` importer.
   - Unconditional RenderWare watermark removal (`src/System/Common/rweval.cpp`).
2. **Phase 2 — Middleware Removal & 64-Bit Cross-Platform Port:** *(Core complete on `opennexus`)*
   - Remove CRIware (`WaveData.bin`, `TrSeData.bin`, `SeData.bin`, `strbgm*.vas`, `voice*.bin` extraction + `LOOPSTART`/`LOOPLENGTH` + `.sfd` fast-remux to MPEG+OGG).
   - Decouple RenderWare math/types (`RwV3d`, `RwMatrix`, `RwRGBA`, `RwV2d`, `RwSphere`) from gameplay headers.
   - Enforce cross-arch x86_64 <-> ARM64 deterministic sim math.
   - 64-bit C++20 CMake + SDL3 + GitHub Actions CI (Windows x64, Linux x64, Android ARM64).
3. **Phase 3 — New Renderer, Collision, Formats & Clean Options:** *(Core complete on `opennexus`)*
   - `IRenderBackend` + **OpenGL 3.3 Core / GLES 3.0** renderer.
   - Two-tier Options menu (clean Main Options + collapsed Advanced Graphics with presets, GTX 1060 lighting, cel-shading, UI Alignment, Alpha-to-Coverage AA).
   - glTF 2.0 (`.glb`), PNG, and `.2d` Maestro -> JSON UI timeline pipeline.
   - BVH triangle collision engine preserving `MapCollision.cpp` surface tags.
   - UTF-8 TrueType font engine with RTL support (Persian/Farsi, Arabic, Russian, CJK, etc.).
   - Add **Vulkan (`SDL3 + SDL_GPU`)** backend behind `IRenderBackend` (`Auto / Vulkan / OpenGL`).
4. **Phase 4 — Live Modder Studio, AI Modding SDK, Mod Browser, Sandboxed Luau & Level Builder:** *(Core complete on `opennexus`)*
   - Strictly sandboxed Luau API (`onx.*`, SemVer shims, auto-exported `onx_api.d.luau` + JSON schemas).
   - **AI-First Modding SDK:** auto-generated `modkit/` (`AGENTS.md`, `SKILL.md`, `llms.txt` enforcing `ai_assisted: true`, schemas, modular guides, 6 verified templates, local `base/` ID catalogs), **`opennexus-check`** `<1s` headless CLI validator, opt-in **`opennexus-mcp`** stdio + `127.0.0.1` Streamable HTTP bridge, **1-click AI Context Pack exporter**, and the full **`"Connect Claude / ChatGPT / Antigravity / ..."` guided wizard** (safe config backup/merge/disconnect + live Connection Verified badge + Starter Prompt Builder).
   - Deep per-ID JSON patching & additive registries, unlimited custom characters/enemies/stages/difficulties/modes.
   - Full Mod Manager (`config_schema.json`, Profiles/Modpacks, Dependencies, Update Checker, Crash-Safe Mode).
   - **`$0`-Cost Dusklight-Style Mod Browser:** dual-source `Key1aN/opennexus-catalog` GitHub-Pages `catalog.json` (with PR CI template: `opennexus-check` + copyright blocklist + SHA-256 pinning) + optional GameBanana tab + custom feed URLs; rich mod cards & detail pages (`icon`, `banner`, `screenshots[]`, changelog, descriptions), **`AI-Assisted` badge & filter (`All / Hide AI-Assisted / AI-Assisted Only`)**, local SHA-256 + `opennexus-check` verification, automatic dependency install, desktop **`opennexus://` 1-Click Install** URI handler, offline catalog/thumbnail cache, and Android `>50 MB` download warning.
   - Stylized Dear ImGui Debug Dashboard & **Zero-Relaunch Live Modder Studio** (OS File Watcher, `~` Console + Luau REPL, Live Entity Inspector, Visual Hitbox/Frame-Data Editor, Texture Browser/Dumper/Import/Export, 3D Model Viewer + `.glb` Import/Export, Audio Browser, Mod Creator Wizard).
   - **Built-in Level Builder / Creative Sandbox Mode**.
   - Extensible Achievements & Discord Rich Presence.
5. **Phase 5 — Cross-Play Co-op, Separate Mods, Legacy Converter & Additional Importers:** *(Core complete on `opennexus`)*
   - Native C++20 **PC <-> Android Online Co-op** (ENet + UDP Hole-Punching/Relay `ONX-XXXX-XXX` + optional Steam).
   - Separate official mods: *Training / Practice Mode*, *Speedrun Timer / LiveSplit*, *Replay Recorder UI*.
   - Standalone **Legacy Mod Converter** (migrating *Ultimate Slashuur*, *Very Hard / Extreme / Souls Like*, *Cold Breath*).
   - EU PC & PS2 DVD ISO Importer Plugins + Android touch/storage polish.
6. **Phase 6 — Real Retail Extraction Audit & Playable 64-Bit `OpenNexus.exe`:** *(Strict Real-Run Exit Gate)*
   - **Day 1 Real Retail Extraction Audit:** Run `RetailUsaInstaller`, `IsoCabExtractor`, `LpacReader`, `RwMeshToGlb`, `RwTextureToPng`, `AudioBankExtractor`, `SfdRemuxer`, and `SaveConverter` read-only against `D:\OpenNexus\OpenNexus-Private\` (installed USA folder, 3-CD ISOs checking InstallShield `ISc(` vs. Microsoft `MSCF` CAB format, and `tmntsave.dat` vanilla difficulty normalization `0/1/2` -> `D:\OpenNexus\OpenNexus-Test\base\`). Fix every real-world binary parser bug uncovered (including full skeletal rigs, skin weights, bone hierarchies, and animations in `RwMeshToGlb.cpp`, plus texture alpha/formats and BGM loop points).
   - **64-Bit RW-Compat Shim + Native SDL3 Platform Layer:** Implement clean 64-bit `src/OpenNexus/Compat/` RenderWare compatibility shims + native SDL3/OpenNexus platform layer under `src/Game/System/` backed directly by `opennexus_core` (`VirtualFileSystem`, `GlRenderBackend`, `BvhCollider`, `AudioEngine`, `FontEngine`, `UiTimeline`, `SaveProfileManager`), compiling all ~195k lines of `src/Game/Component/` + `src/Game/Sequence/` into native 64-bit **`OpenNexus.exe`** with minimal edits. Keep `OPENNEXUS_BUILD_LEGACY_ENGINE` available (default `OFF`) as a side-by-side reference during Phases 6–7.
   - **Vertical-Slice Bring-Up:**
     - **Slice A:** Boot `OpenNexus.exe` directly into **Stage 1 (`ST01T`)** via `--dev-stage=st01t` (3D map, BVH collision with material surface tags, cel-shaded skinned Turtles, enemies, combat, SDL3 input, `AudioEngine`).
     - **Slice B:** Upgrade `UiTimeline.cpp` from ASCII label scanning to **full `Rt2dMaestro` / `Rt2dAnim` binary parsing** (scenes, sprites, brushes, text, keyframes, button triggers -> rich JSON UI timelines + widescreen-anchored 2D renderer), embed single-header MIT **`pl_mpeg`** + existing `libvorbis` for remuxed MPEG-1+OGG cutscenes (with optional FFmpeg/platform hook for `.mp4`/`.webm` mod videos), and bring up **Logo -> Title -> Menus -> Character Select -> Story/Nexus -> Cutscenes -> JSON Saving** end-to-end.
   - Wire `OpenNexus-Launcher.exe`'s **Play** button to launch `OpenNexus.exe`. Keep neutral dark UI styling (zero AI art) and create `docs/ARTWORK_WISHLIST.md` (exact filenames, pixel dimensions, aspect ratios for `D:\OpenNexus\OpenNexus-Private\artwork\`).
   - **Exit Gate:** Real run on user's PC confirming extraction + Stage 1 + Title/Menus + audio + cutscene + JSON save/load in native 64-bit `OpenNexus.exe`, plus green GitHub Actions CI.
7. **Phase 7 — Real Retail Polish, Full GTX 1060 Visuals, Before / After Showcase Mode & Your Artwork:** *(Strict Real-Run Exit Gate)*
   - Visually tune all GTX 1060-tier lighting, cel-shading, water/reflection, and post-processing passes with **OpenGL 3.3 / GLES 3.0 + Vulkan (`SDL_GPU`) parity**.
   - Implement **Before / After Visual Showcase Mode** (Section 5.3): dual-FBO live Split-Screen Wipe / Curtain (vertical, horizontal, or diagonal; manual drag or smooth auto-sweep) comparing any two full Graphics Presets across live gameplay, paused Photo Mode, and looping 60Hz deterministic replays, with customizable corner labels auto-hiding ImGui chrome for OBS capture (`F8` / `F9`).
   - Integrate user-provided custom artwork from `D:\OpenNexus\OpenNexus-Private\artwork\` across `OpenNexus-Launcher`, First-Run Setup, and app icons (zero AI-generated art).
   - **Exit Gate:** Real PC visual verification of OpenGL + Vulkan parity, Before/After wipe capture, and custom artwork integration.
8. **Phase 8 — Live Modding, Level Builder, Online Co-op & Flagship `.onx` Mods:** *(Strict Real-Run Exit Gate)*
   - Wire `LuauRuntime`, `ContentRegistries`, and `JsonPatcher` directly into live gameplay (unlimited character select slots, player/enemy state machines, `CCharacterAttackCalculator`, stage loader, HUD).
   - Host `StudioDashboardUi`, `LevelBuilderUi`, `FileWatcher`, `~` Console/REPL, and opt-in MCP bridge live over the 3D game viewport (real entity picking, live hitbox visualization, 1-step `F5` Level Builder playtesting).
   - Wire `CoopProtocol` / `CoopTransport` into the actual 60Hz game loop + Title Screen **Network Game** lobby and verify zero-desync **PC <-> Android** cross-play across multiple stages.
   - Convert and playtest *Ultimate Slashuur*, *Brutal Difficulties*, *Cold Breath*, *Training Mode*, *Speedrun Timer*, and *Replay Recorder* live as stackable sandboxed `.onx` mods.
   - **Exit Gate:** Real PC + Android verification of live modding, Level Builder, zero-desync cross-play co-op, and all flagship `.onx` mods stacked cleanly.
9. **Phase 9 — Real Android APK, `Key1aN/opennexus-catalog` & v1.0.0 Release:** *(Strict Real-Run Exit Gate)*
   - Real Android Gradle/NDK APK (SAF file picker for folder/ZIP/ISO, customizable touch overlay, Bluetooth controller support, GLES 3.0 / Vulkan testing on a real phone, signed APK).
   - Create **`Key1aN/opennexus-catalog`** (GitHub Pages `catalog.json` + PR CI workflow running `opennexus-check`, copyright blocklist, SHA-256 pinning, and `ai_assisted` disclosure) seeded with official `.onx` mods; keep the GameBanana tab wired to a configurable Game ID setting.
   - Remove `vendor/rwsdk37` and `vendor/cri` from the `opennexus` branch.
   - Complete full QA playthrough (Story + Nexus + Ride + Co-op + Crash Recovery / Safe Mode), publish clean install docs, and release **OpenNexus v1.0.0** (Windows x64, Linux x64 / Steam Deck, Android APK).

### 11.2 User's Local Windows Workspace (`D:\OpenNexus\`)
Keep source code, retail assets, and disposable test runs strictly separated inside `D:\OpenNexus\`:
```text
D:\OpenNexus\
├── OpenNexus-Private\    (READ-ONLY retail USA files, 3-CD ISOs, tmntsave.dat, artwork — NEVER modify or commit!)
├── OpenNexus-Test\       (disposable test builds, unpacked base/, test saves & mods)
└── OpenNexus-Dev\        (Git repositories ONLY — safe to push to GitHub)
    ├── tmnt2\            (Key1aN/tmnt2 on branch `opennexus`)
    └── T2-Mod-Manager\   (optional reference clone)
```

### 11.3 Known Technical Pitfalls to Watch
- **Existing `.gitignore` line 15 (`*.json`):** Currently ignores *all* `.json` files globally. In Phase 1, add targeted `!` negations (e.g., `!docs/**/*.json`, `!schemas/**/*.json`, `!mods/**/*.json` where tracked) so repository JSON schemas/configs can be committed cleanly while keeping user/local runtime JSON ignored if desired.
- **`MapCollision.cpp` surface tags:** Collision detection reads the **material texture name** on hit triangles to identify wall-jumps, water, ice, pits, and camera areas — the BVH collider and glTF importer must preserve material names faithfully.
- **`rweval.cpp` watermark:** Force `rwNoEvalCameraEndUpdate` unconditionally in Phase 1 until RenderWare is fully replaced in Phase 3.
- **Cross-architecture float determinism (x64 <-> ARM64):** Disable FMA contraction (`-ffp-contract=off`) and fast-math inside simulation code; keep `Math::` trig/sqrt deterministic across MSVC/GCC/Clang/NDK and Luau.
- **`.2d` Maestro animations (`Rt2dAnim`):** Complex hierarchical scene timelines driving menus and HUDs — Phase 3's `UiTimeline.cpp` currently only extracts ASCII string labels and **must be upgraded in Phase 6 (Slice B)** to full `Rt2dMaestro` / `Rt2dAnim` binary parsing (scenes, sprites, brushes, text, keyframes, button triggers) with widescreen anchor tests.
- **`IsoCabExtractor.cpp` CAB format (Phase 6 Day 1 audit):** Currently targets Microsoft `MSCF` CAB archives; verify whether the real 3-CD retail USA ISOs use InstallShield `ISc(` CABs instead and support the real format during the Day 1 extraction audit.
- **Static 2004 pools & 16-char names:** Replace `MotionManager`, `ModelManager`, `TextureManager`, `EnemyParameter`, `MapClumpModelMan`, and `DataLoader` fixed arrays early so mods and Level Builder props never hit crashes.
- **Tracked legacy `.lpac`:** Existing repo file `data/Common/Touch/Touch.lpac` is already tracked by Git; adding `*.lpac` to `.gitignore` guards new untracked drops without disturbing existing tracked history.
- **Note on `CMakeLists.txt`:** Currently restricts builds to `WIN32 AND MSVC` or `EMSCRIPTEN`, uses C++11, and links 32-bit `rwsdk37`/`cri` libs — Phase 1/2 modernizes CMake cleanly for 64-bit C++20, Linux, and Android NDK.
