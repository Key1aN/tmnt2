#include "Modkit/ModValidator.hpp"

#include "Assets/RwMeshToGlb.hpp"
#include "Core/SemVer.hpp"
#include "Core/Sha256.hpp"
#include "Mod/ModConfigSchema.hpp"
#include "Mod/ModManifest.hpp"
#include "Script/LuauRuntime.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <regex>
#include <set>

namespace opennexus {

namespace {

constexpr const char* kCanonicalTmntDatSha256 =
    "cadae3cea3ad60a1f61acf4984f47adb15efccc880fe82c254b332196caa04b2";

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool IsForbiddenRetailFilename(const std::string& pathStr) {
    static const std::regex kRe(
        "(^|/)(tmnt\\.dat|tmnte\\.dat|tmnt[gfsi]\\.dat|tmnt2v0[0-5]\\.dat|wavedata\\.bin|trsedata\\.bin|sedata\\.bin|strbgm.*\\.vas|voice[0-9]+\\.bin|tmntsave\\.dat)$",
        std::regex::icase);
    return std::regex_search(pathStr, kRe);
}

void CheckGlsl(const std::string& file, const std::string& text, std::vector<ValidationIssue>& errs) {
    if (text.find("#version") == std::string::npos) {
        errs.push_back({file, 1, "GLSL_NO_VERSION", "Missing #version directive.", "Add '#version 330 core' or '#version 300 es' at line 1."});
    }
    if (text.find("main") == std::string::npos) {
        errs.push_back({file, 1, "GLSL_NO_MAIN", "Missing main() entry point.", "Define 'void main() { ... }'."});
    }
    int depth = 0;
    for (char c : text) {
        if (c == '{') ++depth;
        else if (c == '}') --depth;
    }
    if (depth != 0) {
        errs.push_back({file, 1, "GLSL_BRACE_MISMATCH", "Unbalanced '{' / '}' braces.", "Match opening and closing braces."});
    }
}

} // namespace

std::string ValidationReport::ToJsonString(int indent) const {
    auto serialize = [](const std::vector<ValidationIssue>& list) {
        nlohmann::ordered_json arr = nlohmann::ordered_json::array();
        for (const auto& i : list) {
            arr.push_back({
                {"file", i.file},
                {"line", i.line},
                {"code", i.code},
                {"message", i.message},
                {"suggested_fix", i.suggestedFix}
            });
        }
        return arr;
    };
    nlohmann::ordered_json j = {
        {"ok", ok},
        {"mod_id", modId},
        {"duration_ms", durationMs},
        {"errors", serialize(errors)},
        {"warnings", serialize(warnings)}
    };
    return j.dump(indent) + "\n";
}

ValidationReport ModValidator::Validate(
    const std::filesystem::path& modPath,
    const std::filesystem::path& modkitDir,
    bool strictRetailCheck) {
    const auto t0 = std::chrono::steady_clock::now();
    ValidationReport rep;
    std::error_code ec;

    if (!std::filesystem::exists(modPath, ec)) {
        rep.errors.push_back({modPath.string(), 0, "MOD_NOT_FOUND", "Mod path does not exist.", "Check the path passed to opennexus-check."});
        rep.durationMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return rep;
    }

    VirtualFileSystem vfs;
    std::string err;
    if (std::filesystem::is_directory(modPath, ec)) {
        if (!vfs.MountLooseFolder("target", modPath, err)) {
            rep.errors.push_back({modPath.string(), 0, "VFS_MOUNT_FAIL", err, "Ensure the folder is readable."});
            rep.durationMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            return rep;
        }
    } else {
        if (!vfs.MountZipBundle("target", modPath, err)) {
            rep.errors.push_back({modPath.string(), 0, "ARCHIVE_OPEN_FAIL", err, "Provide a valid .onx/.zip archive with mod.json at root."});
            rep.durationMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            return rep;
        }
    }

    // 1. Validate root mod.json
    auto modJsonText = vfs.ReadTextFile("mod.json", err);
    if (!modJsonText) {
        rep.errors.push_back({"mod.json", 0, "MANIFEST_MISSING", "Missing root mod.json.", "Create mod.json at the root of the mod folder or archive."});
        rep.durationMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        return rep;
    }

    ModManifest manifest;
    std::vector<std::string> manifestErrs;
    if (!ModManifest::Parse(*modJsonText, manifest, manifestErrs)) {
        for (const auto& me : manifestErrs) {
            rep.errors.push_back({"mod.json", 1, "MANIFEST_INVALID", me, "Validate mod.json against modkit/schemas/mod.schema.json."});
        }
    } else {
        rep.modId = manifest.id;
        SemVer apiVer{};
        SemVer::Parse(kEngineApiVersion, apiVer);
        if (!SemVer::SatisfiesRange(apiVer, manifest.engineApi)) {
            rep.errors.push_back({"mod.json", 1, "ENGINE_API_INCOMPATIBLE",
                                  "engine_api '" + manifest.engineApi + "' is incompatible with " + kEngineApiVersion,
                                  "Set engine_api to '1.x' or '^1.0.0'."});
        }
        if (!manifest.icon.empty() && !vfs.Exists(manifest.icon)) {
            rep.warnings.push_back({"mod.json", 1, "ICON_MISSING", "Referenced icon not found: " + manifest.icon, "Add the icon file or remove 'icon'."});
        }
        if (!manifest.banner.empty() && !vfs.Exists(manifest.banner)) {
            rep.warnings.push_back({"mod.json", 1, "BANNER_MISSING", "Referenced banner not found: " + manifest.banner, "Add the banner file or remove 'banner'."});
        }
        for (const auto& s : manifest.screenshots) {
            if (!vfs.Exists(s)) {
                rep.warnings.push_back({"mod.json", 1, "SCREENSHOT_MISSING", "Referenced screenshot not found: " + s, "Add the screenshot file or remove it."});
            }
        }
    }

    // 2. Collect known catalog IDs if modkitDir is provided
    std::set<std::string> knownIds;
    if (!modkitDir.empty()) {
        const auto catDir = modkitDir / "catalogs";
        if (std::filesystem::exists(catDir, ec)) {
            for (const auto& fname : {"stages.json", "characters.json", "enemies.json", "movies.json"}) {
                std::ifstream ifs(catDir / fname, std::ios::binary);
                if (!ifs.is_open()) continue;
                try {
                    nlohmann::json cj;
                    ifs >> cj;
                    for (auto it = cj.begin(); it != cj.end(); ++it) {
                        if (!it.value().is_array()) continue;
                        for (const auto& item : it.value()) {
                            if (item.is_object() && item.contains("id") && item["id"].is_string()) {
                                knownIds.insert(item["id"].get<std::string>());
                            }
                        }
                    }
                } catch (...) {}
            }
        }
    }

    // 3. Walk all files in the mod VFS
    const auto allFiles = vfs.ListFiles();
    for (const auto& rel : allFiles) {
        const std::string low = ToLower(rel);
        const std::string ext = ToLower(std::filesystem::path(rel).extension().string());

        // Retail-asset / copyright blocklist
        if (strictRetailCheck && IsForbiddenRetailFilename(low)) {
            rep.errors.push_back({rel, 0, "RETAIL_ASSET_FORBIDDEN",
                                  "Copyrighted retail file is forbidden in distributable mods.",
                                  "Remove this file; mods must never bundle retail game archives or saves."});
            continue;
        }

        if (ext == ".json" && rel != "mod.json") {
            auto txt = vfs.ReadTextFile(rel, err);
            if (!txt) continue;
            if (low == "config_schema.json" || low.rfind("/config_schema.json") != std::string::npos) {
                ModConfigSchema cs;
                std::vector<std::string> ce;
                if (!ModConfigSchema::Parse(*txt, cs, ce)) {
                    for (const auto& e : ce) rep.errors.push_back({rel, 1, "CONFIG_SCHEMA_INVALID", e, "Match schemas/config_schema.schema.json."});
                }
            } else {
                try {
                    auto j = nlohmann::json::parse(*txt);
                    if (j.is_object() && j.contains("id") && j["id"].is_string()) {
                        knownIds.insert(j["id"].get<std::string>());
                    }
                } catch (const std::exception& e) {
                    rep.errors.push_back({rel, 1, "JSON_SYNTAX", e.what(), "Fix JSON syntax errors."});
                }
            }
        } else if (ext == ".luau" || ext == ".lua") {
            auto txt = vfs.ReadTextFile(rel, err);
            if (!txt) continue;
            std::vector<ScriptError> scriptErrs;
            if (!LuauRuntime::CheckLuauSource(*txt, rel, scriptErrs)) {
                for (const auto& se : scriptErrs) {
                    rep.errors.push_back({rel, se.line, se.code, se.message, "Fix Luau syntax or remove forbidden sandbox calls."});
                }
            }
        } else if (ext == ".vert" || ext == ".frag" || ext == ".glsl") {
            auto txt = vfs.ReadTextFile(rel, err);
            if (txt) CheckGlsl(rel, *txt, rep.errors);
        } else if (ext == ".glb") {
            std::vector<uint8_t> bytes;
            if (vfs.ReadFile(rel, bytes, err)) {
                ConvertedMesh mesh;
                if (!RwMeshToGlb::LoadGlb(bytes, mesh, err)) {
                    rep.errors.push_back({rel, 0, "GLB_INVALID", err, "Re-export a valid binary glTF 2.0 (.glb) file."});
                }
            }
        } else if (strictRetailCheck && ext == ".bin") {
            std::vector<uint8_t> bytes;
            if (vfs.ReadFile(rel, bytes, err) && bytes.size() > 1024 * 1024) {
                if (Sha256::HashBuffer(bytes.data(), bytes.size()) == kCanonicalTmntDatSha256) {
                    rep.errors.push_back({rel, 0, "RETAIL_HASH_FORBIDDEN", "File matches canonical retail TMNT.DAT SHA-256.", "Remove retail asset."});
                }
            }
        }
    }

    rep.ok = rep.errors.empty();
    rep.durationMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return rep;
}

} // namespace opennexus
