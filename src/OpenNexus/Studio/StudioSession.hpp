#pragma once

#include "Mod/ContentRegistries.hpp"
#include "Script/LuauRuntime.hpp"

#include <array>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace opennexus {

struct LiveEntityState {
    std::string id;
    std::string kind; // player, enemy, boss, gimmick, projectile
    double hp = 100.0;
    double maxHp = 100.0;
    std::array<float, 3> pos{0.0f, 0.0f, 0.0f};
    std::string aiState = "idle";
    int animFrame = 0;
};

struct MoveHitboxEntry {
    std::string moveId;
    int startFrame = 4;
    int endFrame = 10;
    float damage = 15.0f;
    float radius = 0.8f;
    std::array<float, 3> offset{0.0f, 1.0f, 0.9f};
};

struct KonamiDebugState {
    bool godMode = false;
    bool frameStep = false;
    bool showHitboxes = false;
    bool freeCam = false;
    float timescale = 1.0f;
    std::string currentStage = "stage:st01t";
};

class StudioSession {
public:
    StudioSession();

    void Log(const std::string& line);
    const std::vector<std::string>& ConsoleLines() const { return m_console; }
    void ClearConsole() { m_console.clear(); }

    std::string ExecuteCommandOrRepl(const std::string& input);
    bool HotReloadLuauFile(const std::string& modId, const std::filesystem::path& luauPath, std::string& outError);
    bool SaveHitboxesToModJson(const std::filesystem::path& outPath, std::string& outError) const;

    KonamiDebugState debug;
    ContentRegistries registries;
    LuauRuntime luau;
    std::vector<LiveEntityState> entities;
    std::vector<MoveHitboxEntry> hitboxes;

private:
    void WireLuauHost();

    std::vector<std::string> m_console;
    std::unordered_map<std::string, std::string> m_lastGoodLuau;
    double m_damageScale = 1.0;
};

} // namespace opennexus
