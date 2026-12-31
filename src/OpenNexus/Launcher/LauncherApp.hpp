#pragma once

#include "Assets/RetailUsaInstaller.hpp"
#include "Browser/ModCatalog.hpp"
#include "Core/StoragePaths.hpp"
#include "LevelBuilder/LevelBuilder.hpp"
#include "Mcp/McpBridgeCore.hpp"
#include "Mcp/McpHttpServer.hpp"
#include "Mod/ModConfigSchema.hpp"
#include "Mod/ModRegistry.hpp"
#include "Net/CoopProtocol.hpp"
#include "Render/GraphicsOptions.hpp"
#include "Save/SaveProfileManager.hpp"
#include "Script/LuauRuntime.hpp"
#include "Social/AchievementManager.hpp"
#include "Social/DiscordPresence.hpp"
#include "Studio/StudioSession.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace opennexus {

struct LauncherConfig {
    std::string graphicsApi = "Auto"; // Auto, Vulkan, OpenGL
    int width = 1280;
    int height = 720;
    bool borderless = false;
    bool vsync = true;
    bool safeMode = false;
    bool discordPresence = false;
    bool achievementToasts = true;
    std::string activeProfile = "vanilla";
    std::string engineExecutable;
};

class LauncherApp {
public:
    LauncherApp(const std::filesystem::path& exeDir, const std::optional<std::filesystem::path>& overrideRoot);
    ~LauncherApp();

    void Initialize();
    void ApplyNeutralTheme();
    void Render();

    void SetAiBridgeEnabled(bool enabled, uint16_t port = 39471);
    void HandleUriArgument(const std::string& uri);

    bool SmokeTestCheck() const;

private:
    void LoadLauncherConfig();
    void SaveLauncherConfig() const;
    void RefreshState();
    void StartExtractionAsync();
    void RenderSetupWizard();
    void RenderMainHub();
    void RenderHomeTab();
    void RenderInstalledModsTab();
    void RenderBrowseModsTab();
    void RenderCoopTab();
    void RenderStudioTab();
    void RenderSavesTab();
    void RenderBaseDataTab();

    std::filesystem::path m_exeDir;
    StoragePaths m_paths;
    ModRegistry m_modRegistry;
    std::unique_ptr<SaveProfileManager> m_saveMgr;
    LauncherConfig m_config;
    GraphicsOptions m_gfxOpts;

    // Phase 4 subsystems
    std::unique_ptr<McpBridgeCore> m_mcpCore;
    std::unique_ptr<McpHttpServer> m_mcpServer;
    StudioSession m_studio;
    LevelBuilderEngine m_levelBuilder;
    AchievementManager m_achievements;
    DiscordPresence m_discord;
    ModCatalog m_catalog;
    CoopLobbyOptions m_coopOpts;
    char m_roomCodeBuf[32] = "ONX-2004-NEX";
    char m_euFolderBuf[512]{};
    char m_ps2IsoBuf[512]{};
    char m_legacyModInputBuf[512]{};
    bool m_deleteSourcesAfterVerify = false;
    bool m_hasLastFault = false;
    ScriptError m_lastFault;

    bool m_showSetupWizard = false;
    int m_setupStep = 0; // 0=Mode, 1=Source, 2=LegacySave
    int m_setupChoosePortable = 0; // 0=Standard, 1=Portable
    int m_setupSourceType = 0; // 0=Folder, 1=3-CD ISOs, 2=ZIP

    char m_usaFolderBuf[512]{};
    char m_iso1Buf[512]{};
    char m_iso2Buf[512]{};
    char m_iso3Buf[512]{};
    char m_zipBuf[512]{};
    char m_legacySaveBuf[512]{};
    char m_modSearchBuf[128]{};
    char m_catalogUrlBuf[256] = "https://key1an.github.io/opennexus-catalog/catalog.json";
    char m_aiConfigPathBuf[512]{};
    char m_customIdeaBuf[256]{};
    char m_profileNameBuf[96] = "default";

    int m_aiFilterIdx = 0; // 0=All, 1=Hide AI-Assisted, 2=AI-Assisted Only
    int m_browserSourceIdx = 0; // 0=Curated, 1=GameBanana, 2=Custom
    int m_aiClientIdx = 0;
    int m_promptGoalIdx = 0;
    int m_contextTopicIdx = 0;
    int m_selectedModIdx = -1;
    int m_selectedCatalogIdx = -1;
    bool m_aiBridgeEnabled = false;
    uint16_t m_aiBridgePort = 39471;

    std::vector<VfsConflict> m_vfsConflicts;
    std::string m_statusMessage;
    std::string m_verifySummary;
    bool m_baseValid = false;

    // Background extraction state
    std::thread m_extractThread;
    std::atomic<bool> m_extractRunning{false};
    std::atomic<bool> m_extractDone{false};
    std::atomic<float> m_extractProgress{0.0f};
    std::mutex m_extractMutex;
    std::string m_extractLabel;
    InstallResult m_extractResult;
};

} // namespace opennexus
