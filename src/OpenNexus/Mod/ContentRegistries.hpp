#pragma once

#include "Mod/JsonPatcher.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace opennexus {

struct CharacterDef {
    std::string id;
    std::string displayName;
    std::string model;
    std::string script;
    double maxHp = 100.0;
    double moveSpeed = 1.0;
    double attackPower = 1.0;
    bool isVanilla = false;
};

struct EnemyDef {
    std::string id;
    std::string displayName;
    std::string model;
    std::string script;
    double hp = 100.0;
    double damage = 10.0;
    bool isBoss = false;
    bool isVanilla = false;
};

struct DifficultyDef {
    std::string id;
    std::string displayName;
    double enemyHpScale = 1.0;
    double enemyDamageScale = 1.0;
    double enemySpeedScale = 1.0;
    double playerDamageScale = 1.0;
    bool oneHitKo = false;
    bool isVanilla = false;
};

struct StageDef {
    std::string id;
    std::string displayName;
    std::string file;
    bool isCustom = false;
};

struct ShaderDef {
    std::string id;
    std::string vertPath;
    std::string fragPath;
};

class ContentRegistries {
public:
    ContentRegistries();

    void SeedVanillaBaseline();
    void ClearToVanilla();

    bool RegisterCharacter(const CharacterDef& def);
    bool RegisterEnemy(const EnemyDef& def);
    bool RegisterDifficulty(const DifficultyDef& def);
    bool RegisterStage(const StageDef& def);
    bool RegisterShader(const ShaderDef& def);

    void LoadFromVfs(const VirtualFileSystem& vfs, std::vector<JsonFieldConflict>& outConflicts);

    const std::unordered_map<std::string, CharacterDef>& Characters() const { return m_characters; }
    const std::unordered_map<std::string, EnemyDef>& Enemies() const { return m_enemies; }
    const std::unordered_map<std::string, DifficultyDef>& Difficulties() const { return m_difficulties; }
    const std::unordered_map<std::string, StageDef>& Stages() const { return m_stages; }
    const std::unordered_map<std::string, ShaderDef>& Shaders() const { return m_shaders; }

    bool HasId(const std::string& stableId) const;

private:
    std::unordered_map<std::string, CharacterDef> m_characters;
    std::unordered_map<std::string, EnemyDef> m_enemies;
    std::unordered_map<std::string, DifficultyDef> m_difficulties;
    std::unordered_map<std::string, StageDef> m_stages;
    std::unordered_map<std::string, ShaderDef> m_shaders;
};

} // namespace opennexus
