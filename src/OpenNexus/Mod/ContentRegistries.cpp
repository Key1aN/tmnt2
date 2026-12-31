#include "Mod/ContentRegistries.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace opennexus {

ContentRegistries::ContentRegistries() {
    SeedVanillaBaseline();
}

void ContentRegistries::ClearToVanilla() {
    m_characters.clear();
    m_enemies.clear();
    m_difficulties.clear();
    m_stages.clear();
    m_shaders.clear();
    SeedVanillaBaseline();
}

void ContentRegistries::SeedVanillaBaseline() {
    // Pure 2004 vanilla roster (8 retail slots, extensible indefinitely by mods).
    const std::pair<const char*, const char*> kChars[] = {
        {"player:leo", "Leonardo"},
        {"player:raph", "Raphael"},
        {"player:mike", "Michelangelo"},
        {"player:don", "Donatello"},
        {"player:casey", "Casey Jones"},
        {"player:karai", "Karai"},
        {"player:splinter", "Splinter"},
        {"player:slashuur", "Slashuur"}
    };
    for (const auto& [id, name] : kChars) {
        m_characters[id] = {id, name, "", "", 100.0, 1.0, 1.0, true};
    }

    // Pure 2004 vanilla difficulties (0 / 1 / 2 ONLY).
    m_difficulties["difficulty:easy"]   = {"difficulty:easy", "Easy", 0.75, 0.7, 0.9, 1.2, false, true};
    m_difficulties["difficulty:normal"] = {"difficulty:normal", "Normal", 1.0, 1.0, 1.0, 1.0, false, true};
    m_difficulties["difficulty:hard"]   = {"difficulty:hard", "Hard", 1.4, 1.35, 1.1, 0.9, false, true};

    // Representative vanilla enemy archetypes.
    m_enemies["enemy:foot_ninja"] = {"enemy:foot_ninja", "Foot Ninja", "", "", 80.0, 8.0, false, true};
    m_enemies["enemy:mouser"]     = {"enemy:mouser", "Mouser", "", "", 40.0, 5.0, false, true};
    m_enemies["enemy:shredder"]   = {"enemy:shredder", "Shredder", "", "", 500.0, 18.0, true, true};
    m_enemies["enemy:utrom"]      = {"enemy:utrom", "Utrom Guardian", "", "", 160.0, 12.0, false, true};
}

bool ContentRegistries::RegisterCharacter(const CharacterDef& def) {
    if (def.id.rfind("player:", 0) != 0) return false;
    m_characters[def.id] = def;
    return true;
}

bool ContentRegistries::RegisterEnemy(const EnemyDef& def) {
    if (def.id.rfind("enemy:", 0) != 0) return false;
    m_enemies[def.id] = def;
    return true;
}

bool ContentRegistries::RegisterDifficulty(const DifficultyDef& def) {
    if (def.id.rfind("difficulty:", 0) != 0) return false;
    m_difficulties[def.id] = def;
    return true;
}

bool ContentRegistries::RegisterStage(const StageDef& def) {
    if (def.id.rfind("stage:", 0) != 0) return false;
    m_stages[def.id] = def;
    return true;
}

bool ContentRegistries::RegisterShader(const ShaderDef& def) {
    if (def.id.rfind("shader:", 0) != 0) return false;
    m_shaders[def.id] = def;
    return true;
}

void ContentRegistries::LoadFromVfs(const VirtualFileSystem& vfs, std::vector<JsonFieldConflict>& outConflicts) {
    (void)outConflicts;
    auto ingest = [&](const std::string& prefix, auto&& fn) {
        std::string err;
        for (const auto& path : vfs.ListFiles(prefix)) {
            if (path.size() < 5 || path.substr(path.size() - 5) != ".json") continue;
            auto txt = vfs.ReadTextFile(path, err);
            if (!txt) continue;
            try {
                auto j = nlohmann::json::parse(*txt);
                fn(path, j);
            } catch (...) {}
        }
    };

    ingest("characters/", [&](const std::string&, const nlohmann::json& j) {
        if (!j.contains("id") || !j.contains("display_name")) return;
        CharacterDef d;
        d.id = j["id"].get<std::string>();
        d.displayName = j["display_name"].get<std::string>();
        d.model = j.value("model", "");
        d.script = j.value("script", "");
        if (j.contains("stats") && j["stats"].is_object()) {
            d.maxHp = j["stats"].value("max_hp", 100.0);
            d.moveSpeed = j["stats"].value("move_speed", 1.0);
            d.attackPower = j["stats"].value("attack_power", 1.0);
        }
        RegisterCharacter(d);
    });

    ingest("enemies/", [&](const std::string&, const nlohmann::json& j) {
        if (!j.contains("id") || !j.contains("display_name")) return;
        EnemyDef d;
        d.id = j["id"].get<std::string>();
        d.displayName = j["display_name"].get<std::string>();
        d.model = j.value("model", "");
        d.script = j.value("script", "");
        d.hp = j.value("hp", 100.0);
        d.damage = j.value("damage", 10.0);
        d.isBoss = j.value("is_boss", false);
        RegisterEnemy(d);
    });

    ingest("difficulties/", [&](const std::string&, const nlohmann::json& j) {
        if (!j.contains("id") || !j.contains("display_name")) return;
        DifficultyDef d;
        d.id = j["id"].get<std::string>();
        d.displayName = j["display_name"].get<std::string>();
        d.enemyHpScale = j.value("enemy_hp_scale", 1.0);
        d.enemyDamageScale = j.value("enemy_damage_scale", 1.0);
        d.enemySpeedScale = j.value("enemy_speed_scale", 1.0);
        d.playerDamageScale = j.value("player_damage_scale", 1.0);
        d.oneHitKo = j.value("one_hit_ko", false);
        RegisterDifficulty(d);
    });

    ingest("levels/", [&](const std::string& p, const nlohmann::json& j) {
        if (!j.contains("id") || !j.contains("name")) return;
        StageDef d;
        d.id = j["id"].get<std::string>();
        d.displayName = j["name"].get<std::string>();
        d.file = p;
        d.isCustom = true;
        RegisterStage(d);
    });
}

bool ContentRegistries::HasId(const std::string& stableId) const {
    return m_characters.count(stableId) || m_enemies.count(stableId) ||
           m_difficulties.count(stableId) || m_stages.count(stableId) ||
           m_shaders.count(stableId);
}

} // namespace opennexus
