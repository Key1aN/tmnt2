#include "Launcher/LauncherApp.hpp"

#include "Core/SemVer.hpp"
#include "Modkit/ModkitExporter.hpp"

#include <imgui.h>
#include <nlohmann/json.hpp>

#include <cstdio>
#include <cstring>
#include <fstream>

namespace opennexus {

namespace {

void CopyToBuf(char* buf, std::size_t bufSize, const std::string& str) {
    if (bufSize == 0) return;
    std::size_t n = std::min(str.size(), bufSize - 1);
    std::memcpy(buf, str.data(), n);
    buf[n] = '\0';
}

const char* SourceKindLabel(ModSourceKind k) {
    switch (k) {
    case ModSourceKind::LooseFolder: return "Folder";
    case ModSourceKind::OnxBundle:   return ".onx Bundle";
    case ModSourceKind::ZipBundle:   return ".zip Bundle";
    case ModSourceKind::CoreModule:  return "Core Module";
    }
    return "Unknown";
}

const char* ModStatusLabel(ModStatus s) {
    switch (s) {
    case ModStatus::Ok:                     return "Ready";
    case ModStatus::ApiIncompatible:        return "API Incompatible";
    case ModStatus::MissingDependency:      return "Missing Dependency";
    case ModStatus::IncompatibleDependency: return "Incompatible Dependency";
    case ModStatus::Conflict:               return "Conflict";
    case ModStatus::SupersededByEngine:     return "Superseded by Engine";
    }
    return "Unknown";
}

} // namespace

LauncherApp::LauncherApp(
    const std::filesystem::path& exeDir,
    const std::optional<std::filesystem::path>& overrideRoot)
    : m_exeDir(exeDir)
    , m_paths(StoragePaths::Resolve(exeDir, overrideRoot)) {}

LauncherApp::~LauncherApp() {
    if (m_extractThread.joinable()) {
        m_extractThread.join();
    }
}

void LauncherApp::Initialize() {
    std::string err;
    m_paths.EnsureDirectories(err);
    m_saveMgr = std::make_unique<SaveProfileManager>(m_paths.savesDir);
    LoadLauncherConfig();
    RefreshState();

    m_setupChoosePortable = m_paths.isPortable ? 1 : 0;
    m_showSetupWizard = !m_baseValid;

    if (auto detected = SaveProfileManager::AutoDetectLegacySave({m_exeDir, m_paths.root, std::filesystem::current_path()})) {
        CopyToBuf(m_legacySaveBuf, sizeof(m_legacySaveBuf), detected->string());
    }
}

void LauncherApp::ApplyNeutralTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.FrameRounding = 3.0f;
    style.ChildRounding = 3.0f;
    style.TabRounding = 3.0f;
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 6.0f);

    // Clean, minimal neutral slate palette (zero custom artwork/slop).
    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg]         = ImVec4(0.11f, 0.12f, 0.13f, 1.00f);
    c[ImGuiCol_ChildBg]          = ImVec4(0.14f, 0.15f, 0.16f, 1.00f);
    c[ImGuiCol_FrameBg]          = ImVec4(0.18f, 0.19f, 0.21f, 1.00f);
    c[ImGuiCol_FrameBgHovered]   = ImVec4(0.24f, 0.25f, 0.28f, 1.00f);
    c[ImGuiCol_Button]           = ImVec4(0.22f, 0.24f, 0.27f, 1.00f);
    c[ImGuiCol_ButtonHovered]    = ImVec4(0.29f, 0.32f, 0.36f, 1.00f);
    c[ImGuiCol_ButtonActive]     = ImVec4(0.34f, 0.38f, 0.42f, 1.00f);
    c[ImGuiCol_Tab]              = ImVec4(0.16f, 0.17f, 0.19f, 1.00f);
    c[ImGuiCol_TabHovered]       = ImVec4(0.26f, 0.28f, 0.31f, 1.00f);
    c[ImGuiCol_TabActive]        = ImVec4(0.23f, 0.26f, 0.30f, 1.00f);
    c[ImGuiCol_Border]           = ImVec4(0.26f, 0.28f, 0.30f, 1.00f);
    c[ImGuiCol_Text]             = ImVec4(0.92f, 0.93f, 0.94f, 1.00f);
    c[ImGuiCol_TextDisabled]     = ImVec4(0.56f, 0.58f, 0.62f, 1.00f);
}

void LauncherApp::LoadLauncherConfig() {
    m_gfxOpts.LoadFromFile(m_paths.configDir / "graphics.json");
    const auto cfgPath = m_paths.configDir / "launcher.json";
    std::ifstream ifs(cfgPath, std::ios::binary);
    if (!ifs.is_open()) return;
    try {
        nlohmann::json j;
        ifs >> j;
        m_config.graphicsApi = j.value("graphics_api", m_config.graphicsApi);
        m_config.width = j.value("width", m_config.width);
        m_config.height = j.value("height", m_config.height);
        m_config.borderless = j.value("borderless", m_config.borderless);
        m_config.vsync = j.value("vsync", m_config.vsync);
        m_config.safeMode = j.value("safe_mode", m_config.safeMode);
        m_config.activeProfile = j.value("active_profile", m_config.activeProfile);
        m_config.engineExecutable = j.value("engine_executable", m_config.engineExecutable);
    } catch (...) {
    }
}

void LauncherApp::SaveLauncherConfig() const {
    m_gfxOpts.SaveToFile(m_paths.configDir / "graphics.json");
    std::error_code ec;
    std::filesystem::create_directories(m_paths.configDir, ec);
    const auto cfgPath = m_paths.configDir / "launcher.json";
    nlohmann::ordered_json j = {
        {"schema_version", 1},
        {"graphics_api", m_config.graphicsApi},
        {"width", m_config.width},
        {"height", m_config.height},
        {"borderless", m_config.borderless},
        {"vsync", m_config.vsync},
        {"safe_mode", m_config.safeMode},
        {"active_profile", m_config.activeProfile},
        {"engine_executable", m_config.engineExecutable}
    };
    std::ofstream ofs(cfgPath, std::ios::binary | std::ios::trunc);
    if (ofs.is_open()) ofs << j.dump(2) << "\n";
}

void LauncherApp::RefreshState() {
    std::error_code ec;
    m_baseValid = std::filesystem::exists(m_paths.baseDir / "manifest.json", ec);

    m_modRegistry.LoadConfig(m_paths.configDir / "mods.json");
    m_modRegistry.Scan(m_paths.modsDir, m_paths.coreModulesDir, kEngineApiVersion, kEngineVersion);

    if (m_baseValid) {
        VirtualFileSystem vfs;
        std::string vfsErr;
        m_modRegistry.BuildVfs(m_paths.baseDir, vfs, m_vfsConflicts, vfsErr);
    } else {
        m_vfsConflicts.clear();
    }
}

void LauncherApp::StartExtractionAsync() {
    if (m_extractRunning.load()) return;
    if (m_extractThread.joinable()) m_extractThread.join();

    m_extractRunning = true;
    m_extractDone = false;
    m_extractProgress = 0.0f;

    const int srcType = m_setupSourceType;
    const std::string usaFolder = m_usaFolderBuf;
    const std::string iso1 = m_iso1Buf;
    const std::string iso2 = m_iso2Buf;
    const std::string iso3 = m_iso3Buf;
    const std::string zip = m_zipBuf;
    const auto baseDir = m_paths.baseDir;
    const auto modkitDir = m_paths.modkitDir;

    m_extractThread = std::thread([=, this]() {
        auto progress = [this](std::size_t cur, std::size_t total, const std::string& label) {
            if (total > 0) m_extractProgress = static_cast<float>(cur) / static_cast<float>(total);
            std::lock_guard<std::mutex> lock(m_extractMutex);
            m_extractLabel = label;
        };

        InstallResult res;
        if (srcType == 0) {
            res = RetailUsaInstaller::InstallFromFolder(usaFolder, baseDir, modkitDir, {}, progress);
        } else if (srcType == 1) {
            res = RetailUsaInstaller::InstallFromIsos(iso1, iso2, iso3, baseDir, modkitDir, {}, progress);
        } else {
            res = RetailUsaInstaller::InstallFromZip(zip, baseDir, modkitDir, {}, progress);
        }

        {
            std::lock_guard<std::mutex> lock(m_extractMutex);
            m_extractResult = std::move(res);
        }
        m_extractRunning = false;
        m_extractDone = true;
    });
}

void LauncherApp::Render() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    constexpr ImGuiWindowFlags kRootFlags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;

    ImGui::Begin("OpenNexus Launcher", nullptr, kRootFlags);

    // Header
    ImGui::Text("OpenNexus Launcher");
    ImGui::SameLine();
    ImGui::TextDisabled("|  v%s  |  Mod API %s  |  %s Mode",
                        kEngineVersion, kEngineApiVersion,
                        m_paths.isPortable ? "Portable" : "Standard");
    ImGui::Separator();

    if (m_extractDone.exchange(false)) {
        std::lock_guard<std::mutex> lock(m_extractMutex);
        if (m_extractResult.ok) {
            m_statusMessage = "Extraction complete (" + std::to_string(m_extractResult.manifestFileCount) +
                              " files verified, TMNT.DAT SHA-256 matched).";
            RefreshState();
            m_setupStep = 2;
        } else {
            m_statusMessage = "Extraction failed: " + m_extractResult.error;
        }
    }

    if (m_showSetupWizard) {
        RenderSetupWizard();
    } else {
        RenderMainHub();
    }

    if (!m_statusMessage.empty()) {
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_statusMessage.c_str());
    }

    ImGui::End();
}

void LauncherApp::RenderSetupWizard() {
    ImGui::Spacing();
    ImGui::Text("First-Run Setup Wizard  (Step %d of 3)", m_setupStep + 1);
    ImGui::TextDisabled("Zero retail assets are bundled. Supply your own legally owned USA PC copy.");
    ImGui::Separator();

    if (m_setupStep == 0) {
        ImGui::Text("Step 1 — Install Mode");
        ImGui::Spacing();
        ImGui::RadioButton("Standard Install (OS user data directory — survives app updates)", &m_setupChoosePortable, 0);
        ImGui::TextDisabled("  Path: %s", m_paths.root.string().c_str());
        ImGui::Spacing();
        ImGui::RadioButton("Portable Install (self-contained folder — creates portable.txt)", &m_setupChoosePortable, 1);
        ImGui::TextDisabled("  Path: %s", m_exeDir.string().c_str());
        ImGui::Spacing();
        if (ImGui::Button("Continue")) {
            std::string err;
            if (m_setupChoosePortable) {
                StoragePaths::CreatePortableMarker(m_exeDir, err);
                m_paths = StoragePaths::Resolve(m_exeDir);
                m_paths.EnsureDirectories(err);
                m_saveMgr = std::make_unique<SaveProfileManager>(m_paths.savesDir);
            }
            m_setupStep = 1;
        }
        if (m_baseValid) {
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) m_showSetupWizard = false;
        }
    } else if (m_setupStep == 1) {
        ImGui::Text("Step 2 — Retail PC USA Source");
        ImGui::RadioButton("Installed PC USA Folder", &m_setupSourceType, 0);
        ImGui::SameLine();
        ImGui::RadioButton("3-Disc PC ISO Set (CD1/CD2/CD3)", &m_setupSourceType, 1);
        ImGui::SameLine();
        ImGui::RadioButton("PC ZIP Archive", &m_setupSourceType, 2);
        ImGui::Spacing();

        if (m_setupSourceType == 0) {
            ImGui::InputText("USA Folder", m_usaFolderBuf, sizeof(m_usaFolderBuf));
        } else if (m_setupSourceType == 1) {
            ImGui::InputText("Disk 1 ISO", m_iso1Buf, sizeof(m_iso1Buf));
            ImGui::InputText("Disk 2 ISO", m_iso2Buf, sizeof(m_iso2Buf));
            ImGui::InputText("Disk 3 ISO", m_iso3Buf, sizeof(m_iso3Buf));
        } else {
            ImGui::InputText("PC ZIP File", m_zipBuf, sizeof(m_zipBuf));
        }

        ImGui::Spacing();
        if (m_extractRunning.load()) {
            ImGui::ProgressBar(m_extractProgress.load(), ImVec2(-1.0f, 0.0f));
            std::lock_guard<std::mutex> lock(m_extractMutex);
            ImGui::TextDisabled("%s", m_extractLabel.c_str());
        } else {
            if (ImGui::Button("Extract & Verify base/")) {
                StartExtractionAsync();
            }
            ImGui::SameLine();
            if (ImGui::Button("Back")) m_setupStep = 0;
            if (m_baseValid) {
                ImGui::SameLine();
                if (ImGui::Button("Skip to Step 3")) m_setupStep = 2;
            }
        }
    } else {
        ImGui::Text("Step 3 — Legacy tmntsave.dat Import (Optional)");
        ImGui::TextDisabled("Custom legacy difficulties (3/4/5) are automatically normalized to vanilla Hard (2).");
        ImGui::InputText("tmntsave.dat Path", m_legacySaveBuf, sizeof(m_legacySaveBuf));
        if (ImGui::Button("Import into Vanilla Profile")) {
            ModernSaveData imported;
            std::string err;
            if (m_saveMgr->ImportLegacySaveIntoProfile(m_legacySaveBuf, "vanilla", imported, err)) {
                m_statusMessage = "Imported tmntsave.dat into Vanilla profile (difficulty=" +
                                  std::to_string(imported.payload.option.play.difficulty) + ").";
            } else {
                m_statusMessage = "Import failed: " + err;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Finish Setup")) {
            m_showSetupWizard = false;
            RefreshState();
        }
    }
}

void LauncherApp::RenderMainHub() {
    if (ImGui::BeginTabBar("MainTabs")) {
        if (ImGui::BeginTabItem("Play / Home")) {
            RenderHomeTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Installed Mods")) {
            RenderInstalledModsTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Browse Mods")) {
            RenderBrowseModsPlaceholderTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Saves & Profiles")) {
            RenderSavesTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Base Data & Repair")) {
            RenderBaseDataTab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

void LauncherApp::RenderHomeTab() {
    ImGui::Spacing();

    // Neutral banner placeholder (zero AI-generated artwork)
    ImGui::BeginChild("HeroPlaceholder", ImVec2(0, 74), true);
    ImGui::Text("OpenNexus — Pure Vanilla 2004 Baseline + Modern Modding Platform");
    ImGui::TextDisabled("Artwork slot: place user-supplied branding in D:\\OpenNexus\\OpenNexus-Private\\artwork\\");
    ImGui::TextDisabled("Data root: %s", m_paths.root.string().c_str());
    ImGui::EndChild();

    ImGui::Spacing();

    // Two-column layout: Launch & Pre-Config | Make a Mod (with AI) Placeholder
    ImGui::BeginChild("LaunchColumn", ImVec2(ImGui::GetContentRegionAvail().x * 0.56f, 260), true);
    ImGui::Text("Launch & Pre-Configuration");
    ImGui::Separator();

    const char* presets[] = {
        "Classic 2004", "Vanilla+ Crisp", "Modern Remastered [GTX 1060]", "Ultra", "Mobile / Battery Saver"
    };
    int presetIdx = static_cast<int>(m_gfxOpts.preset);
    if (ImGui::Combo("Graphics Preset", &presetIdx, presets, 5)) {
        m_gfxOpts.ApplyPreset(static_cast<GraphicsPreset>(presetIdx));
        SaveLauncherConfig();
    }

    const char* apis[] = {"Auto", "Vulkan", "OpenGL"};
    int apiIdx = static_cast<int>(m_gfxOpts.api);
    if (ImGui::Combo("Graphics API", &apiIdx, apis, 3)) {
        m_gfxOpts.api = static_cast<GraphicsApiPreference>(apiIdx);
        m_config.graphicsApi = apis[apiIdx];
        SaveLauncherConfig();
    }

    const char* uiAligns[] = {"Center 4:3 Safe", "Widescreen Edge"};
    int uiIdx = static_cast<int>(m_gfxOpts.uiAlignment);
    if (ImGui::Combo("UI Alignment", &uiIdx, uiAligns, 2)) {
        m_gfxOpts.uiAlignment = static_cast<UiAlignment>(uiIdx);
        SaveLauncherConfig();
    }

    const char* profiles[] = {"vanilla", "modded", "sandbox"};
    int profIdx = 0;
    for (int i = 0; i < 3; ++i) if (m_config.activeProfile == profiles[i]) profIdx = i;
    if (ImGui::Combo("Save Profile", &profIdx, profiles, 3)) {
        m_config.activeProfile = profiles[profIdx];
        SaveLauncherConfig();
    }

    if (ImGui::Checkbox("Borderless Fullscreen", &m_gfxOpts.borderless)) {
        m_config.borderless = m_gfxOpts.borderless;
        SaveLauncherConfig();
    }
    ImGui::SameLine();
    if (ImGui::Checkbox("VSync", &m_gfxOpts.vsync)) {
        m_config.vsync = m_gfxOpts.vsync;
        SaveLauncherConfig();
    }
    if (ImGui::Checkbox("Safe Mode (disable all mods on launch)", &m_config.safeMode)) SaveLauncherConfig();

    if (ImGui::CollapsingHeader("Advanced Graphics")) {
        auto& a = m_gfxOpts.advanced;
        bool dirty = false;
        dirty |= ImGui::SliderInt("Resolution Scale %", &a.resolutionScalePercent, 50, 200);
        dirty |= ImGui::Checkbox("Alpha-to-Coverage AA", &a.alphaToCoverage);
        dirty |= ImGui::SliderInt("Anisotropic Filtering", &a.anisotropicFiltering, 1, 16);
        dirty |= ImGui::SliderFloat("Outline Thickness", &a.outlineThickness, 0.0f, 3.0f, "%.2f");
        dirty |= ImGui::SliderInt("Toon Shadow Bands", &a.toonBands, 2, 6);
        dirty |= ImGui::Checkbox("Soft PCF Shadows", &a.softPcfShadows);
        dirty |= ImGui::Checkbox("Dynamic Point Lights", &a.dynamicPointLights);
        dirty |= ImGui::Checkbox("Fresnel Rim Lighting", &a.fresnelRimLighting);
        dirty |= ImGui::Checkbox("Hemisphere Bounce Light", &a.hemisphereBounceLighting);
        dirty |= ImGui::Checkbox("Volumetric God Rays", &a.volumetricGodRays);
        dirty |= ImGui::Checkbox("Atmospheric Height Fog", &a.atmosphericHeightFog);
        dirty |= ImGui::Checkbox("SSAO", &a.ssao);
        dirty |= ImGui::Checkbox("Bloom", &a.bloom);
        dirty |= ImGui::Checkbox("Emissive Glow", &a.emissiveGlow);
        dirty |= ImGui::Checkbox("Water Reflections", &a.waterReflections);
        dirty |= ImGui::SliderFloat("FOV (Degrees)", &a.fovDegrees, 45.0f, 100.0f, "%.0f");
        if (dirty) SaveLauncherConfig();
    }

    ImGui::Spacing();
    if (ImGui::Button("Play OpenNexus", ImVec2(180, 38))) {
        m_statusMessage = "64-bit OpenNexus engine binary arrives in Phase 2/3. Phase 1 Launcher & Core are ready.";
    }
    ImGui::EndChild();

    ImGui::SameLine();

    // Main-page "Make a Mod (with AI)" / "Connect AI" placeholder card (Section 9.1)
    ImGui::BeginChild("ConnectAiCard", ImVec2(0, 260), true);
    ImGui::Text("Make a Mod (with AI)  /  Connect AI");
    ImGui::Separator();
    ImGui::TextWrapped(
        "Phase 4 will provide the guided \"Connect an AI Assistant\" wizard for "
        "Antigravity, Claude, ChatGPT / Codex, Gemini, Cursor / Windsurf / VS Code, "
        "and any generic MCP client — plus 1-click AI Context Packs and live validation.");
    ImGui::Spacing();
    ImGui::TextDisabled("Local modkit/ path:");
    ImGui::TextWrapped("%s", m_paths.modkitDir.string().c_str());
    ImGui::Spacing();
    if (ImGui::Button("Export / Refresh modkit/")) {
        auto res = ModkitExporter::Export(m_paths.baseDir, m_paths.modkitDir);
        if (res.ok) {
            m_statusMessage = "Exported modkit/: " + std::to_string(res.schemasCopied) + " schemas, " +
                              std::to_string(res.baseFilesIndexed) + " base files indexed.";
        } else {
            m_statusMessage = "modkit export failed: " + res.error;
        }
    }
    ImGui::EndChild();
}

void LauncherApp::RenderInstalledModsTab() {
    ImGui::Spacing();
    ImGui::InputText("Search", m_modSearchBuf, sizeof(m_modSearchBuf));
    ImGui::SameLine();
    const char* aiFilters[] = {"All", "Hide AI-Assisted", "AI-Assisted Only"};
    ImGui::SetNextItemWidth(170.0f);
    ImGui::Combo("AI Filter", &m_aiFilterIdx, aiFilters, 3);
    ImGui::SameLine();
    if (ImGui::Button("Refresh")) RefreshState();

    ImGui::TextDisabled("Supports both loose mods/<id>/ folders and direct-mounted .onx / .zip bundles.");
    ImGui::Separator();

    const auto indices = m_modRegistry.FilterIndices(static_cast<AiFilterMode>(m_aiFilterIdx), m_modSearchBuf);
    ImGui::BeginChild("ModsList", ImVec2(ImGui::GetContentRegionAvail().x * 0.48f, -1), true);
    if (indices.empty()) {
        ImGui::TextDisabled("No mods match the current filter.");
    }
    for (std::size_t idx : indices) {
        auto& e = m_modRegistry.Entries()[idx];
        ImGui::PushID(static_cast<int>(idx));
        bool enabled = e.enabled;
        if (e.status == ModStatus::SupersededByEngine) {
            ImGui::BeginDisabled();
            ImGui::Checkbox("", &enabled);
            ImGui::EndDisabled();
        } else if (ImGui::Checkbox("", &enabled)) {
            e.enabled = enabled;
            m_modRegistry.RecomputeDiagnostics(kEngineApiVersion, kEngineVersion);
            m_modRegistry.SaveConfig(m_paths.configDir / "mods.json");
        }
        ImGui::SameLine();
        std::string label = e.manifest.name + "  [" + SourceKindLabel(e.sourceKind) + "]";
        if (e.manifest.aiAssisted) label += "  [AI-Assisted]";
        if (ImGui::Selectable(label.c_str(), m_selectedModIdx == static_cast<int>(idx))) {
            m_selectedModIdx = static_cast<int>(idx);
        }
        ImGui::PopID();
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("ModDetail", ImVec2(0, -1), true);
    if (m_selectedModIdx >= 0 && static_cast<std::size_t>(m_selectedModIdx) < m_modRegistry.Entries().size()) {
        const auto& e = m_modRegistry.Entries()[m_selectedModIdx];
        ImGui::Text("%s  v%s", e.manifest.name.c_str(), e.manifest.version.c_str());
        ImGui::TextDisabled("ID: %s  |  Author: %s  |  API: %s  |  %s",
                            e.manifest.id.c_str(), e.manifest.author.c_str(),
                            e.manifest.engineApi.c_str(), SourceKindLabel(e.sourceKind));
        ImGui::Text("Status: %s", ModStatusLabel(e.status));
        if (e.manifest.aiAssisted) {
            ImGui::TextColored(ImVec4(0.85f, 0.78f, 0.45f, 1.0f), "Badge: AI-Assisted");
            if (!e.manifest.aiDisclosure.empty()) {
                ImGui::TextWrapped("Disclosure: %s", e.manifest.aiDisclosure.c_str());
            }
        }
        ImGui::Separator();
        if (!e.manifest.summary.empty()) ImGui::TextWrapped("%s", e.manifest.summary.c_str());
        if (!e.manifest.description.empty()) ImGui::TextWrapped("%s", e.manifest.description.c_str());
        if (!e.manifest.screenshots.empty()) {
            ImGui::Spacing();
            ImGui::TextDisabled("Author-supplied screenshots: %zu", e.manifest.screenshots.size());
        }
        if (!e.diagnostics.empty()) {
            ImGui::Spacing();
            ImGui::Text("Diagnostics:");
            for (const auto& d : e.diagnostics) ImGui::BulletText("%s", d.c_str());
        }
        ImGui::Spacing();
        if (ImGui::Button("Move Up")) {
            if (m_modRegistry.MovePriorityUp(static_cast<std::size_t>(m_selectedModIdx))) {
                --m_selectedModIdx;
                m_modRegistry.SaveConfig(m_paths.configDir / "mods.json");
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Move Down")) {
            if (m_modRegistry.MovePriorityDown(static_cast<std::size_t>(m_selectedModIdx))) {
                ++m_selectedModIdx;
                m_modRegistry.SaveConfig(m_paths.configDir / "mods.json");
            }
        }
    } else {
        ImGui::TextDisabled("Select a mod to view its details, badges, and diagnostics.");
    }
    ImGui::EndChild();
}

void LauncherApp::RenderBrowseModsPlaceholderTab() {
    ImGui::Spacing();
    ImGui::Text("Browse Mods  (Phase 4 — Zero-Cost Dusklight-Style Browser)");
    ImGui::Separator();
    ImGui::TextDisabled("No network calls or AI artwork in Phase 1. Placeholder layout:");
    ImGui::Spacing();

    static int dummySource = 0;
    ImGui::RadioButton("Official Curated Catalog (Key1aN/opennexus-catalog)", &dummySource, 0);
    ImGui::SameLine();
    ImGui::RadioButton("GameBanana (Unverified Community)", &dummySource, 1);

    const char* aiFilters[] = {"All", "Hide AI-Assisted", "AI-Assisted Only"};
    ImGui::SetNextItemWidth(170.0f);
    ImGui::Combo("AI-Assisted Filter", &m_aiFilterIdx, aiFilters, 3);
    ImGui::Spacing();

    ImGui::BeginChild("BrowserPreview", ImVec2(0, -1), true);
    ImGui::Text("Planned Phase 4 Capabilities:");
    ImGui::BulletText("GitHub Pages catalog.json ($0 hosting) with PR CI (opennexus-check + copyright blocklist + SHA-256)");
    ImGui::BulletText("Optional GameBanana public API tab & custom community catalog URLs");
    ImGui::BulletText("Rich mod cards: icon, banner, screenshots[], changelog, dependencies & AI-Assisted badge");
    ImGui::BulletText("Direct .onx / .zip installs without unpacking + desktop opennexus:// 1-Click Install URI handler");
    ImGui::BulletText("Offline thumbnail/catalog cache and Android >50 MB download warning");
    ImGui::EndChild();
}

void LauncherApp::RenderSavesTab() {
    ImGui::Spacing();
    ImGui::Text("Save Profiles (Vanilla / Modded / All-Unlocked Sandbox)");
    ImGui::Separator();

    const auto profiles = m_saveMgr->ListProfiles();
    for (const auto& p : profiles) {
        ImGui::BeginChild(p.id.c_str(), ImVec2(0, 72), true);
        ImGui::Text("%s%s", p.displayName.c_str(), (m_config.activeProfile == p.id) ? "  [ACTIVE]" : "");
        if (p.exists) {
            ImGui::TextDisabled("Difficulty: %d (vanilla)  |  Secrets: %d  |  Antiques: %d  |  DB: %d",
                                p.difficulty, p.summary.secretsUnlocked,
                                p.summary.antiquesCollected, p.summary.databaseEntries);
            if (p.normalizedFromLegacyDifficulty.has_value()) {
                ImGui::TextDisabled("Normalized from legacy custom difficulty: %d -> 2 (Hard)",
                                    *p.normalizedFromLegacyDifficulty);
            }
        } else {
            ImGui::TextDisabled("No save.json yet.");
        }
        ImGui::SameLine(ImGui::GetWindowWidth() - 180.0f);
        if (p.id == "sandbox" && ImGui::Button(("Generate##" + p.id).c_str())) {
            std::string err;
            m_saveMgr->CreateSandboxProfile(err);
            m_statusMessage = err.empty() ? "Created All-Unlocked Sandbox save." : err;
        }
        ImGui::EndChild();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Text("One-Way Legacy tmntsave.dat Importer");
    ImGui::InputText("Legacy Save Path", m_legacySaveBuf, sizeof(m_legacySaveBuf));
    if (ImGui::Button("Import into Vanilla")) {
        ModernSaveData imported;
        std::string err;
        if (m_saveMgr->ImportLegacySaveIntoProfile(m_legacySaveBuf, "vanilla", imported, err)) {
            m_statusMessage = "Imported tmntsave.dat into Vanilla profile.";
        } else {
            m_statusMessage = "Import failed: " + err;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Import into Modded")) {
        ModernSaveData imported;
        std::string err;
        if (m_saveMgr->ImportLegacySaveIntoProfile(m_legacySaveBuf, "modded", imported, err)) {
            m_statusMessage = "Imported tmntsave.dat into Modded profile.";
        } else {
            m_statusMessage = "Import failed: " + err;
        }
    }
}

void LauncherApp::RenderBaseDataTab() {
    ImGui::Spacing();
    ImGui::Text("Base Data & Integrity Verification");
    ImGui::Separator();
    ImGui::Text("Base Directory: %s", m_paths.baseDir.string().c_str());
    ImGui::Text("Manifest Present: %s", m_baseValid ? "Yes" : "No");
    ImGui::Spacing();

    if (ImGui::Button("Verify Base Files")) {
        auto vr = RetailUsaInstaller::VerifyBase(m_paths.baseDir);
        if (vr.ok) {
            m_verifySummary = "OK: verified " + std::to_string(vr.filesChecked) + " files (0 missing, 0 mismatched).";
        } else if (!vr.error.empty()) {
            m_verifySummary = "Error: " + vr.error;
        } else {
            m_verifySummary = "Failed: " + std::to_string(vr.missingFiles.size()) + " missing, " +
                              std::to_string(vr.mismatchedFiles.size()) + " mismatched.";
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Re-run First-Run Setup")) {
        m_setupStep = 0;
        m_showSetupWizard = true;
    }

    if (!m_verifySummary.empty()) {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", m_verifySummary.c_str());
    }
}

bool LauncherApp::SmokeTestCheck() const {
    return !m_paths.root.empty() && m_saveMgr != nullptr;
}

} // namespace opennexus
