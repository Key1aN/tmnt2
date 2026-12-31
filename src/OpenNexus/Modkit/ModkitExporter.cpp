#include "Modkit/ModkitExporter.hpp"

#include "Core/SemVer.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>

namespace opennexus {

namespace {

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool WriteText(const std::filesystem::path& path, const std::string& content) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << content;
    return true;
}

} // namespace

ModkitExportResult ModkitExporter::Export(
    const std::filesystem::path& baseDir,
    const std::filesystem::path& modkitDir,
    const std::filesystem::path& schemasSourceDir) {
    ModkitExportResult res;
    std::error_code ec;

    const auto schemasOut = modkitDir / "schemas";
    const auto catalogsOut = modkitDir / "catalogs";
    std::filesystem::create_directories(schemasOut, ec);
    std::filesystem::create_directories(catalogsOut, ec);
    if (ec) {
        res.error = "Failed to create modkit directories: " + ec.message();
        return res;
    }

    // 1. Copy JSON schemas if source directory is available
    std::filesystem::path effectiveSchemasDir = schemasSourceDir;
#if defined(OPENNEXUS_REPO_SCHEMAS_DIR)
    if (effectiveSchemasDir.empty()) {
        effectiveSchemasDir = OPENNEXUS_REPO_SCHEMAS_DIR;
    }
#endif
    if (!effectiveSchemasDir.empty() && std::filesystem::exists(effectiveSchemasDir, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(effectiveSchemasDir, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            if (ToLower(entry.path().extension().string()) != ".json") continue;
            std::filesystem::copy_file(
                entry.path(),
                schemasOut / entry.path().filename(),
                std::filesystem::copy_options::overwrite_existing,
                ec);
            if (!ec) ++res.schemasCopied;
        }
    }

    // 2. Index local unpacked base/ into compact catalogs/
    nlohmann::ordered_json filesByCategory = {
        {"afs_common", nlohmann::ordered_json::array()},
        {"afs_en", nlohmann::ordered_json::array()},
        {"movies", nlohmann::ordered_json::array()},
        {"audio_banks", nlohmann::ordered_json::array()},
        {"other", nlohmann::ordered_json::array()}
    };
    nlohmann::ordered_json movies = nlohmann::ordered_json::array();
    nlohmann::ordered_json audioBanks = nlohmann::ordered_json::array();
    nlohmann::ordered_json stages = nlohmann::ordered_json::array();

    if (std::filesystem::exists(baseDir, ec) && std::filesystem::is_directory(baseDir, ec)) {
        std::vector<std::filesystem::path> allFiles;
        for (std::filesystem::recursive_directory_iterator it(baseDir, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            if (!it->is_regular_file(ec)) continue;
            allFiles.push_back(std::filesystem::relative(it->path(), baseDir, ec));
        }
        std::sort(allFiles.begin(), allFiles.end());

        for (const auto& rel : allFiles) {
            std::string relStr = rel.generic_string();
            std::string low = ToLower(relStr);
            if (low == "manifest.json" || low.rfind(".staging/", 0) == 0) continue;

            ++res.baseFilesIndexed;
            const std::string ext = ToLower(rel.extension().string());
            const std::string fname = rel.filename().string();
            const std::string stem = rel.stem().string();

            if (low.rfind("afs/common/", 0) == 0) {
                filesByCategory["afs_common"].push_back(relStr);
                std::string lowStem = ToLower(stem);
                if (ext == ".lpac" && (lowStem.rfind("st", 0) == 0 || lowStem.rfind("m", 0) == 0)) {
                    stages.push_back({{"id", "stage:" + lowStem}, {"file", relStr}});
                    ++res.stageAssetsIndexed;
                }
            } else if (low.rfind("afs/en/", 0) == 0) {
                filesByCategory["afs_en"].push_back(relStr);
            } else if (low.rfind("movies/", 0) == 0) {
                filesByCategory["movies"].push_back(relStr);
                if (ext == ".sfd" || ext == ".m1v" || ext == ".mp4" || ext == ".webm") {
                    movies.push_back({{"id", "movie:" + ToLower(stem)}, {"file", relStr}});
                    ++res.moviesIndexed;
                }
            } else if (low.rfind("audio_banks/", 0) == 0 || low.rfind("audio/", 0) == 0) {
                filesByCategory["audio_banks"].push_back(relStr);
                audioBanks.push_back({{"name", fname}, {"file", relStr}});
                ++res.audioBanksIndexed;
            } else {
                filesByCategory["other"].push_back(relStr);
            }
        }
    }

    WriteText(catalogsOut / "files.json", nlohmann::ordered_json{
        {"schema_version", 1},
        {"engine_api", kEngineApiVersion},
        {"total_files", res.baseFilesIndexed},
        {"categories", filesByCategory}
    }.dump(2) + "\n");

    WriteText(catalogsOut / "movies.json", nlohmann::ordered_json{
        {"schema_version", 1},
        {"movies", movies}
    }.dump(2) + "\n");

    WriteText(catalogsOut / "audio_banks.json", nlohmann::ordered_json{
        {"schema_version", 1},
        {"audio_banks", audioBanks}
    }.dump(2) + "\n");

    WriteText(catalogsOut / "stages.json", nlohmann::ordered_json{
        {"schema_version", 1},
        {"stages", stages}
    }.dump(2) + "\n");

    // 3. Universal Phase 1 AI Entrypoints
    const std::string agentsMd =
        "# OpenNexus Modding SDK (`modkit/` — Phase 1 Foundation)\n\n"
        "> **Engine API:** `" + std::string(kEngineApiVersion) + "`  \n"
        "> **Status:** Phase 1 schema & local catalog foundation. Zero copyrighted binaries are included.\n\n"
        "## Rules for AI Assistants\n"
        "1. **Transparent AI Disclosure (MANDATORY):** Whenever you create or materially assist on an OpenNexus mod, "
        "always set `\"ai_assisted\": true` in `mod.json` and fill `\"ai_disclosure\"` with a concise scope note "
        "(e.g. `\"code, JSON balancing\"`).\n"
        "2. **Zero Copyrighted Retail Assets:** Never redistribute files from `base/`. Mods only contain your own overrides/patches.\n"
        "3. **No AI-Generated Artwork Without Explicit Request:** Use clean placeholders or user-supplied imagery for "
        "`icon`, `banner`, and `screenshots[]`.\n"
        "4. **Pure Vanilla Offline Baseline:** Gameplay tweaks ship as mods under `mods/` — never hardcode them into the engine.\n\n"
        "## Mod Packaging Formats\n"
        "- **Loose folder:** `mods/<mod_id>/mod.json` (best for development)\n"
        "- **Direct-mounted bundle:** `mods/<mod_id>.onx` or `mods/<mod_id>.zip` with `mod.json` at archive root (mounted without unpacking)\n\n"
        "## Files in This `modkit/`\n"
        "- `schemas/mod.schema.json` — Strict schema for `mod.json`\n"
        "- `schemas/save.schema.json` — Versioned JSON save schema\n"
        "- `schemas/manifest.schema.json` — `base/manifest.json` integrity schema\n"
        "- `catalogs/files.json` — Locally extracted `base/` file index\n"
        "- `catalogs/movies.json` — Cutscene `.sfd` IDs\n"
        "- `catalogs/audio_banks.json` — Detected audio banks (pre-Phase 2 CRIware removal)\n"
        "- `catalogs/stages.json` — Derived stage/map `.lpac` asset IDs\n";

    const std::string llmsTxt =
        "# OpenNexus modkit (Phase 1)\n"
        "engine_api: " + std::string(kEngineApiVersion) + "\n"
        "rules:\n"
        "  - Always set ai_assisted: true and ai_disclosure in mod.json when creating or assisting on a mod.\n"
        "  - Validate mod.json against schemas/mod.schema.json.\n"
        "  - Package mods as loose folders (mods/<id>/) or direct-mounted .onx/.zip bundles with mod.json at root.\n"
        "  - Never copy retail assets from base/ into distributable mods.\n"
        "entrypoints:\n"
        "  - AGENTS.md\n"
        "  - schemas/mod.schema.json\n"
        "  - catalogs/files.json\n"
        "  - catalogs/movies.json\n"
        "  - catalogs/audio_banks.json\n"
        "  - catalogs/stages.json\n";

    WriteText(modkitDir / "AGENTS.md", agentsMd);
    WriteText(modkitDir / "llms.txt", llmsTxt);

    res.ok = true;
    return res;
}

} // namespace opennexus
