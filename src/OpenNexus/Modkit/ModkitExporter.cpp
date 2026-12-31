#include "Modkit/ModkitExporter.hpp"

#include "Core/SemVer.hpp"
#include "Script/OnxApiReflection.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <vector>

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
    const auto guidesOut = modkitDir / "guides";
    const auto templatesOut = modkitDir / "templates";
    std::filesystem::create_directories(schemasOut, ec);
    std::filesystem::create_directories(catalogsOut, ec);
    std::filesystem::create_directories(guidesOut, ec);
    std::filesystem::create_directories(templatesOut, ec);
    if (ec) {
        res.error = "Failed to create modkit directories: " + ec.message();
        return res;
    }

    // 1. Copy all JSON schemas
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

    // 2. Auto-generate Luau API type definitions
    WriteText(modkitDir / "onx_api.d.luau", OnxApiReflection::GenerateLuauTypeDefs());

    // 3. Index local unpacked base/ into compact catalogs/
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
    nlohmann::ordered_json textures = nlohmann::ordered_json::array();
    nlohmann::ordered_json sounds = nlohmann::ordered_json::array();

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

            if (ext == ".png") {
                textures.push_back({{"id", "tex:" + ToLower(stem)}, {"file", relStr}});
            } else if (ext == ".wav" || ext == ".ogg") {
                sounds.push_back({{"id", "sound:" + ToLower(stem)}, {"file", relStr}});
            }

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
        {"schema_version", 1}, {"engine_api", kEngineApiVersion},
        {"total_files", res.baseFilesIndexed}, {"categories", filesByCategory}
    }.dump(2) + "\n");
    WriteText(catalogsOut / "movies.json", nlohmann::ordered_json{{"schema_version", 1}, {"movies", movies}}.dump(2) + "\n");
    WriteText(catalogsOut / "audio_banks.json", nlohmann::ordered_json{{"schema_version", 1}, {"audio_banks", audioBanks}}.dump(2) + "\n");
    WriteText(catalogsOut / "stages.json", nlohmann::ordered_json{{"schema_version", 1}, {"stages", stages}}.dump(2) + "\n");
    WriteText(catalogsOut / "textures.json", nlohmann::ordered_json{{"schema_version", 1}, {"textures", textures}}.dump(2) + "\n");
    WriteText(catalogsOut / "sounds.json", nlohmann::ordered_json{{"schema_version", 1}, {"sounds", sounds}}.dump(2) + "\n");

    WriteText(catalogsOut / "characters.json", nlohmann::ordered_json{
        {"schema_version", 1},
        {"characters", nlohmann::ordered_json::array({
            {{"id", "player:leo"}, {"name", "Leonardo"}},
            {{"id", "player:raph"}, {"name", "Raphael"}},
            {{"id", "player:mike"}, {"name", "Michelangelo"}},
            {{"id", "player:don"}, {"name", "Donatello"}},
            {{"id", "player:casey"}, {"name", "Casey Jones"}},
            {{"id", "player:karai"}, {"name", "Karai"}},
            {{"id", "player:splinter"}, {"name", "Splinter"}},
            {{"id", "player:slashuur"}, {"name", "Slashuur"}}
        })}
    }.dump(2) + "\n");

    WriteText(catalogsOut / "enemies.json", nlohmann::ordered_json{
        {"schema_version", 1},
        {"enemies", nlohmann::ordered_json::array({
            {{"id", "enemy:foot_ninja"}, {"name", "Foot Ninja"}, {"is_boss", false}},
            {{"id", "enemy:mouser"}, {"name", "Mouser"}, {"is_boss", false}},
            {{"id", "enemy:shredder"}, {"name", "Shredder"}, {"is_boss", true}},
            {{"id", "enemy:utrom"}, {"name", "Utrom Guardian"}, {"is_boss", false}}
        })}
    }.dump(2) + "\n");

    WriteText(catalogsOut / "gimmicks.json", nlohmann::ordered_json{
        {"schema_version", 1},
        {"gimmicks", nlohmann::ordered_json::array({
            "breakable_crate", "explosive_barrel", "healing_pizza",
            "switch_panel", "elevator", "moving_platform", "wave_barrier"
        })}
    }.dump(2) + "\n");

    WriteText(catalogsOut / "surface_tags.json", nlohmann::ordered_json{
        {"schema_version", 1},
        {"surface_tags", nlohmann::ordered_json::array({
            "water", "snow", "slip", "magma", "death", "poison",
            "grass", "jump", "missjump", "damage", "oneway", "sand",
            "mesh", "dobon", "unknown"
        })}
    }.dump(2) + "\n");

    WriteText(catalogsOut / "props.json", nlohmann::ordered_json{
        {"schema_version", 1},
        {"props", nlohmann::ordered_json::array({
            "prop:crate_wood", "prop:barrel_red", "prop:pillar_stone",
            "prop:ny_lamp", "prop:sewer_pipe", "prop:dojo_banner"
        })}
    }.dump(2) + "\n");

    // 4. Write all 6 modular topic guides
    const std::pair<const char*, const char*> kGuides[] = {
        {"characters.md", "# Characters Guide\n\nDefine custom playable characters in `characters/*.json` matching `schemas/character.schema.json` using stable `player:*` IDs (no 8-slot limit). Always set `\"ai_assisted\": true` in `mod.json` when AI-assisted.\n"},
        {"enemies_ai.md", "# Enemies & AI Guide\n\nDefine custom enemies/bosses in `enemies/*.json` matching `schemas/enemy.schema.json` with `enemy:*` IDs and optional sandboxed Luau AI scripts (`scripts/*.luau`).\n"},
        {"levels.md", "# Levels & Creative Sandbox Guide\n\nAuthor custom stages in `levels/*.level.json` matching `schemas/level.schema.json`. Use TMNT2 surface tags (`jump`, `water`, `slip`, `death`, `oneway`) from `catalogs/surface_tags.json`.\n"},
        {"shaders.md", "# Shaders Guide\n\nPlace GLSL `.vert`/`.frag` shaders under `shaders/` with `#version 330 core` (or `300 es`) and register them via `onx.render.register_shader(\"shader:id\", ...)`.\n"},
        {"textures_models.md", "# Textures & 3D Models Guide\n\nOverride textures with `.png` and 3D models/collision with binary glTF 2.0 `.glb`. Preserve material texture names for collision surface tags.\n"},
        {"ui.md", "# UI & Achievements Guide\n\nProvide JSON UI timelines matching `schemas/ui_timeline.schema.json` and register custom achievements via `onx.achievements.register`.\n"}
    };
    for (const auto& [name, text] : kGuides) {
        if (WriteText(guidesOut / name, text)) ++res.guidesWritten;
    }

    // 5. Write all 6 minimal verified working template mods
    auto writeTpl = [&](const std::string& folder, const std::string& modJson,
                        const std::vector<std::pair<std::string, std::string>>& extras) {
        const auto dir = templatesOut / folder;
        bool ok = WriteText(dir / "mod.json", modJson);
        for (const auto& [rel, content] : extras) {
            ok = ok && WriteText(dir / rel, content);
        }
        if (ok) ++res.templatesWritten;
    };

    writeTpl("01_custom_character",
        R"({
  "id": "template.custom_character",
  "name": "Template: Custom Character",
  "version": "1.0.0",
  "engine_api": "1.x",
  "author": "OpenNexus Templates",
  "category": "character",
  "summary": "Minimal custom playable character definition using a stable player:* ID.",
  "ai_assisted": true,
  "ai_disclosure": "OpenNexus starter template"
}
)",
        {
            {"characters/demo_ninja.json", R"({
  "id": "player:demo_ninja",
  "display_name": "Demo Ninja",
  "model": "models/demo_ninja.glb",
  "script": "scripts/main.luau",
  "stats": { "max_hp": 120, "move_speed": 1.1, "attack_power": 1.0 }
}
)"},
            {"scripts/main.luau", R"(--!strict
onx.log("Custom character template loaded for " .. onx.mod.id())
onx.player.register({
    id = "player:demo_ninja",
    display_name = "Demo Ninja",
    model = "models/demo_ninja.glb",
})
)"}
        });

    writeTpl("02_custom_enemy_ai",
        R"({
  "id": "template.custom_enemy_ai",
  "name": "Template: Custom Enemy AI",
  "version": "1.0.0",
  "engine_api": "1.x",
  "author": "OpenNexus Templates",
  "category": "gameplay",
  "summary": "Minimal custom enemy definition and Luau event hook.",
  "ai_assisted": true,
  "ai_disclosure": "OpenNexus starter template"
}
)",
        {
            {"enemies/cyber_foot.json", R"({
  "id": "enemy:cyber_foot",
  "display_name": "Cyber Foot",
  "hp": 150,
  "damage": 12,
  "is_boss": false,
  "ai_archetype": "melee_aggressive"
}
)"},
            {"scripts/main.luau", R"(--!strict
onx.enemy.register({
    id = "enemy:cyber_foot",
    display_name = "Cyber Foot",
    hp = 150,
    is_boss = false,
})
onx.events.on("stage_start", function(stageId)
    onx.log("Cyber Foot AI ready on stage " .. tostring(stageId))
end)
)"}
        });

    writeTpl("03_custom_difficulty",
        R"({
  "id": "template.custom_difficulty",
  "name": "Template: Custom Difficulty",
  "version": "1.0.0",
  "engine_api": "1.x",
  "author": "OpenNexus Templates",
  "category": "difficulty",
  "summary": "Minimal custom difficulty mod (keeps base offline game pure vanilla 0/1/2).",
  "ai_assisted": true,
  "ai_disclosure": "OpenNexus starter template"
}
)",
        {
            {"difficulties/master_dojo.json", R"({
  "id": "difficulty:master_dojo",
  "display_name": "Master Dojo",
  "description": "High-challenge tuning shipped cleanly as a separate mod.",
  "enemy_hp_scale": 1.6,
  "enemy_damage_scale": 1.8,
  "enemy_speed_scale": 1.15,
  "player_damage_scale": 0.9,
  "one_hit_ko": false
}
)"},
            {"config_schema.json", R"({
  "schema_version": 1,
  "settings": [
    {
      "key": "enemy_hp_scale",
      "label": "Enemy HP Scale",
      "type": "number",
      "default": 1.6,
      "min": 0.5,
      "max": 5.0,
      "step": 0.1
    }
  ]
}
)"}
        });

    writeTpl("04_custom_shader",
        R"({
  "id": "template.custom_shader",
  "name": "Template: Custom Shader",
  "version": "1.0.0",
  "engine_api": "1.x",
  "author": "OpenNexus Templates",
  "category": "shader",
  "summary": "Minimal GLSL cel-tint shader template.",
  "ai_assisted": true,
  "ai_disclosure": "OpenNexus starter template"
}
)",
        {
            {"shaders/tint.vert", R"(#version 330 core
layout(location = 0) in vec3 aPos;
void main() {
    gl_Position = vec4(aPos, 1.0);
}
)"},
            {"shaders/tint.frag", R"(#version 330 core
out vec4 FragColor;
void main() {
    FragColor = vec4(0.15, 0.85, 0.35, 1.0);
}
)"},
            {"scripts/main.luau", R"(--!strict
onx.render.register_shader("shader:tint", "shaders/tint.vert", "shaders/tint.frag")
)"}
        });

    writeTpl("05_custom_level",
        R"({
  "id": "template.custom_level",
  "name": "Template: Custom Level",
  "version": "1.0.0",
  "engine_api": "1.x",
  "author": "OpenNexus Templates",
  "category": "stage",
  "summary": "Minimal Creative Sandbox custom arena level.",
  "ai_assisted": true,
  "ai_disclosure": "OpenNexus starter template"
}
)",
        {
            {"levels/demo_arena.level.json", R"({
  "schema_version": 1,
  "id": "stage:demo_arena",
  "name": "Demo Arena",
  "base_arena": "empty_battle_nexus",
  "pieces": [
    {
      "id": "floor_1",
      "kind": "floor",
      "pos": [0, 0, 0],
      "scale": [20, 1, 20],
      "surface_tag": "grass",
      "collision": "box"
    }
  ],
  "player_spawns": [{ "slot": 1, "pos": [0, 1.5, 0] }],
  "enemy_spawns": [],
  "atmosphere": { "weather": "none", "fog_enabled": true }
}
)"}
        });

    writeTpl("06_custom_ui_achievement",
        R"({
  "id": "template.custom_ui_achievement",
  "name": "Template: UI & Achievement",
  "version": "1.0.0",
  "engine_api": "1.x",
  "author": "OpenNexus Templates",
  "category": "ui",
  "summary": "Minimal custom achievement registration via sandboxed Luau.",
  "ai_assisted": true,
  "ai_disclosure": "OpenNexus starter template"
}
)",
        {
            {"scripts/main.luau", R"(--!strict
onx.achievements.register("ach:first_mod", "First Mod", "Loaded your first OpenNexus Luau mod.")
onx.events.on("stage_start", function()
    onx.achievements.unlock("ach:first_mod")
    onx.ui.notify("Achievement", "First Mod unlocked!")
end)
)"}
        });

    // 6. Universal AI Entrypoints: AGENTS.md, SKILL.md, llms.txt
    const std::string rulesBlock =
        "1. **Transparent AI Disclosure (MANDATORY):** Whenever you create or materially assist on an OpenNexus mod, "
        "always set `\"ai_assisted\": true` in `mod.json` and fill `\"ai_disclosure\"` with a concise scope note "
        "(e.g. `\"code, JSON balancing, shaders\"`).\n"
        "2. **Zero Copyrighted Retail Assets:** Never redistribute files from `base/`. Mods contain only your own overrides/patches.\n"
        "3. **No AI-Generated Artwork Without Explicit Request:** Use clean neutral placeholders or user-supplied imagery.\n"
        "4. **Pure Vanilla Offline Baseline:** Gameplay tweaks ship strictly as separate mods under `mods/`.\n"
        "5. **Strictly Sandboxed Luau (`onx.*`):** Never use `io.*`, `os.*`, `package.*`, `dofile`, `loadfile`, or native DLLs. "
        "Use `onx_api.d.luau` types and stable string IDs (`player:*`, `enemy:*`, `stage:*`, `difficulty:*`).\n"
        "6. **Validate Before Launching:** Always run `opennexus-check <mod_folder> --json` until it returns `\"ok\": true`.\n";

    WriteText(modkitDir / "AGENTS.md",
        "# OpenNexus AI-First Modding SDK (`modkit/`)\n\n"
        "> **Engine API:** `" + std::string(kEngineApiVersion) + "`\n\n"
        "## Rules for AI Assistants\n" + rulesBlock + "\n"
        "## Key Files\n"
        "- `onx_api.d.luau` — Complete Luau type definitions\n"
        "- `schemas/*.schema.json` — Strict JSON schemas\n"
        "- `guides/*.md` — Modular topic guides (characters, enemies_ai, levels, shaders, textures_models, ui)\n"
        "- `templates/*` — 6 verified working starter mods\n"
        "- `catalogs/*.json` — Local extracted game ID catalogs\n");

    WriteText(modkitDir / "SKILL.md",
        "---\nname: opennexus-modding\ndescription: Create and validate sandboxed Luau/JSON mods for OpenNexus.\n---\n\n"
        "# OpenNexus Modding Skill\n\n" + rulesBlock);

    WriteText(modkitDir / "llms.txt",
        "# OpenNexus modkit\n"
        "engine_api: " + std::string(kEngineApiVersion) + "\n"
        "rules:\n"
        "  - Always set ai_assisted: true and ai_disclosure in mod.json when creating or assisting on a mod.\n"
        "  - Use only sandboxed Luau onx.* APIs (no io/os/package/dofile/loadfile/ffi).\n"
        "  - Run opennexus-check <mod_folder> --json and fix all reported errors.\n"
        "  - Never copy retail assets from base/ into distributable mods.\n"
        "entrypoints:\n"
        "  - AGENTS.md\n  - SKILL.md\n  - onx_api.d.luau\n  - schemas/\n  - guides/\n  - templates/\n  - catalogs/\n");

    res.ok = true;
    return res;
}

} // namespace opennexus
