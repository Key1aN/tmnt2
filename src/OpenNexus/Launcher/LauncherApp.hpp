#pragma once

#include "Assets/RetailUsaInstaller.hpp"
#include "Core/StoragePaths.hpp"
#include "Mod/ModRegistry.hpp"
#include "Render/GraphicsOptions.hpp"
#include "Save/SaveProfileManager.hpp"

#include <atomic>
#include <filesystem>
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
    void RenderBrowseModsPlaceholderTab();
    void RenderSavesTab();
    void RenderBaseDataTab();

    std::filesystem::path m_exeDir;
    StoragePaths m_paths;
    ModRegistry m_modRegistry;
    std::unique_ptr<SaveProfileManager> m_saveMgr;
    LauncherConfig m_config;
    GraphicsOptions m_gfxOpts;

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
    char m_installModBuf[512]{};
    char m_modSearchBuf[128]{};

    int m_aiFilterIdx = 0; // 0=All, 1=Hide AI-Assisted, 2=AI-Assisted Only
    int m_selectedModIdx = -1;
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
