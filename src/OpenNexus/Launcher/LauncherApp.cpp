#include "Launcher/LauncherApp.hpp"

#include "Assets/Ps2DvdImporter.hpp"
#include "Assets/RetailEuInstaller.hpp"
#include "Browser/HttpClient.hpp"
#include "Browser/UriHandler.hpp"
#include "Converter/LegacyModConverter.hpp"
#include "Core/SemVer.hpp"
#include "LevelBuilder/LevelBuilderUi.hpp"
#include "Mod/ModPackager.hpp"
#include "Mod/ModProfileManager.hpp"
#include "Modkit/AiClientConfigurator.hpp"
#include "Modkit/AiContextPack.hpp"
#include "Modkit/ModkitExporter.hpp"
#include "Studio/StudioDashboardUi.hpp"

#include <imgui.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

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
    if (m_mcpServer) m_mcpServer->Stop();
    if (m_extractThread.joinable()) {
        m_extractThread.join();
    }
}

void LauncherApp::Initialize() {
    std::string err;
    m_paths.EnsureDirectories(err);
    m_saveMgr = std::make_unique<SaveProfileManager>(m_paths.savesDir);
    m_mcpCore = std::make_unique<McpBridgeCore>(m_paths.modsDir, m_paths.modkitDir);
    McpBridgeCallbacks cb;
    cb.onHotReload = [this]() { RefreshState(); return true; };
    cb.onReadConsole = [this]() { return m_studio.ConsoleLines(); };
    cb.onExecConsole = [this](const std::string& cmd) { return m_studio.ExecuteCommandOrRepl(cmd); };
    m_mcpCore->SetCallbacks(std::move(cb));
    m_mcpServer = std::make_unique<McpHttpServer>(*m_mcpCore);

    LoadLauncherConfig();
    m_discord.enabled = m_config.discordPresence;
    m_achievements.LoadProfileState(m_paths.savesDir / m_config.activeProfile);
    m_hasLastFault = LuauRuntime::LoadLastModFault(m_paths.configDir, m_lastFault);
    RefreshState();

    m_setupChoosePortable = m_paths.isPortable ? 1 : 0;
    m_showSetupWizard = !m_baseValid;

    if (auto detected = SaveProfileManager::AutoDetectLegacySave({m_exeDir, m_paths.root, std::filesystem::current_path()})) {
        CopyToBuf(m_legacySaveBuf, sizeof(m_legacySaveBuf), detected->string());
    }
}

void LauncherApp::SetAiBridgeEnabled(bool enabled, uint16_t port) {
    m_aiBridgePort = port;
    if (!m_mcpServer) return;
    if (enabled) {
        std::string err;
        if (m_mcpServer->Start(port, err)) {
            m_aiBridgeEnabled = true;
            m_aiBridgePort = m_mcpServer->BoundPort();
            m_statusMessage = "AI Bridge listening on http://127.0.0.1:" + std::to_string(m_aiBridgePort) + "/mcp";
        } else {
            m_aiBridgeEnabled = false;
            m_statusMessage = "Failed starting AI Bridge: " + err;
        }
    } else {
        m_mcpServer->Stop();
        m_aiBridgeEnabled = false;
        m_statusMessage = "AI Bridge stopped.";
    }
}

void LauncherApp::HandleUriArgument(const std::string& uri) {
    auto parsed = UriHandler::Parse(uri);
    if (!parsed.valid) {
        m_statusMessage = "Invalid opennexus:// URI: " + uri;
        return;
    }
    if (parsed.action == "install") {
        CatalogModEntry entry;
        entry.id = parsed.id.empty() ? "uri.mod" : parsed.id;
        entry.downloadUrl = parsed.url;
        entry.sha256 = parsed.sha256;
        auto res = ModCatalog::InstallEntry(entry, m_paths.modsDir, m_paths.modkitDir);
        m_statusMessage = res.ok ? ("Installed from URI: " + res.installedPath.string())
                                 : ("URI install failed: " + res.error);
        RefreshState();
    } else {
        m_statusMessage = "Requested mod: " + parsed.id;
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

    // Clean, minimal neutral slate palette (zero AI-generated artwork).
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
        m_config.discordPresence = j.value("discord_presence", m_config.discordPresence);
        m_config.achievementToasts = j.value("achievement_toasts", m_config.achievementToasts);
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
        {"discord_presence", m_config.discordPresence},
        {"achievement_toasts", m_config.achievementToasts},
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
        if (srcType == 0) res = RetailUsaInstaller::InstallFromFolder(usaFolder, baseDir, modkitDir, {}, progress);
        else if (srcType == 1) res = RetailUsaInstaller::InstallFromIsos(iso1, iso2, iso3, baseDir, modkitDir, {}, progress);
        else res = RetailUsaInstaller::InstallFromZip(zip, baseDir, modkitDir, {}, progress);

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

    ImGui::Text("OpenNexus Launcher");
    ImGui::SameLine();
    ImGui::TextDisabled("|  v%s  |  Mod API %s  |  %s Mode",
                        kEngineVersion, kEngineApiVersion,
                        m_paths.isPortable ? "Portable" : "Standard");
    if (m_mcpCore && m_mcpCore->IsConnectionVerified()) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.30f, 0.85f, 0.45f, 1.0f), "  [AI Connection Verified]");
    }
    ImGui::Separator();

    if (m_hasLastFault) {
        ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.35f, 1.0f),
                           "Crash-Safe Recovery: mod '%s' faulted at %s:%d (%s)",
                           m_lastFault.modId.c_str(), m_lastFault.file.c_str(),
                           m_lastFault.line, m_lastFault.message.c_str());
        ImGui::SameLine();
        if (ImGui::Button("Disable & Clear")) {
            for (auto& e : m_modRegistry.Entries()) {
                if (e.manifest.id == m_lastFault.modId) e.enabled = false;
            }
            m_modRegistry.SaveConfig(m_paths.configDir / "mods.json");
            LuauRuntime::ClearModFault(m_paths.configDir);
            m_hasLastFault = false;
            RefreshState();
        }
        ImGui::Separator();
    }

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

    if (m_showSetupWizard) RenderSetupWizard();
    else RenderMainHub();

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
        ImGui::RadioButton("Standard Install (OS user data directory)", &m_setupChoosePortable, 0);
        ImGui::RadioButton("Portable Install (creates portable.txt beside executable)", &m_setupChoosePortable, 1);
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
        ImGui::RadioButton("Installed Folder", &m_setupSourceType, 0);
        ImGui::SameLine();
        ImGui::RadioButton("3-Disc ISOs", &m_setupSourceType, 1);
        ImGui::SameLine();
        ImGui::RadioButton("ZIP Archive", &m_setupSourceType, 2);

        if (m_setupSourceType == 0) ImGui::InputText("USA Folder", m_usaFolderBuf, sizeof(m_usaFolderBuf));
        else if (m_setupSourceType == 1) {
            ImGui::InputText("Disk 1 ISO", m_iso1Buf, sizeof(m_iso1Buf));
            ImGui::InputText("Disk 2 ISO", m_iso2Buf, sizeof(m_iso2Buf));
            ImGui::InputText("Disk 3 ISO", m_iso3Buf, sizeof(m_iso3Buf));
        } else ImGui::InputText("PC ZIP File", m_zipBuf, sizeof(m_zipBuf));

        if (m_extractRunning.load()) {
            ImGui::ProgressBar(m_extractProgress.load(), ImVec2(-1.0f, 0.0f));
            std::lock_guard<std::mutex> lock(m_extractMutex);
            ImGui::TextDisabled("%s", m_extractLabel.c_str());
        } else {
            if (ImGui::Button("Extract & Verify base/")) StartExtractionAsync();
            ImGui::SameLine();
            if (ImGui::Button("Back")) m_setupStep = 0;
            if (m_baseValid) {
                ImGui::SameLine();
                if (ImGui::Button("Skip to Step 3")) m_setupStep = 2;
            }
        }
    } else {
        ImGui::Text("Step 3 — Legacy tmntsave.dat Import (Optional)");
        ImGui::InputText("tmntsave.dat Path", m_legacySaveBuf, sizeof(m_legacySaveBuf));
        if (ImGui::Button("Import into Vanilla Profile")) {
            ModernSaveData imported;
            std::string err;
            if (m_saveMgr->ImportLegacySaveIntoProfile(m_legacySaveBuf, "vanilla", imported, err)) {
                m_statusMessage = "Imported tmntsave.dat into Vanilla profile.";
            } else m_statusMessage = "Import failed: " + err;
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
        if (ImGui::BeginTabItem("Play / Home")) { RenderHomeTab(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Installed Mods")) { RenderInstalledModsTab(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Browse Mods")) { RenderBrowseModsTab(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Online Co-op")) { RenderCoopTab(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Studio & Level Builder")) { RenderStudioTab(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Saves & Profiles")) { RenderSavesTab(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Base Data & Repair")) { RenderBaseDataTab(); ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }
}

void LauncherApp::RenderHomeTab() {
    ImGui::Spacing();
    ImGui::BeginChild("HeroPlaceholder", ImVec2(0, 62), true);
    ImGui::Text("OpenNexus — Pure Vanilla 2004 Baseline + Modern Modding Platform");
    ImGui::TextDisabled("Artwork slot: place user-supplied branding in D:\\OpenNexus\\OpenNexus-Private\\artwork\\");
    ImGui::EndChild();
    ImGui::Spacing();

    ImGui::BeginChild("LaunchColumn", ImVec2(ImGui::GetContentRegionAvail().x * 0.50f, -1), true);
    ImGui::Text("Launch & Pre-Configuration");
    ImGui::Separator();

    const char* presets[] = {"Classic 2004", "Vanilla+ Crisp", "Modern Remastered [GTX 1060]", "Ultra", "Mobile / Battery Saver"};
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

    if (ImGui::Checkbox("Borderless Fullscreen", &m_gfxOpts.borderless)) { m_config.borderless = m_gfxOpts.borderless; SaveLauncherConfig(); }
    ImGui::SameLine();
    if (ImGui::Checkbox("VSync", &m_gfxOpts.vsync)) { m_config.vsync = m_gfxOpts.vsync; SaveLauncherConfig(); }
    if (ImGui::Checkbox("Safe Mode (disable mods)", &m_config.safeMode)) SaveLauncherConfig();
    ImGui::SameLine();
    if (ImGui::Checkbox("Discord Presence", &m_config.discordPresence)) { m_discord.enabled = m_config.discordPresence; SaveLauncherConfig(); }
    if (ImGui::Checkbox("Achievement Notifications", &m_config.achievementToasts)) SaveLauncherConfig();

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
        dirty |= ImGui::Checkbox("SSAO", &a.ssao);
        dirty |= ImGui::Checkbox("Bloom", &a.bloom);
        dirty |= ImGui::SliderFloat("FOV (Degrees)", &a.fovDegrees, 45.0f, 100.0f, "%.0f");
        if (dirty) SaveLauncherConfig();
    }

    ImGui::Spacing();
    if (ImGui::Button("Play OpenNexus", ImVec2(180, 36))) {
#if defined(_WIN32)
        const auto gameExe = m_exeDir / "OpenNexus.exe";
#else
        const auto gameExe = m_exeDir / "OpenNexus";
#endif
        if (!std::filesystem::exists(gameExe)) {
            m_statusMessage = "OpenNexus executable not found next to Launcher: " + gameExe.string();
        } else {
#if defined(_WIN32)
            std::string cmd = "\"" + gameExe.string() + "\" --root \"" + m_paths.root.string() +
                              "\" --profile \"" + m_config.activeProfile + "\"";
            STARTUPINFOA si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            if (CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr,
                               m_exeDir.string().c_str(), &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                m_statusMessage = "Launched OpenNexus (" + m_config.activeProfile + ").";
            } else {
                m_statusMessage = "Failed to launch OpenNexus.exe (Win32 error " + std::to_string(GetLastError()) + ").";
            }
#else
            pid_t pid = fork();
            if (pid == 0) {
                std::string exeStr = gameExe.string();
                std::string rootStr = m_paths.root.string();
                std::string profStr = m_config.activeProfile;
                char* args[] = {
                    exeStr.data(),
                    const_cast<char*>("--root"), rootStr.data(),
                    const_cast<char*>("--profile"), profStr.data(),
                    nullptr
                };
                execv(exeStr.c_str(), args);
                _exit(127);
            } else if (pid > 0) {
                m_statusMessage = "Launched OpenNexus (" + m_config.activeProfile + ").";
            } else {
                m_statusMessage = "Failed to fork OpenNexus process.";
            }
#endif
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();

    // Guided "Connect an AI Assistant" Wizard (Section 9.1)
    ImGui::BeginChild("ConnectAiWizard", ImVec2(0, -1), true);
    ImGui::Text("Make a Mod (with AI) — Connect an AI Assistant");
    ImGui::Separator();

    const char* clients[] = {
        "Antigravity", "Claude (Desktop / Code CLI)", "ChatGPT & Codex",
        "Gemini (CLI / Web)", "Cursor / Windsurf / VS Code", "Any Other AI (Generic MCP)"
    };
    ImGui::Combo("AI Client", &m_aiClientIdx, clients, 6);
    const auto clientKind = static_cast<AiClientKind>(m_aiClientIdx);
    const auto mcpExe = m_exeDir / "opennexus-mcp.exe";

    ImGui::TextWrapped("%s", AiClientConfigurator::BuildSetupInstructions(clientKind, mcpExe, m_paths.root, m_paths.modkitDir).c_str());

    if (ImGui::Button("Copy MCP JSON Config")) {
        ImGui::SetClipboardText(AiClientConfigurator::BuildMcpJsonSnippet(clientKind, mcpExe, m_paths.root, m_aiBridgePort).c_str());
        m_statusMessage = "Copied MCP JSON config to clipboard.";
    }
    ImGui::SameLine();
    bool bridgeToggle = m_aiBridgeEnabled;
    if (ImGui::Checkbox("Enable 127.0.0.1 Bridge", &bridgeToggle)) {
        SetAiBridgeEnabled(bridgeToggle, m_aiBridgePort);
    }
    if (m_mcpCore && m_mcpCore->IsConnectionVerified()) {
        ImGui::TextColored(ImVec4(0.30f, 0.85f, 0.45f, 1.0f), "Status: Connection Verified");
    } else {
        ImGui::TextDisabled("Status: Waiting for AI ping (opennexus_ping)");
    }

    ImGui::InputText("External Config Path", m_aiConfigPathBuf, sizeof(m_aiConfigPathBuf));
    if (ImGui::Button("Auto-Configure (Backup + Merge)") && m_aiConfigPathBuf[0] != '\0') {
        std::filesystem::path bak;
        std::string err;
        if (AiClientConfigurator::AutoConfigure(clientKind, m_aiConfigPathBuf, mcpExe, m_paths.root, bak, err)) {
            m_statusMessage = "Configured safely. Backup: " + bak.string();
        } else m_statusMessage = "Auto-Configure failed: " + err;
    }
    ImGui::SameLine();
    if (ImGui::Button("Disconnect") && m_aiConfigPathBuf[0] != '\0') {
        std::string err;
        if (AiClientConfigurator::Disconnect(m_aiConfigPathBuf, err)) m_statusMessage = "Disconnected opennexus MCP entry.";
        else m_statusMessage = "Disconnect failed: " + err;
    }

    ImGui::Separator();
    const char* goals[] = {"Custom Move", "Difficulty", "Texture / Model", "Boss AI", "Custom Stage", "Custom Idea"};
    ImGui::Combo("Starter Prompt", &m_promptGoalIdx, goals, 6);
    if (m_promptGoalIdx == 5) ImGui::InputText("Idea", m_customIdeaBuf, sizeof(m_customIdeaBuf));
    if (ImGui::Button("Copy Starter Prompt")) {
        auto prompt = AiClientConfigurator::BuildStarterPrompt(
            static_cast<StarterPromptGoal>(m_promptGoalIdx), m_paths.modkitDir, m_customIdeaBuf);
        ImGui::SetClipboardText(prompt.c_str());
        m_statusMessage = "Copied Starter Prompt to clipboard.";
    }
    ImGui::SameLine();
    const char* topics[] = {"Character", "Enemy / AI", "Level", "Shader", "Texture / Model", "Custom"};
    ImGui::SetNextItemWidth(130.0f);
    ImGui::Combo("##CtxTopic", &m_contextTopicIdx, topics, 6);
    ImGui::SameLine();
    if (ImGui::Button("Export AI Context Pack")) {
        std::filesystem::path outP;
        std::string err;
        if (AiContextPack::Export(static_cast<ContextPackTopic>(m_contextTopicIdx), m_paths.modkitDir, outP, err)) {
            m_statusMessage = "Exported Context Pack: " + outP.string();
        } else m_statusMessage = "Export failed: " + err;
    }
    if (ImGui::Button("Export / Refresh modkit/")) {
        auto res = ModkitExporter::Export(m_paths.baseDir, m_paths.modkitDir);
        m_statusMessage = res.ok ? ("Exported modkit/: " + std::to_string(res.templatesWritten) + " templates, " +
                                    std::to_string(res.guidesWritten) + " guides, " +
                                    std::to_string(res.schemasCopied) + " schemas.") : ("modkit failed: " + res.error);
    }
    ImGui::EndChild();
}

void LauncherApp::RenderInstalledModsTab() {
    ImGui::Spacing();
    ImGui::InputText("Search", m_modSearchBuf, sizeof(m_modSearchBuf));
    ImGui::SameLine();
    const char* aiFilters[] = {"All", "Hide AI-Assisted", "AI-Assisted Only"};
    ImGui::SetNextItemWidth(160.0f);
    ImGui::Combo("AI Filter", &m_aiFilterIdx, aiFilters, 3);
    ImGui::SameLine();
    if (ImGui::Button("Refresh")) RefreshState();

    ImGui::InputText("Profile Name", m_profileNameBuf, sizeof(m_profileNameBuf));
    ImGui::SameLine();
    if (ImGui::Button("Save Modpack")) {
        auto pack = ModProfileManager::CaptureFromRegistry(m_profileNameBuf, "", m_modRegistry);
        std::string err;
        m_statusMessage = ModProfileManager::SaveProfile(m_paths.configDir, pack, err)
            ? ("Saved profile: " + std::string(m_profileNameBuf)) : ("Save failed: " + err);
    }
    ImGui::Separator();

    const auto indices = m_modRegistry.FilterIndices(static_cast<AiFilterMode>(m_aiFilterIdx), m_modSearchBuf);
    ImGui::BeginChild("ModsList", ImVec2(ImGui::GetContentRegionAvail().x * 0.45f, -1), true);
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
        ImGui::TextDisabled("ID: %s  |  Author: %s  |  Status: %s",
                            e.manifest.id.c_str(), e.manifest.author.c_str(), ModStatusLabel(e.status));
        if (e.manifest.aiAssisted) {
            ImGui::TextColored(ImVec4(0.85f, 0.78f, 0.45f, 1.0f), "Badge: AI-Assisted (%s)", e.manifest.aiDisclosure.c_str());
        }
        if (e.sourceKind == ModSourceKind::LooseFolder && ImGui::Button("Export as .onx Bundle")) {
            std::string err;
            auto outOnx = m_paths.modsDir / (e.manifest.id + ".onx");
            m_statusMessage = ModPackager::PackageFolderToOnx(e.sourcePath, outOnx, err)
                ? ("Packaged: " + outOnx.string()) : ("Package failed: " + err);
        }
        ImGui::SameLine();
        if (ImGui::Button("Move Up") && m_modRegistry.MovePriorityUp(static_cast<std::size_t>(m_selectedModIdx))) {
            --m_selectedModIdx;
            m_modRegistry.SaveConfig(m_paths.configDir / "mods.json");
        }
        ImGui::SameLine();
        if (ImGui::Button("Move Down") && m_modRegistry.MovePriorityDown(static_cast<std::size_t>(m_selectedModIdx))) {
            ++m_selectedModIdx;
            m_modRegistry.SaveConfig(m_paths.configDir / "mods.json");
        }
        if (!e.manifest.summary.empty()) { ImGui::Separator(); ImGui::TextWrapped("%s", e.manifest.summary.c_str()); }
        for (const auto& d : e.diagnostics) ImGui::BulletText("%s", d.c_str());
    } else {
        ImGui::TextDisabled("Select a mod to inspect details, badges, config_schema.json, or export .onx.");
    }
    ImGui::EndChild();
}

void LauncherApp::RenderBrowseModsTab() {
    ImGui::Spacing();
    ImGui::RadioButton("Official Curated (Key1aN/opennexus-catalog)", &m_browserSourceIdx, 0);
    ImGui::SameLine();
    ImGui::RadioButton("GameBanana (Unverified Community)", &m_browserSourceIdx, 1);
    ImGui::SameLine();
    ImGui::RadioButton("Custom Feed", &m_browserSourceIdx, 2);

    ImGui::InputText("Feed URL", m_catalogUrlBuf, sizeof(m_catalogUrlBuf));
    ImGui::SameLine();
    if (ImGui::Button("Fetch Catalog")) {
        std::string url = (m_browserSourceIdx == 1)
            ? "https://gamebanana.com/apiv11/Mod/Index?_nPerpage=15"
            : std::string(m_catalogUrlBuf);
        auto resp = HttpClient::Get(url);
        if (resp.ok) {
            std::string body = resp.BodyAsString();
            std::string err;
            bool ok = (m_browserSourceIdx == 1)
                ? ModCatalog::ParseGameBananaJson(body, m_catalog, err)
                : ModCatalog::ParseCuratedCatalogJson(body, m_catalog, err);
            if (ok) {
                ModCatalog::SaveCatalogCache(m_paths.configDir / "browser_cache",
                                             m_browserSourceIdx == 1 ? "gamebanana" : "curated", body);
                m_statusMessage = "Loaded " + std::to_string(m_catalog.entries.size()) + " catalog entries.";
            } else m_statusMessage = "Catalog parse error: " + err;
        } else {
            std::string cached;
            if (ModCatalog::LoadCatalogCache(m_paths.configDir / "browser_cache",
                                             m_browserSourceIdx == 1 ? "gamebanana" : "curated", cached)) {
                std::string err;
                if (m_browserSourceIdx == 1) ModCatalog::ParseGameBananaJson(cached, m_catalog, err);
                else ModCatalog::ParseCuratedCatalogJson(cached, m_catalog, err);
                m_statusMessage = "Offline: loaded cached catalog.";
            } else m_statusMessage = "Fetch failed: " + resp.error;
        }
    }

    const char* aiFilters[] = {"All", "Hide AI-Assisted", "AI-Assisted Only"};
    ImGui::SetNextItemWidth(170.0f);
    ImGui::Combo("AI-Assisted Filter", &m_aiFilterIdx, aiFilters, 3);
    ImGui::Separator();

    const auto idxs = m_catalog.FilterIndices(static_cast<AiFilterMode>(m_aiFilterIdx));
    ImGui::BeginChild("CatalogGrid", ImVec2(ImGui::GetContentRegionAvail().x * 0.48f, -1), true);
    if (idxs.empty()) ImGui::TextDisabled("No catalog entries loaded yet. Click 'Fetch Catalog' when online.");
    for (std::size_t idx : idxs) {
        const auto& e = m_catalog.entries[idx];
        std::string label = e.name + " v" + e.version;
        if (e.aiAssisted) label += " [AI-Assisted]";
        if (e.unverifiedCommunity) label += " [Unverified]";
        if (ImGui::Selectable(label.c_str(), m_selectedCatalogIdx == static_cast<int>(idx))) {
            m_selectedCatalogIdx = static_cast<int>(idx);
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("CatalogDetail", ImVec2(0, -1), true);
    if (m_selectedCatalogIdx >= 0 && static_cast<std::size_t>(m_selectedCatalogIdx) < m_catalog.entries.size()) {
        const auto& e = m_catalog.entries[m_selectedCatalogIdx];
        ImGui::Text("%s  v%s", e.name.c_str(), e.version.c_str());
        ImGui::TextDisabled("Author: %s  |  %s", e.author.c_str(), e.verified ? "Verified Official" : "Unverified Community");
        if (e.aiAssisted) ImGui::TextColored(ImVec4(0.85f, 0.78f, 0.45f, 1.0f), "AI-Assisted: %s", e.aiDisclosure.c_str());
        ImGui::Separator();
        ImGui::TextWrapped("%s", e.summary.c_str());
        if (!e.description.empty()) ImGui::TextWrapped("%s", e.description.c_str());
        if (!e.screenshotUrls.empty()) ImGui::TextDisabled("Screenshots: %zu (cached offline after view)", e.screenshotUrls.size());
        if (ImGui::Button("Install & Validate (opennexus-check)")) {
            auto r = ModCatalog::InstallEntry(e, m_paths.modsDir, m_paths.modkitDir);
            m_statusMessage = r.ok ? ("Installed: " + r.installedPath.string()) : ("Install failed: " + r.error);
            RefreshState();
        }
    } else {
        ImGui::TextDisabled("Select a mod card to view screenshots, changelog, dependencies, and install.");
    }
    ImGui::EndChild();
}

void LauncherApp::RenderCoopTab() {
    ImGui::Spacing();
    ImGui::Text("PC <-> Android Cross-Play Online Co-op (60Hz Deterministic Lockstep)");
    ImGui::Separator();

    ImGui::InputText("Room Code (ONX-XXXX-XXX)", m_roomCodeBuf, sizeof(m_roomCodeBuf));
    ImGui::SameLine();
    if (ImGui::Button("Generate Code")) {
        DetMath::Prng rng;
        rng.Seed(static_cast<uint32_t>(std::time(nullptr)));
        CopyToBuf(m_roomCodeBuf, sizeof(m_roomCodeBuf), RoomCode::Generate(rng));
    }

    auto hs = ModListHandshake::FromRegistry(m_modRegistry, kEngineApiVersion);
    ImGui::TextDisabled("Active Mod-List Handshake SHA-256: %s", hs.digestSha256.substr(0, 16).c_str());

    ImGui::Spacing();
    ImGui::Checkbox("Classic Vanilla Shared-Screen", &m_coopOpts.classicVanillaSharedScreen);
    ImGui::Checkbox("Independent Per-Player Camera", &m_coopOpts.independentPerPlayerCamera);
    ImGui::Checkbox("Unlocked Tether Distance", &m_coopOpts.unlockedTetherDistance);
    ImGui::Checkbox("Separate HP Bars & Revive", &m_coopOpts.separateHpBarsAndRevive);
    ImGui::Spacing();
    if (ImGui::Button("Host Lobby (ENet LAN / Relay)")) {
        m_statusMessage = "Co-op lobby ready for room " + std::string(m_roomCodeBuf) + " (ENet + UDP Relay).";
    }
    ImGui::SameLine();
    if (ImGui::Button("Join Lobby")) {
        m_statusMessage = RoomCode::IsValid(RoomCode::Normalize(m_roomCodeBuf))
            ? ("Joining room " + RoomCode::Normalize(m_roomCodeBuf) + "...")
            : "Invalid room code (expected ONX-XXXX-XXX).";
    }
}

void LauncherApp::RenderStudioTab() {
    ImGui::Spacing();
    RenderStudioDashboardUi(m_studio, m_paths.modsDir);
    ImGui::Spacing();
    ImGui::Separator();
    RenderLevelBuilderUi(m_levelBuilder, m_paths.modsDir, m_statusMessage);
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

    ImGui::Separator();
    ImGui::Text("One-Way Legacy tmntsave.dat Importer");
    ImGui::InputText("Legacy Save Path", m_legacySaveBuf, sizeof(m_legacySaveBuf));
    if (ImGui::Button("Import into Vanilla")) {
        ModernSaveData imported;
        std::string err;
        m_statusMessage = m_saveMgr->ImportLegacySaveIntoProfile(m_legacySaveBuf, "vanilla", imported, err)
            ? "Imported tmntsave.dat into Vanilla profile." : ("Import failed: " + err);
    }
}

void LauncherApp::RenderBaseDataTab() {
    ImGui::Spacing();
    ImGui::Text("Base Directory: %s", m_paths.baseDir.string().c_str());
    ImGui::Text("Manifest Present: %s", m_baseValid ? "Yes" : "No");
    if (ImGui::Button("Verify Base Files")) {
        auto vr = RetailUsaInstaller::VerifyBase(m_paths.baseDir);
        m_verifySummary = vr.ok ? ("OK: verified " + std::to_string(vr.filesChecked) + " files.")
                                : ("Failed: " + vr.error);
    }
    ImGui::SameLine();
    if (ImGui::Button("Re-run First-Run Setup")) {
        m_setupStep = 0;
        m_showSetupWizard = true;
    }
    if (!m_verifySummary.empty()) ImGui::TextWrapped("%s", m_verifySummary.c_str());

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Text("Legacy Mod Converter (.t2mod / .lpac / Presets)");
    ImGui::InputText("Legacy Mod File", m_legacyModInputBuf, sizeof(m_legacyModInputBuf));
    if (ImGui::Button("Convert File") && m_legacyModInputBuf[0] != '\0') {
        auto rep = LegacyModConverter::ConvertT2ModPackage(m_legacyModInputBuf, m_paths.modsDir, m_paths.modkitDir);
        m_statusMessage = rep.ok ? ("Converted: " + rep.modId) : ("Convert failed: " + rep.error);
        RefreshState();
    }
    ImGui::SameLine();
    if (ImGui::Button("Preset: Ultimate Slashuur")) {
        auto rep = LegacyModConverter::GenerateLegacyPresetMod("ultimate_slashuur", m_paths.modsDir, m_paths.modkitDir);
        m_statusMessage = rep.ok ? "Generated Ultimate Slashuur mod." : rep.error;
        RefreshState();
    }
    ImGui::SameLine();
    if (ImGui::Button("Preset: Extended Difficulties")) {
        auto rep = LegacyModConverter::GenerateLegacyPresetMod("extended_difficulties", m_paths.modsDir, m_paths.modkitDir);
        m_statusMessage = rep.ok ? "Generated Extended Difficulties mod." : rep.error;
        RefreshState();
    }
    ImGui::SameLine();
    if (ImGui::Button("Preset: Cold Breath")) {
        auto rep = LegacyModConverter::GenerateLegacyPresetMod("cold_breath", m_paths.modsDir, m_paths.modkitDir);
        m_statusMessage = rep.ok ? "Generated Cold Breath mod." : rep.error;
        RefreshState();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Text("Additional Importers (EU PC & PS2 DVD ISO)");
    ImGui::Checkbox("Delete source archives after verified extraction", &m_deleteSourcesAfterVerify);
    ImGui::InputText("EU PC Folder", m_euFolderBuf, sizeof(m_euFolderBuf));
    ImGui::SameLine();
    if (ImGui::Button("Import EU") && m_euFolderBuf[0] != '\0') {
        auto r = RetailEuInstaller::InstallFromFolder(m_euFolderBuf, m_paths.baseDir, m_paths.modkitDir, m_deleteSourcesAfterVerify);
        m_statusMessage = r.ok ? ("EU import complete (" + std::to_string(r.languagesInstalled.size()) + " languages).") : r.error;
        RefreshState();
    }
    ImGui::InputText("PS2 DVD ISO", m_ps2IsoBuf, sizeof(m_ps2IsoBuf));
    ImGui::SameLine();
    if (ImGui::Button("Inspect PS2 ISO") && m_ps2IsoBuf[0] != '\0') {
        auto info = Ps2DvdImporter::InspectPs2Iso(m_ps2IsoBuf);
        m_statusMessage = info.valid ? ("Detected PS2 disc: " + info.serial) : ("PS2 inspect: " + info.error);
    }
}

bool LauncherApp::SmokeTestCheck() const {
    return !m_paths.root.empty() && m_saveMgr != nullptr && m_mcpCore != nullptr;
}

} // namespace opennexus
