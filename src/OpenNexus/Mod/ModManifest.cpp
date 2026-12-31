#include "Mod/ModManifest.hpp"

#include "Core/SemVer.hpp"

#include <nlohmann/json.hpp>

#include <regex>

namespace opennexus {

namespace {

bool IsValidSlug(const std::string& id) {
    static const std::regex kSlugRegex("^[a-z0-9][a-z0-9._-]{1,63}$");
    return std::regex_match(id, kSlugRegex);
}

} // namespace

bool ModManifest::Parse(const std::string& jsonText, ModManifest& out, std::vector<std::string>& outErrors) {
    out = ModManifest{};
    outErrors.clear();

    nlohmann::json j;
    try {
        j = nlohmann::json::parse(jsonText);
    } catch (const std::exception& e) {
        outErrors.push_back(std::string("Invalid JSON in mod.json: ") + e.what());
        return false;
    }

    if (!j.is_object()) {
        outErrors.push_back("mod.json root must be a JSON object.");
        return false;
    }

    // Required fields
    if (!j.contains("id") || !j["id"].is_string()) {
        outErrors.push_back("Missing or non-string required field 'id'.");
    } else {
        out.id = j["id"].get<std::string>();
        if (!IsValidSlug(out.id)) {
            outErrors.push_back("Invalid mod 'id' slug: '" + out.id + "'.");
        }
    }

    if (!j.contains("name") || !j["name"].is_string() || j["name"].get<std::string>().empty()) {
        outErrors.push_back("Missing or empty required field 'name'.");
    } else {
        out.name = j["name"].get<std::string>();
    }

    if (!j.contains("version") || !j["version"].is_string()) {
        outErrors.push_back("Missing or non-string required field 'version'.");
    } else {
        out.version = j["version"].get<std::string>();
        SemVer parsed;
        if (!SemVer::Parse(out.version, parsed)) {
            outErrors.push_back("Invalid SemVer in 'version': '" + out.version + "'.");
        }
    }

    if (!j.contains("engine_api") || !j["engine_api"].is_string() || j["engine_api"].get<std::string>().empty()) {
        outErrors.push_back("Missing or empty required field 'engine_api'.");
    } else {
        out.engineApi = j["engine_api"].get<std::string>();
    }

    if (j.contains("author") && j["author"].is_string()) out.author = j["author"].get<std::string>();
    if (j.contains("summary") && j["summary"].is_string()) out.summary = j["summary"].get<std::string>();
    if (j.contains("description") && j["description"].is_string()) out.description = j["description"].get<std::string>();
    if (j.contains("category") && j["category"].is_string()) out.category = j["category"].get<std::string>();
    if (j.contains("icon") && j["icon"].is_string()) out.icon = j["icon"].get<std::string>();
    if (j.contains("banner") && j["banner"].is_string()) out.banner = j["banner"].get<std::string>();
    if (j.contains("homepage") && j["homepage"].is_string()) out.homepage = j["homepage"].get<std::string>();
    if (j.contains("changelog") && j["changelog"].is_string()) out.changelog = j["changelog"].get<std::string>();
    if (j.contains("update_url") && j["update_url"].is_string()) out.updateUrl = j["update_url"].get<std::string>();
    if (j.contains("config_schema") && j["config_schema"].is_string()) out.configSchema = j["config_schema"].get<std::string>();

    if (j.contains("tags") && j["tags"].is_array()) {
        for (const auto& t : j["tags"]) {
            if (t.is_string()) out.tags.push_back(t.get<std::string>());
        }
    }
    if (j.contains("screenshots") && j["screenshots"].is_array()) {
        for (const auto& s : j["screenshots"]) {
            if (s.is_string()) out.screenshots.push_back(s.get<std::string>());
        }
    }
    if (j.contains("conflicts") && j["conflicts"].is_array()) {
        for (const auto& c : j["conflicts"]) {
            if (c.is_string()) out.conflicts.push_back(c.get<std::string>());
        }
    }
    if (j.contains("supersedes") && j["supersedes"].is_array()) {
        for (const auto& s : j["supersedes"]) {
            if (s.is_string()) out.supersedes.push_back(s.get<std::string>());
        }
    }
    if (j.contains("dependencies") && j["dependencies"].is_array()) {
        for (const auto& d : j["dependencies"]) {
            if (!d.is_object() || !d.contains("id") || !d["id"].is_string() ||
                !d.contains("version") || !d["version"].is_string()) {
                outErrors.push_back("Each dependency entry must be an object with string 'id' and 'version'.");
                continue;
            }
            ModDependency dep;
            dep.id = d["id"].get<std::string>();
            dep.versionRange = d["version"].get<std::string>();
            if (d.contains("optional") && d["optional"].is_boolean()) {
                dep.optional = d["optional"].get<bool>();
            }
            out.dependencies.push_back(std::move(dep));
        }
    }
    if (j.contains("superseded_by")) {
        const auto& sb = j["superseded_by"];
        if (sb.is_string()) {
            out.supersededBy.isSet = true;
            out.supersededBy.coreModule = sb.get<std::string>();
        } else if (sb.is_object()) {
            out.supersededBy.isSet = true;
            if (sb.contains("engine_version") && sb["engine_version"].is_string()) {
                out.supersededBy.engineVersion = sb["engine_version"].get<std::string>();
            }
            if (sb.contains("core_module") && sb["core_module"].is_string()) {
                out.supersededBy.coreModule = sb["core_module"].get<std::string>();
            }
        }
    }

    if (j.contains("ai_assisted")) {
        if (!j["ai_assisted"].is_boolean()) {
            outErrors.push_back("Field 'ai_assisted' must be a boolean.");
        } else {
            out.aiAssisted = j["ai_assisted"].get<bool>();
        }
    }
    if (j.contains("ai_disclosure")) {
        if (!j["ai_disclosure"].is_string()) {
            outErrors.push_back("Field 'ai_disclosure' must be a string.");
        } else {
            out.aiDisclosure = j["ai_disclosure"].get<std::string>();
        }
    }

    return outErrors.empty();
}

std::string ModManifest::ToJsonString(int indent) const {
    nlohmann::ordered_json j;
    j["id"] = id;
    j["name"] = name;
    j["version"] = version;
    j["engine_api"] = engineApi;
    j["author"] = author;
    j["summary"] = summary;
    j["description"] = description;
    j["category"] = category;
    j["tags"] = tags;
    if (!icon.empty()) j["icon"] = icon;
    if (!banner.empty()) j["banner"] = banner;
    j["screenshots"] = screenshots;
    if (!homepage.empty()) j["homepage"] = homepage;
    if (!changelog.empty()) j["changelog"] = changelog;
    if (!updateUrl.empty()) j["update_url"] = updateUrl;
    if (!configSchema.empty()) j["config_schema"] = configSchema;

    nlohmann::ordered_json deps = nlohmann::ordered_json::array();
    for (const auto& d : dependencies) {
        deps.push_back({{"id", d.id}, {"version", d.versionRange}, {"optional", d.optional}});
    }
    j["dependencies"] = deps;
    j["conflicts"] = conflicts;
    if (!supersedes.empty()) j["supersedes"] = supersedes;
    if (supersededBy.isSet) {
        if (!supersededBy.engineVersion.empty()) {
            j["superseded_by"] = {
                {"engine_version", supersededBy.engineVersion},
                {"core_module", supersededBy.coreModule}
            };
        } else {
            j["superseded_by"] = supersededBy.coreModule;
        }
    }
    j["ai_assisted"] = aiAssisted;
    j["ai_disclosure"] = aiDisclosure;
    return j.dump(indent);
}

} // namespace opennexus
