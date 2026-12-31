#pragma once

#include "Math/DetMath.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

struct lua_State;

namespace opennexus {

struct ScriptError {
    std::string modId;
    std::string file;
    int line = 0;
    std::string code = "LUAU_ERROR";
    std::string message;
};

struct ScriptHostContext {
    std::function<void(const std::string& level, const std::string& modId, const std::string& msg)> onLog;
    std::function<bool(const std::string& id, const std::string& displayName, const std::string& model)> onRegisterPlayer;
    std::function<std::size_t()> onPlayerCount;
    std::function<double(const std::string& playerId)> onGetPlayerHp;
    std::function<void(const std::string& playerId, double hp)> onSetPlayerHp;

    std::function<bool(const std::string& id, const std::string& displayName, double hp, bool isBoss)> onRegisterEnemy;
    std::function<bool(const std::string& enemyId, double x, double y, double z)> onSpawnEnemy;
    std::function<std::size_t()> onEnemyCount;

    std::function<bool(const std::string& moveId, double damage)> onSetHitboxDamage;
    std::function<void(double scale)> onSetDamageScale;
    std::function<double()> onGetDamageScale;

    std::function<bool(const std::string& stageId)> onWarpStage;
    std::function<std::string()> onCurrentStage;

    std::function<void(const std::string& title, const std::string& body)> onNotify;
    std::function<bool(const std::string& uiId, const std::string& path)> onRegisterUiTimeline;
    std::function<bool(const std::string& sfxId, double volume)> onPlaySfx;
    std::function<bool(const std::string& bgmId, bool loop)> onPlayBgm;
    std::function<bool(const std::string& shaderId, const std::string& vertPath, const std::string& fragPath)> onRegisterShader;
    std::function<void(bool enabled)> onSetFog;

    std::function<bool(const std::string& id, const std::string& title, const std::string& desc)> onRegisterAchievement;
    std::function<bool(const std::string& id)> onUnlockAchievement;
    std::function<bool(const std::string& id)> onIsAchievementUnlocked;

    std::function<bool(const std::string& modId, const std::string& relPath, std::string& outText)> onReadModFile;
};

struct LuauRuntimeConfig {
    std::size_t maxMemoryBytes = 16u * 1024u * 1024u; // 16 MiB
    std::uint64_t maxInstructionsPerCall = 500000ull;
    uint32_t initialPrngSeed = 0x2004u;
};

class LuauRuntime {
public:
    explicit LuauRuntime(const LuauRuntimeConfig& cfg = {});
    ~LuauRuntime();

    LuauRuntime(const LuauRuntime&) = delete;
    LuauRuntime& operator=(const LuauRuntime&) = delete;

    void SetHostContext(ScriptHostContext ctx);
    void Reset();

    bool ExecuteModScript(
        const std::string& modId,
        const std::string& chunkName,
        const std::string& source,
        ScriptError& outError);

    bool EmitEvent(const std::string& eventName, const std::string& argJson = "");

    std::size_t MemoryUsedBytes() const { return m_memUsed; }
    std::uint64_t InstructionsUsedLastCall() const { return m_instrCount; }
    const std::string& ActiveModId() const { return m_activeModId; }
    const std::vector<ScriptError>& Errors() const { return m_errors; }
    void ClearErrors() { m_errors.clear(); }

    // Static syntax & sandbox check for opennexus-check (does not execute user code).
    static bool CheckLuauSource(const std::string& source, const std::string& filename, std::vector<ScriptError>& outErrors);

    // Crash-safe mod isolation helpers (config/crash_guard.json).
    static bool RecordModFault(const std::filesystem::path& configDir, const ScriptError& err);
    static bool LoadLastModFault(const std::filesystem::path& configDir, ScriptError& outErr);
    static void ClearModFault(const std::filesystem::path& configDir);

    // Internal callbacks used by C hooks.
    void* Alloc(void* ptr, std::size_t osize, std::size_t nsize);
    void OnInterrupt(lua_State* L);
    ScriptHostContext& Host() { return m_host; }
    DetMath::Prng& Prng() { return m_prng; }
    void LogMessage(const std::string& level, const std::string& msg);
    int NextListenerId() { return m_nextListenerId++; }

private:
    void InitState();
    void RegisterDeterministicMath();
    void RegisterOnxApi();

    LuauRuntimeConfig m_cfg;
    lua_State* m_L = nullptr;
    ScriptHostContext m_host;
    DetMath::Prng m_prng;

    std::size_t m_memUsed = 0;
    std::uint64_t m_instrCount = 0;
    std::string m_activeModId;
    int m_nextListenerId = 1;
    std::vector<ScriptError> m_errors;
};

} // namespace opennexus
