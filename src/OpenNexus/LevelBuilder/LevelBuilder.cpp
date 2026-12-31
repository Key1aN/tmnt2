#include "LevelBuilder/LevelBuilder.hpp"

#include <nlohmann/json.hpp>

#include <fstream>

namespace opennexus {

namespace {

const char* KindStr(ModularPieceKind k) {
    switch (k) {
    case ModularPieceKind::Wall:     return "wall";
    case ModularPieceKind::Floor:    return "floor";
    case ModularPieceKind::Platform: return "platform";
    case ModularPieceKind::Pillar:   return "pillar";
    case ModularPieceKind::Ramp:     return "ramp";
    case ModularPieceKind::Stairs:   return "stairs";
    case ModularPieceKind::Archway:  return "archway";
    case ModularPieceKind::Cube:     return "cube";
    }
    return "cube";
}

ModularPieceKind ParseKind(const std::string& s) {
    if (s == "wall") return ModularPieceKind::Wall;
    if (s == "floor") return ModularPieceKind::Floor;
    if (s == "platform") return ModularPieceKind::Platform;
    if (s == "pillar") return ModularPieceKind::Pillar;
    if (s == "ramp") return ModularPieceKind::Ramp;
    if (s == "stairs") return ModularPieceKind::Stairs;
    if (s == "archway") return ModularPieceKind::Archway;
    return ModularPieceKind::Cube;
}

bool PointInAabb(const RwV3d& p, const CutoutVolume& c) {
    return p.x >= c.bmin[0] && p.x <= c.bmax[0] &&
           p.y >= c.bmin[1] && p.y <= c.bmax[1] &&
           p.z >= c.bmin[2] && p.z <= c.bmax[2];
}

void AppendBoxTriangles(const ModularPiece& p, std::vector<BvhTriangle>& out) {
    if (p.collision == PieceCollisionMode::DecorationOnly) return;
    const float hx = p.scale[0] * 0.5f;
    const float hy = p.scale[1] * 0.5f;
    const float hz = p.scale[2] * 0.5f;
    const float cx = p.pos[0], cy = p.pos[1], cz = p.pos[2];

    const RwV3d c[8] = {
        {cx - hx, cy - hy, cz - hz}, {cx + hx, cy - hy, cz - hz},
        {cx + hx, cy + hy, cz - hz}, {cx - hx, cy + hy, cz - hz},
        {cx - hx, cy - hy, cz + hz}, {cx + hx, cy - hy, cz + hz},
        {cx + hx, cy + hy, cz + hz}, {cx - hx, cy + hy, cz + hz},
    };
    const SurfaceAttribute attr = SurfaceAttributeFromMaterialName(p.surfaceTag);
    auto pushFace = [&](int a, int b, int d, int e, const RwV3d& n) {
        out.push_back({c[a], c[b], c[d], n, {255, 255, 255, 255}, p.surfaceTag, attr});
        out.push_back({c[a], c[d], c[e], n, {255, 255, 255, 255}, p.surfaceTag, attr});
    };
    pushFace(3, 2, 6, 7, {0, 1, 0});   // top
    pushFace(0, 4, 5, 1, {0, -1, 0});  // bottom
    pushFace(4, 5, 6, 7, {0, 0, 1});   // +Z
    pushFace(1, 0, 3, 2, {0, 0, -1});  // -Z
    pushFace(5, 1, 2, 6, {1, 0, 0});   // +X
    pushFace(0, 4, 7, 3, {-1, 0, 0});  // -X
}

} // namespace

std::string LevelDocument::ToJsonString() const {
    nlohmann::ordered_json pcs = nlohmann::ordered_json::array();
    for (const auto& p : pieces) {
        pcs.push_back({
            {"id", p.id}, {"kind", KindStr(p.kind)},
            {"pos", {p.pos[0], p.pos[1], p.pos[2]}},
            {"rot_deg", {p.rotDeg[0], p.rotDeg[1], p.rotDeg[2]}},
            {"scale", {p.scale[0], p.scale[1], p.scale[2]}},
            {"texture", p.texture},
            {"uv_tiling", {p.uvTiling[0], p.uvTiling[1]}},
            {"collision", p.collision == PieceCollisionMode::DecorationOnly ? "none" : "box"},
            {"surface_tag", p.surfaceTag}
        });
    }
    nlohmann::ordered_json cuts = nlohmann::ordered_json::array();
    for (const auto& c : cutoutVolumes) {
        cuts.push_back({{"id", c.id}, {"min", {c.bmin[0], c.bmin[1], c.bmin[2]}}, {"max", {c.bmax[0], c.bmax[1], c.bmax[2]}}});
    }
    nlohmann::ordered_json ps = nlohmann::ordered_json::array();
    for (const auto& s : playerSpawns) ps.push_back({{"id", s.id}, {"entity_id", s.entityId}, {"pos", {s.pos[0], s.pos[1], s.pos[2]}}});
    nlohmann::ordered_json es = nlohmann::ordered_json::array();
    for (const auto& s : enemySpawns) es.push_back({{"id", s.id}, {"entity_id", s.entityId}, {"pos", {s.pos[0], s.pos[1], s.pos[2]}}});
    nlohmann::ordered_json gm = nlohmann::ordered_json::array();
    for (const auto& g : gimmicks) gm.push_back({{"id", g.id}, {"kind", g.kind}, {"pos", {g.pos[0], g.pos[1], g.pos[2]}}});
    nlohmann::ordered_json wt = nlohmann::ordered_json::array();
    for (const auto& w : waveTriggers) {
        wt.push_back({{"id", w.id}, {"center", {w.center[0], w.center[1], w.center[2]}}, {"radius", w.radius}, {"enemies", w.enemyIds}, {"luau_hook", w.luauHook}});
    }

    nlohmann::ordered_json j = {
        {"schema_version", 1},
        {"id", id},
        {"name", name},
        {"base_arena", baseArena},
        {"pieces", pcs},
        {"hidden_triangles", hiddenTriangles},
        {"cutout_volumes", cuts},
        {"player_spawns", ps},
        {"enemy_spawns", es},
        {"wave_triggers", wt},
        {"gimmicks", gm},
        {"atmosphere", {
            {"bgm_id", atmosphere.bgmId},
            {"weather", atmosphere.weather},
            {"fog_enabled", atmosphere.fogEnabled},
            {"light_dir", {atmosphere.lightDir[0], atmosphere.lightDir[1], atmosphere.lightDir[2]}},
            {"sky_color", {atmosphere.skyColor[0], atmosphere.skyColor[1], atmosphere.skyColor[2]}},
            {"ground_color", {atmosphere.groundColor[0], atmosphere.groundColor[1], atmosphere.groundColor[2]}}
        }}
    };
    return j.dump(2) + "\n";
}

bool LevelDocument::FromJsonString(const std::string& jsonText, LevelDocument& out, std::string& outError) {
    out = {};
    try {
        auto j = nlohmann::json::parse(jsonText);
        out.id = j.value("id", "stage:custom");
        out.name = j.value("name", "Custom Level");
        out.baseArena = j.value("base_arena", "empty_battle_nexus");
        if (j.contains("pieces") && j["pieces"].is_array()) {
            for (const auto& pj : j["pieces"]) {
                ModularPiece p;
                p.id = pj.value("id", "piece");
                p.kind = ParseKind(pj.value("kind", "cube"));
                p.surfaceTag = pj.value("surface_tag", "grass");
                p.texture = pj.value("texture", "default_tile");
                if (pj.contains("pos") && pj["pos"].size() == 3) {
                    p.pos = {pj["pos"][0], pj["pos"][1], pj["pos"][2]};
                }
                if (pj.contains("scale") && pj["scale"].size() == 3) {
                    p.scale = {pj["scale"][0], pj["scale"][1], pj["scale"][2]};
                }
                out.pieces.push_back(std::move(p));
            }
        }
        return true;
    } catch (const std::exception& e) {
        outError = std::string("Invalid level JSON: ") + e.what();
        return false;
    }
}

void LevelBuilderEngine::PushUndoSnapshot() {
    m_undoStack.push_back(doc);
    m_redoStack.clear();
}

bool LevelBuilderEngine::Undo() {
    if (m_undoStack.empty()) return false;
    m_redoStack.push_back(doc);
    doc = m_undoStack.back();
    m_undoStack.pop_back();
    return true;
}

bool LevelBuilderEngine::Redo() {
    if (m_redoStack.empty()) return false;
    m_undoStack.push_back(doc);
    doc = m_redoStack.back();
    m_redoStack.pop_back();
    return true;
}

void LevelBuilderEngine::AddPiece(const ModularPiece& piece) {
    PushUndoSnapshot();
    doc.pieces.push_back(piece);
}

void LevelBuilderEngine::AddCutout(const CutoutVolume& vol) {
    PushUndoSnapshot();
    doc.cutoutVolumes.push_back(vol);
}

void LevelBuilderEngine::CopyBlueprint(const std::vector<std::size_t>& pieceIndices) {
    m_clipboard.clear();
    for (std::size_t idx : pieceIndices) {
        if (idx < doc.pieces.size()) m_clipboard.push_back(doc.pieces[idx]);
    }
}

void LevelBuilderEngine::PasteBlueprint(const std::array<float, 3>& offset) {
    if (m_clipboard.empty()) return;
    PushUndoSnapshot();
    for (auto p : m_clipboard) {
        p.id += "_copy";
        p.pos[0] += offset[0];
        p.pos[1] += offset[1];
        p.pos[2] += offset[2];
        doc.pieces.push_back(std::move(p));
    }
}

BvhCollider LevelBuilderEngine::BuildPlaytestBvh(const BvhCollider* baseStageBvh) const {
    std::vector<BvhTriangle> tris;
    if (baseStageBvh) {
        const auto& baseTris = baseStageBvh->Triangles();
        for (std::size_t i = 0; i < baseTris.size(); ++i) {
            bool hidden = false;
            for (std::size_t hi : doc.hiddenTriangles) {
                if (hi == i) { hidden = true; break; }
            }
            if (hidden) continue;
            const auto& t = baseTris[i];
            const RwV3d centroid{(t.v0.x + t.v1.x + t.v2.x) / 3.0f,
                                 (t.v0.y + t.v1.y + t.v2.y) / 3.0f,
                                 (t.v0.z + t.v1.z + t.v2.z) / 3.0f};
            bool cut = false;
            for (const auto& c : doc.cutoutVolumes) {
                if (PointInAabb(centroid, c)) { cut = true; break; }
            }
            if (!cut) tris.push_back(t);
        }
    }
    for (const auto& p : doc.pieces) {
        AppendBoxTriangles(p, tris);
    }
    BvhCollider bvh;
    bvh.Build(std::move(tris));
    return bvh;
}

bool LevelBuilderEngine::ExportAsMod(
    const std::filesystem::path& modsDir,
    const std::string& modId,
    bool aiAssisted,
    const std::string& aiDisclosure,
    std::filesystem::path& outModDir,
    std::string& outError) const {
    std::error_code ec;
    outModDir = modsDir / modId;
    std::filesystem::create_directories(outModDir / "levels", ec);
    if (ec) { outError = ec.message(); return false; }

    nlohmann::ordered_json mj = {
        {"id", modId},
        {"name", doc.name},
        {"version", "1.0.0"},
        {"engine_api", "1.x"},
        {"author", "Level Builder"},
        {"category", "stage"},
        {"ai_assisted", aiAssisted},
        {"ai_disclosure", aiDisclosure}
    };
    {
        std::ofstream ofs(outModDir / "mod.json", std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) { outError = "Failed writing mod.json"; return false; }
        ofs << mj.dump(2) << "\n";
    }
    {
        std::ofstream ofs(outModDir / "levels" / (modId + ".level.json"), std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) { outError = "Failed writing level JSON"; return false; }
        ofs << doc.ToJsonString();
    }
    return true;
}

} // namespace opennexus
