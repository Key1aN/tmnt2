#pragma once

#include "Collision/BvhCollider.hpp"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

enum class ModularPieceKind {
    Wall, Floor, Platform, Pillar, Ramp, Stairs, Archway, Cube
};

enum class PieceCollisionMode {
    SolidMesh, Box, DecorationOnly
};

struct ModularPiece {
    std::string id;
    ModularPieceKind kind = ModularPieceKind::Floor;
    std::array<float, 3> pos{0.0f, 0.0f, 0.0f};
    std::array<float, 3> rotDeg{0.0f, 0.0f, 0.0f};
    std::array<float, 3> scale{4.0f, 1.0f, 4.0f};
    std::string texture = "default_tile";
    std::array<float, 2> uvTiling{1.0f, 1.0f};
    PieceCollisionMode collision = PieceCollisionMode::Box;
    std::string surfaceTag = "grass";
};

struct CutoutVolume {
    std::string id;
    std::array<float, 3> bmin{0.0f, 0.0f, 0.0f};
    std::array<float, 3> bmax{1.0f, 1.0f, 1.0f};
};

struct LevelSpawn {
    std::string id;
    std::string entityId;
    std::array<float, 3> pos{0.0f, 1.0f, 0.0f};
};

struct LevelGimmick {
    std::string id;
    std::string kind; // breakable_crate, explosive_barrel, healing_pizza, switch_panel, elevator, moving_platform, wave_barrier
    std::array<float, 3> pos{0.0f, 0.0f, 0.0f};
};

struct LevelWaveTrigger {
    std::string id;
    std::array<float, 3> center{0.0f, 0.0f, 0.0f};
    float radius = 5.0f;
    std::vector<std::string> enemyIds;
    std::string luauHook;
};

struct LevelAtmosphere {
    std::string bgmId = "bgm_arena";
    std::string weather = "none";
    bool fogEnabled = true;
    std::array<float, 3> lightDir{-0.4f, -0.8f, -0.3f};
    std::array<float, 3> skyColor{0.45f, 0.55f, 0.72f};
    std::array<float, 3> groundColor{0.20f, 0.22f, 0.24f};
};

struct LevelDocument {
    std::string id = "stage:custom_arena";
    std::string name = "Custom Arena";
    std::string baseArena = "empty_battle_nexus";
    std::vector<ModularPiece> pieces;
    std::vector<std::size_t> hiddenTriangles;
    std::vector<CutoutVolume> cutoutVolumes;
    std::vector<LevelSpawn> playerSpawns;
    std::vector<LevelSpawn> enemySpawns;
    std::vector<LevelWaveTrigger> waveTriggers;
    std::vector<LevelGimmick> gimmicks;
    LevelAtmosphere atmosphere;

    std::string ToJsonString() const;
    static bool FromJsonString(const std::string& jsonText, LevelDocument& out, std::string& outError);
};

class LevelBuilderEngine {
public:
    LevelDocument doc;

    void PushUndoSnapshot();
    bool Undo();
    bool Redo();

    void AddPiece(const ModularPiece& piece);
    void AddCutout(const CutoutVolume& vol);
    void CopyBlueprint(const std::vector<std::size_t>& pieceIndices);
    void PasteBlueprint(const std::array<float, 3>& offset);

    // Bakes modular pieces + base stage minus CutoutVolumes/hiddenTriangles into a live BvhCollider.
    BvhCollider BuildPlaytestBvh(const BvhCollider* baseStageBvh = nullptr) const;

    // Saves as a shareable OpenNexus mod that passes opennexus-check with 0 errors.
    bool ExportAsMod(
        const std::filesystem::path& modsDir,
        const std::string& modId,
        bool aiAssisted,
        const std::string& aiDisclosure,
        std::filesystem::path& outModDir,
        std::string& outError) const;

private:
    std::vector<LevelDocument> m_undoStack;
    std::vector<LevelDocument> m_redoStack;
    std::vector<ModularPiece> m_clipboard;
};

} // namespace opennexus
