#include "Script/LuauRuntime.hpp"

#include "Core/SemVer.hpp"

#include <lua.h>
#include <lualib.h>
#include <Luau/Compiler.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <regex>
#include <sstream>

namespace opennexus {

namespace {

LuauRuntime* GetRuntime(lua_State* L) {
    return static_cast<LuauRuntime*>(lua_getthreaddata(lua_mainthread(L)));
}

int ParseErrorLine(const std::string& msg) {
    // Luau formats errors like "[string \"foo.luau\"]:12: message" or ":12: message"
    std::regex re(":([0-9]+):");
    std::smatch m;
    if (std::regex_search(msg, m, re) && m.size() > 1) {
        try { return std::stoi(m[1].str()); } catch (...) {}
    }
    return 0;
}

void LuauInterruptHook(lua_State* L, int gc) {
    if (gc >= 0) return;
    if (auto* rt = GetRuntime(L)) {
        rt->OnInterrupt(L);
    }
}

void* LuauAllocHook(void* ud, void* ptr, std::size_t osize, std::size_t nsize) {
    auto* rt = static_cast<LuauRuntime*>(ud);
    return rt->Alloc(ptr, osize, nsize);
}

// --- Deterministic math.* overrides (x86_64 <-> ARM64 lockstep) ---
int l_det_sin(lua_State* L) { lua_pushnumber(L, DetMath::Sin(static_cast<float>(luaL_checknumber(L, 1)))); return 1; }
int l_det_cos(lua_State* L) { lua_pushnumber(L, DetMath::Cos(static_cast<float>(luaL_checknumber(L, 1)))); return 1; }
int l_det_sqrt(lua_State* L) { lua_pushnumber(L, DetMath::Sqrt(static_cast<float>(luaL_checknumber(L, 1)))); return 1; }
int l_det_asin(lua_State* L) { lua_pushnumber(L, DetMath::ASin(static_cast<float>(luaL_checknumber(L, 1)))); return 1; }
int l_det_acos(lua_State* L) { lua_pushnumber(L, DetMath::ACos(static_cast<float>(luaL_checknumber(L, 1)))); return 1; }
int l_det_atan2(lua_State* L) {
    float y = static_cast<float>(luaL_checknumber(L, 1));
    float x = static_cast<float>(luaL_checknumber(L, 2));
    lua_pushnumber(L, DetMath::ATan2(y, x));
    return 1;
}
int l_det_fmod(lua_State* L) {
    float x = static_cast<float>(luaL_checknumber(L, 1));
    float y = static_cast<float>(luaL_checknumber(L, 2));
    lua_pushnumber(L, DetMath::Fmod(x, y));
    return 1;
}
int l_det_randomseed(lua_State* L) {
    auto* rt = GetRuntime(L);
    uint32_t seed = static_cast<uint32_t>(luaL_checkinteger(L, 1));
    rt->Prng().Seed(seed);
    return 0;
}
int l_det_random(lua_State* L) {
    auto* rt = GetRuntime(L);
    const int n = lua_gettop(L);
    if (n == 0) {
        double u = static_cast<double>(rt->Prng().Next() & 0xFFFFFFu) / 16777216.0;
        lua_pushnumber(L, u);
        return 1;
    }
    if (n == 1) {
        int hi = luaL_checkinteger(L, 1);
        if (hi < 1) luaL_error(L, "math.random upper bound must be >= 1");
        int v = 1 + static_cast<int>(rt->Prng().Next() % static_cast<uint32_t>(hi));
        lua_pushinteger(L, v);
        return 1;
    }
    int lo = luaL_checkinteger(L, 1);
    int hi = luaL_checkinteger(L, 2);
    if (lo > hi) luaL_error(L, "math.random interval is empty");
    uint32_t span = static_cast<uint32_t>(hi - lo) + 1u;
    int v = lo + static_cast<int>(rt->Prng().Next() % span);
    lua_pushinteger(L, v);
    return 1;
}

// --- onx.* bindings ---
int l_onx_log(lua_State* L) { GetRuntime(L)->LogMessage("info", luaL_checkstring(L, 1)); return 0; }
int l_onx_warn(lua_State* L) { GetRuntime(L)->LogMessage("warn", luaL_checkstring(L, 1)); return 0; }
int l_onx_api_version(lua_State* L) { lua_pushstring(L, kEngineApiVersion); return 1; }

int l_events_on(lua_State* L) {
    const char* ev = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    auto* rt = GetRuntime(L);
    int handle = rt->NextListenerId();

    lua_getfield(L, LUA_REGISTRYINDEX, "onx_event_listeners");
    lua_getfield(L, -1, ev);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, -3, ev);
    }
    const int nextIdx = static_cast<int>(lua_objlen(L, -1)) + 1;
    lua_pushvalue(L, 2);
    lua_rawseti(L, -2, nextIdx);
    lua_pop(L, 2);

    lua_pushinteger(L, handle);
    return 1;
}

int l_events_emit(lua_State* L) {
    const char* ev = luaL_checkstring(L, 1);
    const int argCount = lua_gettop(L) - 1;
    lua_getfield(L, LUA_REGISTRYINDEX, "onx_event_listeners");
    lua_getfield(L, -1, ev);
    if (lua_istable(L, -1)) {
        const int len = static_cast<int>(lua_objlen(L, -1));
        for (int i = 1; i <= len; ++i) {
            lua_rawgeti(L, -1, i);
            for (int a = 0; a < argCount; ++a) lua_pushvalue(L, 2 + a);
            if (lua_pcall(L, argCount, 0, 0) != LUA_OK) {
                const char* msg = lua_tostring(L, -1);
                GetRuntime(L)->LogMessage("error", std::string("event '") + ev + "': " + (msg ? msg : "error"));
                lua_pop(L, 1);
            }
        }
    }
    lua_pop(L, 2);
    return 0;
}

int l_player_register(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "id");
    lua_getfield(L, 1, "display_name");
    lua_getfield(L, 1, "model");
    std::string id = luaL_checkstring(L, -3);
    std::string name = luaL_checkstring(L, -2);
    std::string model = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
    lua_pop(L, 3);
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onRegisterPlayer ? h.onRegisterPlayer(id, name, model) : false);
    return 1;
}

int l_player_get_hp(lua_State* L) {
    std::string id = lua_isstring(L, 1) ? lua_tostring(L, 1) : "player:leo";
    auto& h = GetRuntime(L)->Host();
    lua_pushnumber(L, h.onGetPlayerHp ? h.onGetPlayerHp(id) : 100.0);
    return 1;
}

int l_player_set_hp(lua_State* L) {
    double hp = luaL_checknumber(L, 1);
    std::string id = lua_isstring(L, 2) ? lua_tostring(L, 2) : "player:leo";
    auto& h = GetRuntime(L)->Host();
    if (h.onSetPlayerHp) h.onSetPlayerHp(id, hp);
    return 0;
}

int l_player_count(lua_State* L) {
    auto& h = GetRuntime(L)->Host();
    lua_pushinteger(L, static_cast<int>(h.onPlayerCount ? h.onPlayerCount() : 0));
    return 1;
}

int l_enemy_register(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua_getfield(L, 1, "id");
    lua_getfield(L, 1, "display_name");
    lua_getfield(L, 1, "hp");
    lua_getfield(L, 1, "is_boss");
    std::string id = luaL_checkstring(L, -4);
    std::string name = luaL_checkstring(L, -3);
    double hp = luaL_checknumber(L, -2);
    bool isBoss = lua_toboolean(L, -1) != 0;
    lua_pop(L, 4);
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onRegisterEnemy ? h.onRegisterEnemy(id, name, hp, isBoss) : false);
    return 1;
}

int l_enemy_spawn(lua_State* L) {
    std::string id = luaL_checkstring(L, 1);
    double x = luaL_checknumber(L, 2);
    double y = luaL_checknumber(L, 3);
    double z = luaL_checknumber(L, 4);
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onSpawnEnemy ? h.onSpawnEnemy(id, x, y, z) : false);
    return 1;
}

int l_enemy_count(lua_State* L) {
    auto& h = GetRuntime(L)->Host();
    lua_pushinteger(L, static_cast<int>(h.onEnemyCount ? h.onEnemyCount() : 0));
    return 1;
}

int l_combat_set_hitbox_damage(lua_State* L) {
    std::string moveId = luaL_checkstring(L, 1);
    double dmg = luaL_checknumber(L, 2);
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onSetHitboxDamage ? h.onSetHitboxDamage(moveId, dmg) : false);
    return 1;
}

int l_combat_set_damage_scale(lua_State* L) {
    auto& h = GetRuntime(L)->Host();
    if (h.onSetDamageScale) h.onSetDamageScale(luaL_checknumber(L, 1));
    return 0;
}

int l_combat_get_damage_scale(lua_State* L) {
    auto& h = GetRuntime(L)->Host();
    lua_pushnumber(L, h.onGetDamageScale ? h.onGetDamageScale() : 1.0);
    return 1;
}

int l_stage_warp(lua_State* L) {
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onWarpStage ? h.onWarpStage(luaL_checkstring(L, 1)) : false);
    return 1;
}

int l_stage_current(lua_State* L) {
    auto& h = GetRuntime(L)->Host();
    lua_pushstring(L, h.onCurrentStage ? h.onCurrentStage().c_str() : "stage:st01t");
    return 1;
}

int l_ui_notify(lua_State* L) {
    std::string title = luaL_checkstring(L, 1);
    std::string body = luaL_checkstring(L, 2);
    auto& h = GetRuntime(L)->Host();
    if (h.onNotify) h.onNotify(title, body);
    return 0;
}

int l_ui_register_timeline(lua_State* L) {
    std::string id = luaL_checkstring(L, 1);
    std::string path = luaL_checkstring(L, 2);
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onRegisterUiTimeline ? h.onRegisterUiTimeline(id, path) : false);
    return 1;
}

int l_audio_play_sfx(lua_State* L) {
    std::string id = luaL_checkstring(L, 1);
    double vol = lua_isnumber(L, 2) ? lua_tonumber(L, 2) : 1.0;
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onPlaySfx ? h.onPlaySfx(id, vol) : false);
    return 1;
}

int l_audio_play_bgm(lua_State* L) {
    std::string id = luaL_checkstring(L, 1);
    bool loop = lua_isboolean(L, 2) ? (lua_toboolean(L, 2) != 0) : true;
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onPlayBgm ? h.onPlayBgm(id, loop) : false);
    return 1;
}

int l_render_register_shader(lua_State* L) {
    std::string id = luaL_checkstring(L, 1);
    std::string vp = luaL_checkstring(L, 2);
    std::string fp = luaL_checkstring(L, 3);
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onRegisterShader ? h.onRegisterShader(id, vp, fp) : false);
    return 1;
}

int l_render_set_fog(lua_State* L) {
    auto& h = GetRuntime(L)->Host();
    if (h.onSetFog) h.onSetFog(lua_toboolean(L, 1) != 0);
    return 0;
}

int l_ach_register(lua_State* L) {
    std::string id = luaL_checkstring(L, 1);
    std::string title = luaL_checkstring(L, 2);
    std::string desc = luaL_checkstring(L, 3);
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onRegisterAchievement ? h.onRegisterAchievement(id, title, desc) : false);
    return 1;
}

int l_ach_unlock(lua_State* L) {
    std::string id = luaL_checkstring(L, 1);
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onUnlockAchievement ? h.onUnlockAchievement(id) : false);
    return 1;
}

int l_ach_is_unlocked(lua_State* L) {
    std::string id = luaL_checkstring(L, 1);
    auto& h = GetRuntime(L)->Host();
    lua_pushboolean(L, h.onIsAchievementUnlocked ? h.onIsAchievementUnlocked(id) : false);
    return 1;
}

int l_mod_id(lua_State* L) {
    lua_pushstring(L, GetRuntime(L)->ActiveModId().c_str());
    return 1;
}

void PushJsonToLua(lua_State* L, const nlohmann::json& j) {
    if (j.is_null()) lua_pushnil(L);
    else if (j.is_boolean()) lua_pushboolean(L, j.get<bool>() ? 1 : 0);
    else if (j.is_number_integer()) lua_pushinteger(L, static_cast<int>(j.get<int64_t>()));
    else if (j.is_number()) lua_pushnumber(L, j.get<double>());
    else if (j.is_string()) {
        const auto s = j.get<std::string>();
        lua_pushlstring(L, s.data(), s.size());
    } else if (j.is_array()) {
        lua_newtable(L);
        int i = 1;
        for (const auto& item : j) {
            PushJsonToLua(L, item);
            lua_rawseti(L, -2, i++);
        }
    } else if (j.is_object()) {
        lua_newtable(L);
        for (auto it = j.begin(); it != j.end(); ++it) {
            lua_pushlstring(L, it.key().data(), it.key().size());
            PushJsonToLua(L, it.value());
            lua_settable(L, -3);
        }
    }
}

int l_mod_read_json(lua_State* L) {
    std::string relPath = luaL_checkstring(L, 1);
    // Strict sandbox: reject absolute paths, backslashes, or '..' traversal.
    std::string norm = VirtualFileSystem::NormalizePath(relPath);
    if (relPath.empty() || relPath[0] == '/' || relPath.find("..") != std::string::npos ||
        relPath.find(':') != std::string::npos || norm.empty()) {
        luaL_error(L, "onx.mod.read_json blocked unsafe path '%s'", relPath.c_str());
        return 0;
    }
    auto* rt = GetRuntime(L);
    std::string text;
    if (!rt->Host().onReadModFile || !rt->Host().onReadModFile(rt->ActiveModId(), norm, text)) {
        lua_pushnil(L);
        return 1;
    }
    try {
        auto j = nlohmann::json::parse(text);
        PushJsonToLua(L, j);
        return 1;
    } catch (const std::exception& e) {
        luaL_error(L, "JSON parse error in '%s': %s", norm.c_str(), e.what());
        return 0;
    }
}

} // namespace

LuauRuntime::LuauRuntime(const LuauRuntimeConfig& cfg) : m_cfg(cfg) {
    m_prng.Seed(cfg.initialPrngSeed);
    InitState();
}

LuauRuntime::~LuauRuntime() {
    if (m_L) {
        lua_close(m_L);
        m_L = nullptr;
    }
}

void* LuauRuntime::Alloc(void* ptr, std::size_t osize, std::size_t nsize) {
    if (nsize == 0) {
        if (ptr) {
            m_memUsed = (m_memUsed >= osize) ? (m_memUsed - osize) : 0;
            std::free(ptr);
        }
        return nullptr;
    }
    const std::size_t delta = (nsize > osize) ? (nsize - osize) : 0;
    if (delta > 0 && m_memUsed + delta > m_cfg.maxMemoryBytes) {
        return nullptr;
    }
    void* next = std::realloc(ptr, nsize);
    if (!next) return nullptr;
    if (nsize >= osize) m_memUsed += (nsize - osize);
    else m_memUsed = (m_memUsed >= (osize - nsize)) ? (m_memUsed - (osize - nsize)) : 0;
    return next;
}

void LuauRuntime::OnInterrupt(lua_State* L) {
    m_instrCount += 1000;
    if (m_instrCount > m_cfg.maxInstructionsPerCall) {
        luaL_error(L, "Luau instruction limit exceeded (%llu)",
                   static_cast<unsigned long long>(m_cfg.maxInstructionsPerCall));
    }
}

void LuauRuntime::SetHostContext(ScriptHostContext ctx) {
    m_host = std::move(ctx);
}

void LuauRuntime::LogMessage(const std::string& level, const std::string& msg) {
    if (m_host.onLog) m_host.onLog(level, m_activeModId, msg);
}

void LuauRuntime::Reset() {
    if (m_L) {
        lua_close(m_L);
        m_L = nullptr;
    }
    m_memUsed = 0;
    m_instrCount = 0;
    m_nextListenerId = 1;
    m_prng.Seed(m_cfg.initialPrngSeed);
    m_errors.clear();
    InitState();
}

void LuauRuntime::InitState() {
    m_L = lua_newstate(LuauAllocHook, this);
    lua_setthreaddata(m_L, this);
    lua_callbacks(m_L)->interrupt = LuauInterruptHook;

    // Strict sandbox: open ONLY pure safe Luau libraries.
    luaopen_base(m_L);
    luaopen_table(m_L);
    luaopen_string(m_L);
    luaopen_math(m_L);
    luaopen_bit32(m_L);
    luaopen_utf8(m_L);
    luaopen_buffer(m_L);
    luaopen_coroutine(m_L);

    // Strip any unsafe base globals if present.
    const char* forbidden[] = {"io", "os", "debug", "package", "dofile", "loadfile", "collectgarbage", "require"};
    for (const char* name : forbidden) {
        lua_pushnil(m_L);
        lua_setglobal(m_L, name);
    }

    // Event listener table in registry
    lua_newtable(m_L);
    lua_setfield(m_L, LUA_REGISTRYINDEX, "onx_event_listeners");

    RegisterDeterministicMath();
    RegisterOnxApi();

    // Freeze globals & metatables BEFORE any mod code executes.
    luaL_sandbox(m_L);
}

void LuauRuntime::RegisterDeterministicMath() {
    lua_getglobal(m_L, "math");
    if (!lua_istable(m_L, -1)) {
        lua_pop(m_L, 1);
        return;
    }
    const luaL_Reg funcs[] = {
        {"sin", l_det_sin},
        {"cos", l_det_cos},
        {"sqrt", l_det_sqrt},
        {"asin", l_det_asin},
        {"acos", l_det_acos},
        {"atan2", l_det_atan2},
        {"fmod", l_det_fmod},
        {"random", l_det_random},
        {"randomseed", l_det_randomseed},
        {nullptr, nullptr}
    };
    luaL_register(m_L, nullptr, funcs);
    lua_pop(m_L, 1);
}

void LuauRuntime::RegisterOnxApi() {
    auto addSubTable = [&](const char* subName, const luaL_Reg* regs) {
        lua_newtable(m_L);
        luaL_register(m_L, nullptr, regs);
        lua_setfield(m_L, -2, subName);
    };

    lua_newtable(m_L);
    const luaL_Reg coreRegs[] = {
        {"log", l_onx_log},
        {"warn", l_onx_warn},
        {"api_version", l_onx_api_version},
        {nullptr, nullptr}
    };
    luaL_register(m_L, nullptr, coreRegs);

    const luaL_Reg eventRegs[] = {{"on", l_events_on}, {"emit", l_events_emit}, {nullptr, nullptr}};
    const luaL_Reg playerRegs[] = {
        {"register", l_player_register}, {"get_hp", l_player_get_hp},
        {"set_hp", l_player_set_hp}, {"count", l_player_count}, {nullptr, nullptr}
    };
    const luaL_Reg enemyRegs[] = {
        {"register", l_enemy_register}, {"spawn", l_enemy_spawn}, {"count", l_enemy_count}, {nullptr, nullptr}
    };
    const luaL_Reg combatRegs[] = {
        {"set_hitbox_damage", l_combat_set_hitbox_damage},
        {"set_damage_scale", l_combat_set_damage_scale},
        {"get_damage_scale", l_combat_get_damage_scale},
        {nullptr, nullptr}
    };
    const luaL_Reg stageRegs[] = {{"warp", l_stage_warp}, {"current", l_stage_current}, {nullptr, nullptr}};
    const luaL_Reg uiRegs[] = {{"notify", l_ui_notify}, {"register_timeline", l_ui_register_timeline}, {nullptr, nullptr}};
    const luaL_Reg audioRegs[] = {{"play_sfx", l_audio_play_sfx}, {"play_bgm", l_audio_play_bgm}, {nullptr, nullptr}};
    const luaL_Reg renderRegs[] = {{"register_shader", l_render_register_shader}, {"set_fog", l_render_set_fog}, {nullptr, nullptr}};
    const luaL_Reg achRegs[] = {
        {"register", l_ach_register}, {"unlock", l_ach_unlock}, {"is_unlocked", l_ach_is_unlocked}, {nullptr, nullptr}
    };
    const luaL_Reg modRegs[] = {{"id", l_mod_id}, {"read_json", l_mod_read_json}, {nullptr, nullptr}};

    addSubTable("events", eventRegs);
    addSubTable("player", playerRegs);
    addSubTable("enemy", enemyRegs);
    addSubTable("combat", combatRegs);
    addSubTable("stage", stageRegs);
    addSubTable("ui", uiRegs);
    addSubTable("audio", audioRegs);
    addSubTable("render", renderRegs);
    addSubTable("achievements", achRegs);
    addSubTable("mod", modRegs);

    lua_setglobal(m_L, "onx");
}

bool LuauRuntime::ExecuteModScript(
    const std::string& modId,
    const std::string& chunkName,
    const std::string& source,
    ScriptError& outError) {
    outError = {};
    m_instrCount = 0;
    m_activeModId = modId;

    Luau::CompileOptions opts{};
    opts.optimizationLevel = 1;
    opts.debugLevel = 2;
    const std::string bytecode = Luau::compile(source, opts);

    lua_State* thread = lua_newthread(m_L);
    luaL_sandboxthread(thread);

    const std::string displayChunk = "@" + chunkName;
    int loadStatus = luau_load(thread, displayChunk.c_str(), bytecode.data(), bytecode.size(), 0);
    if (loadStatus != LUA_OK) {
        const char* msg = lua_tostring(thread, -1);
        outError = {modId, chunkName, ParseErrorLine(msg ? msg : ""), "LUAU_SYNTAX", msg ? msg : "Load error"};
        m_errors.push_back(outError);
        lua_pop(m_L, 1);
        return false;
    }

    int callStatus = lua_pcall(thread, 0, 0, 0);
    if (callStatus != LUA_OK) {
        const char* msg = lua_tostring(thread, -1);
        outError = {modId, chunkName, ParseErrorLine(msg ? msg : ""), "LUAU_RUNTIME", msg ? msg : "Runtime error"};
        m_errors.push_back(outError);
        lua_pop(m_L, 1);
        return false;
    }

    lua_pop(m_L, 1); // pop thread
    return true;
}

bool LuauRuntime::EmitEvent(const std::string& eventName, const std::string& argJson) {
    m_instrCount = 0;
    lua_getfield(m_L, LUA_REGISTRYINDEX, "onx_event_listeners");
    lua_getfield(m_L, -1, eventName.c_str());
    if (!lua_istable(m_L, -1)) {
        lua_pop(m_L, 2);
        return true;
    }

    bool hasArg = false;
    nlohmann::json parsed;
    if (!argJson.empty()) {
        try {
            parsed = nlohmann::json::parse(argJson);
            hasArg = true;
        } catch (...) {}
    }

    bool allOk = true;
    const int len = static_cast<int>(lua_objlen(m_L, -1));
    for (int i = 1; i <= len; ++i) {
        lua_rawgeti(m_L, -1, i);
        int nargs = 0;
        if (hasArg) {
            PushJsonToLua(m_L, parsed);
            nargs = 1;
        }
        if (lua_pcall(m_L, nargs, 0, 0) != LUA_OK) {
            const char* msg = lua_tostring(m_L, -1);
            ScriptError se{"<event>", eventName, ParseErrorLine(msg ? msg : ""), "LUAU_EVENT", msg ? msg : "Event error"};
            m_errors.push_back(se);
            lua_pop(m_L, 1);
            allOk = false;
        }
    }
    lua_pop(m_L, 2);
    return allOk;
}

bool LuauRuntime::CheckLuauSource(
    const std::string& source,
    const std::string& filename,
    std::vector<ScriptError>& outErrors) {
    outErrors.clear();

    // 1. Static forbidden API scan (sandbox policy)
    struct Rule { const char* pattern; const char* code; const char* msg; };
    const Rule kRules[] = {
        {"\\bio\\.[A-Za-z_]+", "SANDBOX_FORBIDDEN_IO", "Forbidden 'io.*' access in sandboxed Luau."},
        {"\\bos\\.[A-Za-z_]+", "SANDBOX_FORBIDDEN_OS", "Forbidden 'os.*' access in sandboxed Luau."},
        {"\\bpackage\\.[A-Za-z_]+", "SANDBOX_FORBIDDEN_PACKAGE", "Forbidden 'package.*' access in sandboxed Luau."},
        {"\\bdofile\\s*\\(", "SANDBOX_FORBIDDEN_DOFILE", "Forbidden 'dofile()' call in sandboxed Luau."},
        {"\\bloadfile\\s*\\(", "SANDBOX_FORBIDDEN_LOADFILE", "Forbidden 'loadfile()' call in sandboxed Luau."},
        {"\\bffi\\b", "SANDBOX_FORBIDDEN_FFI", "Forbidden native FFI reference in sandboxed Luau."}
    };

    std::istringstream iss(source);
    std::string lineText;
    int lineNo = 0;
    while (std::getline(iss, lineText)) {
        ++lineNo;
        auto trimmed = lineText.find_first_not_of(" \t");
        if (trimmed != std::string::npos && lineText.compare(trimmed, 2, "--") == 0) continue;
        for (const auto& r : kRules) {
            std::regex re(r.pattern);
            if (std::regex_search(lineText, re)) {
                outErrors.push_back({"", filename, lineNo, r.code, r.msg});
            }
        }
    }

    // 2. Compile check via Luau::compile + dry load
    Luau::CompileOptions opts{};
    opts.optimizationLevel = 0;
    opts.debugLevel = 1;
    const std::string bytecode = Luau::compile(source, opts);
    lua_State* L = luaL_newstate();
    int st = luau_load(L, ("@" + filename).c_str(), bytecode.data(), bytecode.size(), 0);
    if (st != LUA_OK) {
        const char* msg = lua_tostring(L, -1);
        std::string s = msg ? msg : "Luau compile error";
        outErrors.push_back({"", filename, ParseErrorLine(s), "LUAU_SYNTAX", s});
    }
    lua_close(L);

    return outErrors.empty();
}

bool LuauRuntime::RecordModFault(const std::filesystem::path& configDir, const ScriptError& err) {
    std::error_code ec;
    std::filesystem::create_directories(configDir, ec);
    const auto epochMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    nlohmann::ordered_json j = {
        {"mod_id", err.modId},
        {"file", err.file},
        {"line", err.line},
        {"code", err.code},
        {"message", err.message},
        {"timestamp_ms", epochMs}
    };
    std::ofstream ofs(configDir / "crash_guard.json", std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << j.dump(2) << "\n";
    return true;
}

bool LuauRuntime::LoadLastModFault(const std::filesystem::path& configDir, ScriptError& outErr) {
    std::ifstream ifs(configDir / "crash_guard.json", std::ios::binary);
    if (!ifs.is_open()) return false;
    try {
        nlohmann::json j;
        ifs >> j;
        outErr.modId = j.value("mod_id", "");
        outErr.file = j.value("file", "");
        outErr.line = j.value("line", 0);
        outErr.code = j.value("code", "");
        outErr.message = j.value("message", "");
        return !outErr.modId.empty();
    } catch (...) {
        return false;
    }
}

void LuauRuntime::ClearModFault(const std::filesystem::path& configDir) {
    std::error_code ec;
    std::filesystem::remove(configDir / "crash_guard.json", ec);
}

} // namespace opennexus
