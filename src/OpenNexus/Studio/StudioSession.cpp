#include "Studio/StudioSession.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <sstream>

namespace opennexus {

StudioSession::StudioSession() {
    entities.push_back({"player:leo", "player", 100.0, 100.0, {0.0f, 0.0f, 0.0f}, "active", 0});
    entities.push_back({"enemy:foot_ninja", "enemy", 80.0, 80.0, {4.0f, 0.0f, 2.0f}, "patrol", 0});
    hitboxes.push_back({"leo:slash_a", 4, 9, 15.0f, 0.9f, {0.0f, 1.0f, 1.0f}});
    WireLuauHost();
}

void StudioSession::WireLuauHost() {
    ScriptHostContext h;
    h.onLog = [this](const std::string& lvl, const std::string& modId, const std::string& msg) {
        Log("[" + lvl + ":" + modId + "] " + msg);
    };
    h.onRegisterPlayer = [this](const std::string& id, const std::string& name, const std::string& model) {
        return registries.RegisterCharacter({id, name, model, "", 100.0, 1.0, 1.0, false});
    };
    h.onPlayerCount = [this]() { return registries.Characters().size(); };
    h.onGetPlayerHp = [this](const std::string& id) {
        for (const auto& e : entities) if (e.id == id) return e.hp;
        return 0.0;
    };
    h.onSetPlayerHp = [this](const std::string& id, double hp) {
        for (auto& e : entities) if (e.id == id) e.hp = hp;
    };
    h.onRegisterEnemy = [this](const std::string& id, const std::string& name, double hp, bool isBoss) {
        return registries.RegisterEnemy({id, name, "", "", hp, 10.0, isBoss, false});
    };
    h.onSpawnEnemy = [this](const std::string& id, double x, double y, double z) {
        entities.push_back({id, "enemy", 100.0, 100.0, {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)}, "spawned", 0});
        return true;
    };
    h.onEnemyCount = [this]() { return registries.Enemies().size(); };
    h.onSetHitboxDamage = [this](const std::string& moveId, double dmg) {
        for (auto& hb : hitboxes) {
            if (hb.moveId == moveId) { hb.damage = static_cast<float>(dmg); return true; }
        }
        return false;
    };
    h.onSetDamageScale = [this](double s) { m_damageScale = s; };
    h.onGetDamageScale = [this]() { return m_damageScale; };
    h.onWarpStage = [this](const std::string& st) { debug.currentStage = st; return true; };
    h.onCurrentStage = [this]() { return debug.currentStage; };
    h.onNotify = [this](const std::string& t, const std::string& b) { Log("[notify] " + t + ": " + b); };
    luau.SetHostContext(std::move(h));
}

void StudioSession::Log(const std::string& line) {
    m_console.push_back(line);
    if (m_console.size() > 256) {
        m_console.erase(m_console.begin());
    }
}

std::string StudioSession::ExecuteCommandOrRepl(const std::string& input) {
    if (input.empty()) return "";
    Log("> " + input);

    std::istringstream iss(input);
    std::string cmd;
    iss >> cmd;

    if (cmd == "god") {
        debug.godMode = !debug.godMode;
        std::string r = std::string("god_mode = ") + (debug.godMode ? "true" : "false");
        Log(r);
        return r;
    }
    if (cmd == "warp") {
        std::string stage;
        iss >> stage;
        if (stage.empty()) return "Usage: warp <stage_id>";
        debug.currentStage = stage;
        std::string r = "Warped to " + stage;
        Log(r);
        return r;
    }
    if (cmd == "spawn") {
        std::string enemyId;
        float x = 0, y = 0, z = 0;
        iss >> enemyId >> x >> y >> z;
        if (enemyId.empty()) return "Usage: spawn <enemy_id> [x y z]";
        entities.push_back({enemyId, "enemy", 100.0, 100.0, {x, y, z}, "spawned", 0});
        std::string r = "Spawned " + enemyId;
        Log(r);
        return r;
    }
    if (cmd == "timescale") {
        float ts = 1.0f;
        if (iss >> ts) debug.timescale = ts;
        std::string r = "timescale = " + std::to_string(debug.timescale);
        Log(r);
        return r;
    }
    if (cmd == "reload") {
        std::string r = "Reload triggered (" + std::to_string(m_lastGoodLuau.size()) + " cached scripts).";
        Log(r);
        return r;
    }
    if (cmd == "lua") {
        std::string snippet;
        std::getline(iss, snippet);
        ScriptError se;
        if (!luau.ExecuteModScript("repl", "repl.luau", snippet, se)) {
            std::string r = "REPL error line " + std::to_string(se.line) + ": " + se.message;
            Log(r);
            return r;
        }
        Log("REPL OK");
        return "OK";
    }

    std::string r = "Unknown command: " + cmd;
    Log(r);
    return r;
}

bool StudioSession::HotReloadLuauFile(
    const std::string& modId,
    const std::filesystem::path& luauPath,
    std::string& outError) {
    std::ifstream ifs(luauPath, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Cannot open " + luauPath.string();
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    const std::string newSource = oss.str();

    std::vector<ScriptError> checkErrs;
    if (!LuauRuntime::CheckLuauSource(newSource, luauPath.filename().string(), checkErrs)) {
        outError = luauPath.filename().string() + ":" + std::to_string(checkErrs[0].line) + ": " + checkErrs[0].message;
        Log("[hot-reload FAIL] Keeping previous working version — " + outError);
        return false;
    }

    ScriptError runErr;
    if (!luau.ExecuteModScript(modId, luauPath.filename().string(), newSource, runErr)) {
        outError = luauPath.filename().string() + ":" + std::to_string(runErr.line) + ": " + runErr.message;
        Log("[hot-reload FAIL] Keeping previous working version — " + outError);
        return false;
    }

    m_lastGoodLuau[luauPath.string()] = newSource;
    Log("[hot-reload OK] " + luauPath.filename().string());
    return true;
}

bool StudioSession::SaveHitboxesToModJson(const std::filesystem::path& outPath, std::string& outError) const {
    nlohmann::ordered_json arr = nlohmann::ordered_json::array();
    for (const auto& h : hitboxes) {
        arr.push_back({
            {"move_id", h.moveId},
            {"start_frame", h.startFrame},
            {"end_frame", h.endFrame},
            {"damage", h.damage},
            {"radius", h.radius},
            {"offset", {h.offset[0], h.offset[1], h.offset[2]}}
        });
    }
    std::error_code ec;
    std::filesystem::create_directories(outPath.parent_path(), ec);
    std::ofstream ofs(outPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed saving hitboxes: " + outPath.string();
        return false;
    }
    ofs << nlohmann::ordered_json{{"hitboxes", arr}}.dump(2) << "\n";
    return true;
}

} // namespace opennexus
