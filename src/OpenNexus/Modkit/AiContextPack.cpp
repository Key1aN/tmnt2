#include "Modkit/AiContextPack.hpp"

#include "Core/SemVer.hpp"
#include "Script/OnxApiReflection.hpp"

#include <fstream>
#include <sstream>

namespace opennexus {

namespace {

std::string ReadIfExists(const std::filesystem::path& p, std::size_t maxBytes = 6000) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs.is_open()) return "";
    std::ostringstream oss;
    oss << ifs.rdbuf();
    std::string s = oss.str();
    if (s.size() > maxBytes) {
        s.resize(maxBytes);
        s += "\n... (truncated for context efficiency)\n";
    }
    return s;
}

} // namespace

const char* AiContextPack::TopicSlug(ContextPackTopic topic) {
    switch (topic) {
    case ContextPackTopic::Character:    return "character";
    case ContextPackTopic::EnemyAi:      return "enemy_ai";
    case ContextPackTopic::Level:        return "level";
    case ContextPackTopic::Shader:       return "shader";
    case ContextPackTopic::TextureModel: return "texture_model";
    case ContextPackTopic::Custom:       return "custom";
    }
    return "custom";
}

const char* AiContextPack::TopicLabel(ContextPackTopic topic) {
    switch (topic) {
    case ContextPackTopic::Character:    return "Character";
    case ContextPackTopic::EnemyAi:      return "Enemy / AI";
    case ContextPackTopic::Level:        return "Level";
    case ContextPackTopic::Shader:       return "Shader";
    case ContextPackTopic::TextureModel: return "Texture / Model";
    case ContextPackTopic::Custom:       return "Custom";
    }
    return "Custom";
}

bool AiContextPack::Export(
    ContextPackTopic topic,
    const std::filesystem::path& modkitDir,
    std::filesystem::path& outPath,
    std::string& outError) {
    std::error_code ec;
    const auto outDir = modkitDir / "context_packs";
    std::filesystem::create_directories(outDir, ec);
    if (ec) {
        outError = ec.message();
        return false;
    }

    const std::string slug = TopicSlug(topic);
    outPath = outDir / ("context_" + slug + ".md");

    std::ostringstream oss;
    oss << "# OpenNexus AI Context Pack — " << TopicLabel(topic) << "\n\n";
    oss << "> **Engine API:** `" << kEngineApiVersion << "`\n\n";
    oss << "## Mandatory Rules\n"
        << "1. Set `\"ai_assisted\": true` and `\"ai_disclosure\": \"<brief scope>\"` in `mod.json`.\n"
        << "2. Use only sandboxed Luau `onx.*` APIs (no `io.*`, `os.*`, `package.*`, `dofile`, `loadfile`, `ffi`).\n"
        << "3. Never include copyrighted retail files from `base/`.\n"
        << "4. Validate with `opennexus-check <mod_folder> --json`.\n\n";

    oss << "## Scoped Luau API\n```luau\n"
        << OnxApiReflection::GenerateSliceForTopic(slug)
        << "```\n\n";

    const char* guideName = "characters.md";
    const char* schemaName = "character.schema.json";
    if (topic == ContextPackTopic::EnemyAi) { guideName = "enemies_ai.md"; schemaName = "enemy.schema.json"; }
    else if (topic == ContextPackTopic::Level) { guideName = "levels.md"; schemaName = "level.schema.json"; }
    else if (topic == ContextPackTopic::Shader) { guideName = "shaders.md"; schemaName = "mod.schema.json"; }
    else if (topic == ContextPackTopic::TextureModel) { guideName = "textures_models.md"; schemaName = "mod.schema.json"; }
    else if (topic == ContextPackTopic::Custom) { guideName = "ui.md"; schemaName = "mod.schema.json"; }

    auto guide = ReadIfExists(modkitDir / "guides" / guideName);
    if (!guide.empty()) oss << "## Guide (" << guideName << ")\n" << guide << "\n";

    auto schema = ReadIfExists(modkitDir / "schemas" / schemaName);
    if (!schema.empty()) oss << "## Schema (" << schemaName << ")\n```json\n" << schema << "```\n\n";

    auto cat = ReadIfExists(modkitDir / "catalogs" / "surface_tags.json");
    if (topic == ContextPackTopic::Level && !cat.empty()) {
        oss << "## Surface Tags\n```json\n" << cat << "```\n\n";
    }

    std::ofstream ofs(outPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed to write context pack: " + outPath.string();
        return false;
    }
    ofs << oss.str();
    return true;
}

} // namespace opennexus
