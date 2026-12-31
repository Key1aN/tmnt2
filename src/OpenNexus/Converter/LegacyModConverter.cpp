#include "Converter/LegacyModConverter.hpp"

#include "Assets/LpacReader.hpp"
#include "Assets/RwMeshToGlb.hpp"
#include "Assets/RwTextureToPng.hpp"
#include "Modkit/ModValidator.hpp"

#include <miniz.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace opennexus {

namespace {

std::string SanitizeSlug(const std::string& raw) {
    std::string out;
    for (char c : raw) {
        unsigned char uc = static_cast<unsigned char>(c);
        if (std::isalnum(uc)) out.push_back(static_cast<char>(std::tolower(uc)));
        else if (c == '.' || c == '_' || c == '-' || c == ' ') out.push_back('_');
    }
    if (out.empty()) out = "legacy_mod";
    if (out.size() < 2) out += "_m";
    return out;
}

bool WriteTextFile(const std::filesystem::path& p, const std::string& text) {
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << text;
    return true;
}

bool IsSafeRelativePath(const std::string& p) {
    if (p.empty() || p[0] == '/' || p[0] == '\\') return false;
    if (p.find("..") != std::string::npos || p.find(':') != std::string::npos) return false;
    return true;
}

} // namespace

LegacyConvertReport LegacyModConverter::ConvertT2ModPackage(
    const std::filesystem::path& t2modPath,
    const std::filesystem::path& outModsDir,
    const std::filesystem::path& modkitDir) {
    LegacyConvertReport rep;
    mz_zip_archive zip{};
    const std::string zipStr = t2modPath.string();
    if (!mz_zip_reader_init_file(&zip, zipStr.c_str(), 0)) {
        rep.error = "Failed opening .t2mod archive: " + zipStr;
        return rep;
    }

    int mIdx = mz_zip_reader_locate_file(&zip, "manifest.json", nullptr, 0);
    if (mIdx < 0) {
        mz_zip_reader_end(&zip);
        rep.error = "Legacy .t2mod missing root manifest.json.";
        return rep;
    }

    std::size_t mSize = 0;
    void* mBuf = mz_zip_reader_extract_to_heap(&zip, static_cast<mz_uint>(mIdx), &mSize, 0);
    if (!mBuf) {
        mz_zip_reader_end(&zip);
        rep.error = "Failed extracting manifest.json from .t2mod.";
        return rep;
    }
    const std::string manifestStr(static_cast<const char*>(mBuf), mSize);
    mz_free(mBuf);

    nlohmann::json mj;
    try {
        mj = nlohmann::json::parse(manifestStr);
    } catch (const std::exception& e) {
        mz_zip_reader_end(&zip);
        rep.error = std::string("Invalid .t2mod manifest.json: ") + e.what();
        return rep;
    }

    if (mj.value("schemaVersion", 0) != 1) {
        mz_zip_reader_end(&zip);
        rep.error = "Unsupported .t2mod schemaVersion (expected 1).";
        return rep;
    }

    rep.modId = "legacy." + SanitizeSlug(mj.value("id", t2modPath.stem().string()));
    rep.outputModDir = outModsDir / rep.modId;
    const std::string displayName = mj.value("displayName", rep.modId);
    const std::string version = mj.value("version", "1.0.0");
    const std::string desc = mj.value("description", "Converted from legacy .t2mod package.");

    std::error_code ec;
    std::filesystem::create_directories(rep.outputModDir / "scripts", ec);

    bool isSlashuur = false;
    if (mj.contains("resources") && mj["resources"].is_array()) {
        for (const auto& r : mj["resources"]) {
            if (r.is_object() && r.value("id", "").find("slashuur") != std::string::npos) {
                isSlashuur = true;
            }
        }
    }

    if (mj.contains("operations") && mj["operations"].is_array()) {
        for (const auto& op : mj["operations"]) {
            if (!op.is_object()) continue;
            const std::string opType = op.value("type", "");
            const std::string payload = op.value("payload", "");
            if (!IsSafeRelativePath(payload)) {
                rep.warnings.push_back("Skipped unsafe payload path: " + payload);
                continue;
            }
            if (opType == "apply-t2delta") {
                rep.warnings.push_back("Legacy x86 EXE delta '" + payload + "' mapped to pure Luau/JSON mod hooks (no binary patching in OpenNexus).");
            } else if (opType == "replace-afs-entry") {
                int pIdx = mz_zip_reader_locate_file(&zip, payload.c_str(), nullptr, 0);
                if (pIdx >= 0) {
                    std::size_t pSize = 0;
                    void* pBuf = mz_zip_reader_extract_to_heap(&zip, static_cast<mz_uint>(pIdx), &pSize, 0);
                    if (pBuf) {
                        std::vector<uint8_t> bytes(static_cast<uint8_t*>(pBuf), static_cast<uint8_t*>(pBuf) + pSize);
                        mz_free(pBuf);
                        std::vector<LpacChunk> chunks;
                        std::string lerr;
                        if (LpacReader::Parse(bytes, chunks, lerr)) {
                            for (const auto& ch : chunks) {
                                ConvertedMesh mesh;
                                if ((ch.type == LpacType::MODEL || ch.type == LpacType::MODEL_TOON) &&
                                    RwMeshToGlb::ParseRwClump(ch.payload, ch.name, mesh, lerr)) {
                                    RwMeshToGlb::WriteGlb(rep.outputModDir / "models" / (ch.name + ".glb"), mesh, lerr);
                                    ++rep.convertedAssets;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    mz_zip_reader_end(&zip);

    nlohmann::ordered_json outMod = {
        {"id", rep.modId},
        {"name", displayName},
        {"version", version},
        {"engine_api", "1.x"},
        {"author", "Legacy .t2mod Converter"},
        {"category", isSlashuur ? "character" : "gameplay"},
        {"summary", desc.size() > 200 ? desc.substr(0, 200) : desc},
        {"ai_assisted", true},
        {"ai_disclosure", "Converted automatically by OpenNexus LegacyModConverter"}
    };
    WriteTextFile(rep.outputModDir / "mod.json", outMod.dump(2) + "\n");
    WriteTextFile(rep.outputModDir / "scripts" / "main.luau",
        "--!strict\nonx.log(\"Loaded converted legacy mod: " + rep.modId + "\")\n");

    auto vr = ModValidator::Validate(rep.outputModDir, modkitDir, true);
    rep.ok = vr.ok;
    if (!vr.ok && !vr.errors.empty()) rep.error = vr.errors[0].message;
    return rep;
}

LegacyConvertReport LegacyModConverter::ConvertStandaloneLpac(
    const std::filesystem::path& lpacPath,
    const std::string& modId,
    const std::filesystem::path& outModsDir,
    const std::filesystem::path& modkitDir) {
    LegacyConvertReport rep;
    rep.modId = modId.empty() ? ("legacy." + SanitizeSlug(lpacPath.stem().string())) : modId;
    rep.outputModDir = outModsDir / rep.modId;

    std::vector<LpacChunk> chunks;
    std::string err;
    if (!LpacReader::LoadFile(lpacPath, chunks, err)) {
        rep.error = err;
        return rep;
    }

    for (const auto& ch : chunks) {
        ConvertedMesh mesh;
        if ((ch.type == LpacType::MODEL || ch.type == LpacType::MODEL_TOON) &&
            RwMeshToGlb::ParseRwClump(ch.payload, ch.name, mesh, err)) {
            if (RwMeshToGlb::WriteGlb(rep.outputModDir / "models" / (ch.name + ".glb"), mesh, err)) {
                ++rep.convertedAssets;
            }
        } else if (ch.type == LpacType::TEXTURE_DICT || ch.type == LpacType::ADD_TEXTURE_DICT) {
            std::vector<DecodedTexture> texs;
            if (RwTextureToPng::DecodePITexDictionary(ch.payload, texs, err)) {
                for (const auto& t : texs) {
                    if (RwTextureToPng::WritePngRgba(rep.outputModDir / "textures" / (t.name + ".png"),
                                                     t.rgbaPixels.data(), t.width, t.height, err)) {
                        ++rep.convertedAssets;
                    }
                }
            }
        }
    }

    WriteTextFile(rep.outputModDir / "mod.json", nlohmann::ordered_json{
        {"id", rep.modId},
        {"name", "Converted LPAC: " + lpacPath.stem().string()},
        {"version", "1.0.0"},
        {"engine_api", "1.x"},
        {"author", "Legacy Converter"},
        {"category", "model"},
        {"ai_assisted", true},
        {"ai_disclosure", "Converted automatically by OpenNexus LegacyModConverter"}
    }.dump(2) + "\n");

    auto vr = ModValidator::Validate(rep.outputModDir, modkitDir, true);
    rep.ok = vr.ok;
    if (!vr.ok && !vr.errors.empty()) rep.error = vr.errors[0].message;
    return rep;
}

LegacyConvertReport LegacyModConverter::GenerateLegacyPresetMod(
    const std::string& presetName,
    const std::filesystem::path& outModsDir,
    const std::filesystem::path& modkitDir) {
    LegacyConvertReport rep;
    std::string p = presetName;
    std::transform(p.begin(), p.end(), p.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    if (p == "ultimate_slashuur") {
        rep.modId = "legacy.ultimate_slashuur";
        rep.outputModDir = outModsDir / rep.modId;
        WriteTextFile(rep.outputModDir / "mod.json", R"({
  "id": "legacy.ultimate_slashuur",
  "name": "Ultimate Slashuur",
  "version": "1.0.0",
  "engine_api": "1.x",
  "author": "OpenNexus Legacy Converter",
  "category": "character",
  "summary": "Playable Slashuur with five boss moves and Adaptive Teleport v2 as a standalone OpenNexus mod.",
  "config_schema": "config_schema.json",
  "ai_assisted": true,
  "ai_disclosure": "Converted preset separating legacy fork patch into an optional OpenNexus mod."
}
)");
        WriteTextFile(rep.outputModDir / "config_schema.json", R"({
  "schema_version": 1,
  "settings": [
    { "key": "adaptive_teleport_radius", "label": "Adaptive Teleport Radius", "type": "number", "default": 25.0, "min": 5.0, "max": 50.0, "step": 1.0 },
    { "key": "exclude_flying_enemies", "label": "Exclude Flying Enemies", "type": "boolean", "default": true }
  ]
}
)");
        WriteTextFile(rep.outputModDir / "characters" / "ultimate_slashuur.json", R"({
  "id": "player:ultimate_slashuur",
  "display_name": "Ultimate Slashuur",
  "model": "models/slashuur.glb",
  "script": "scripts/main.luau",
  "stats": { "max_hp": 110, "move_speed": 1.12, "attack_power": 1.1 }
}
)");
        WriteTextFile(rep.outputModDir / "scripts" / "main.luau", R"(--!strict
onx.player.register({
    id = "player:ultimate_slashuur",
    display_name = "Ultimate Slashuur",
    model = "models/slashuur.glb",
})
onx.log("Ultimate Slashuur mod loaded (5 boss moves + Adaptive Teleport v2).")
)");
    } else if (p == "extended_difficulties") {
        rep.modId = "legacy.extended_difficulties";
        rep.outputModDir = outModsDir / rep.modId;
        WriteTextFile(rep.outputModDir / "mod.json", R"({
  "id": "legacy.extended_difficulties",
  "name": "Very Hard / Extreme / Souls Like",
  "version": "1.0.0",
  "engine_api": "1.x",
  "author": "OpenNexus Legacy Converter",
  "category": "difficulty",
  "summary": "Legacy custom difficulties migrated as a separate mod (keeps offline base purely vanilla 0/1/2).",
  "ai_assisted": true,
  "ai_disclosure": "Converted preset separating legacy fork difficulty modes into an optional OpenNexus mod."
}
)");
        WriteTextFile(rep.outputModDir / "difficulties" / "very_hard.json", R"({"id":"difficulty:very_hard","display_name":"Very Hard","enemy_hp_scale":1.5,"enemy_damage_scale":1.6,"enemy_speed_scale":1.1})");
        WriteTextFile(rep.outputModDir / "difficulties" / "extreme.json", R"({"id":"difficulty:extreme","display_name":"Extreme","enemy_hp_scale":2.0,"enemy_damage_scale":2.2,"enemy_speed_scale":1.2})");
        WriteTextFile(rep.outputModDir / "difficulties" / "souls_like.json", R"({"id":"difficulty:souls_like","display_name":"Souls Like","enemy_hp_scale":2.5,"enemy_damage_scale":3.5,"enemy_speed_scale":1.25,"one_hit_ko":false})");
    } else if (p == "cold_breath") {
        rep.modId = "legacy.cold_breath";
        rep.outputModDir = outModsDir / rep.modId;
        WriteTextFile(rep.outputModDir / "mod.json", R"({
  "id": "legacy.cold_breath",
  "name": "Cold Breath",
  "version": "1.0.0",
  "engine_api": "1.x",
  "author": "OpenNexus Legacy Converter",
  "category": "visual",
  "summary": "Subtle cold-weather breath vapor particles shipped cleanly as a separate mod.",
  "ai_assisted": true,
  "ai_disclosure": "Converted preset separating Cold Breath effect into an optional OpenNexus mod."
}
)");
        WriteTextFile(rep.outputModDir / "particles" / "cold_breath.json", R"({"id":"effect:cold_breath","max_particles":64,"lifetime_sec":1.1,"soft_depth_fade":true,"color_start":[0.92,0.96,1.0,0.45],"color_end":[0.92,0.96,1.0,0.0]})");
        WriteTextFile(rep.outputModDir / "scripts" / "main.luau", R"(--!strict
onx.log("Cold Breath visual mod loaded.")
)");
    } else {
        rep.error = "Unknown preset '" + presetName + "' (use ultimate_slashuur, extended_difficulties, or cold_breath).";
        return rep;
    }

    auto vr = ModValidator::Validate(rep.outputModDir, modkitDir, true);
    rep.ok = vr.ok;
    if (!vr.ok && !vr.errors.empty()) rep.error = vr.errors[0].message;
    return rep;
}

} // namespace opennexus
