#include "Mod/ModProfileManager.hpp"

#include "Core/SemVer.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace opennexus {

std::string Modpack::ToJsonString() const {
    nlohmann::ordered_json arr = nlohmann::ordered_json::array();
    for (const auto& m : mods) {
        nlohmann::ordered_json o = {
            {"id", m.id},
            {"version", m.version},
            {"enabled", m.enabled}
        };
        if (!m.sha256.empty()) o["sha256"] = m.sha256;
        if (!m.config.empty()) o["config"] = m.config;
        arr.push_back(std::move(o));
    }
    nlohmann::ordered_json j = {
        {"schema_version", 1},
        {"name", name},
        {"description", description},
        {"engine_api", engineApi.empty() ? std::string(kEngineApiVersion) : engineApi},
        {"mods", arr}
    };
    return j.dump(2) + "\n";
}

bool Modpack::FromJsonString(const std::string& text, Modpack& out, std::string& outError) {
    out = {};
    try {
        auto j = nlohmann::json::parse(text);
        if (!j.is_object() || !j.contains("name") || !j.contains("mods") || !j["mods"].is_array()) {
            outError = "Modpack JSON missing 'name' or 'mods' array.";
            return false;
        }
        out.name = j["name"].get<std::string>();
        out.description = j.value("description", "");
        out.engineApi = j.value("engine_api", std::string(kEngineApiVersion));
        for (const auto& m : j["mods"]) {
            if (!m.is_object() || !m.contains("id") || !m.contains("version")) continue;
            ModpackEntry e;
            e.id = m["id"].get<std::string>();
            e.version = m["version"].get<std::string>();
            e.enabled = m.value("enabled", true);
            e.sha256 = m.value("sha256", "");
            if (m.contains("config") && m["config"].is_object()) e.config = m["config"];
            out.mods.push_back(std::move(e));
        }
        return true;
    } catch (const std::exception& e) {
        outError = std::string("Invalid modpack JSON: ") + e.what();
        return false;
    }
}

Modpack ModProfileManager::CaptureFromRegistry(
    const std::string& name,
    const std::string& description,
    const ModRegistry& reg) {
    Modpack p;
    p.name = name;
    p.description = description;
    p.engineApi = kEngineApiVersion;
    for (const auto& e : reg.Entries()) {
        p.mods.push_back({e.manifest.id, e.manifest.version, e.enabled, "", nlohmann::ordered_json::object()});
    }
    return p;
}

void ModProfileManager::ApplyToRegistry(
    const Modpack& pack,
    ModRegistry& reg,
    const std::string& engineApi,
    const std::string& engineVer) {
    std::unordered_map<std::string, const ModpackEntry*> byId;
    std::unordered_map<std::string, std::size_t> order;
    for (std::size_t i = 0; i < pack.mods.size(); ++i) {
        byId[pack.mods[i].id] = &pack.mods[i];
        order[pack.mods[i].id] = i;
    }

    auto& entries = reg.Entries();
    std::stable_sort(entries.begin(), entries.end(), [&](const ModEntry& a, const ModEntry& b) {
        auto ia = order.find(a.manifest.id);
        auto ib = order.find(b.manifest.id);
        if (ia != order.end() && ib != order.end()) return ia->second < ib->second;
        if (ia != order.end()) return true;
        if (ib != order.end()) return false;
        return a.manifest.id < b.manifest.id;
    });
    for (std::size_t i = 0; i < entries.size(); ++i) {
        entries[i].priority = static_cast<int>(i);
        auto it = byId.find(entries[i].manifest.id);
        entries[i].enabled = (it != byId.end()) ? it->second->enabled : false;
    }
    reg.RecomputeDiagnostics(engineApi, engineVer);
}

bool ModProfileManager::SaveProfile(const std::filesystem::path& configDir, const Modpack& pack, std::string& outError) {
    std::error_code ec;
    const auto dir = configDir / "profiles";
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        outError = ec.message();
        return false;
    }
    std::ofstream ofs(dir / (pack.name + ".modpack.json"), std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed to open profile file for writing.";
        return false;
    }
    ofs << pack.ToJsonString();
    return true;
}

bool ModProfileManager::LoadProfile(const std::filesystem::path& path, Modpack& out, std::string& outError) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Failed to open modpack file: " + path.string();
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return Modpack::FromJsonString(oss.str(), out, outError);
}

std::vector<std::string> ModProfileManager::ListProfiles(const std::filesystem::path& configDir) {
    std::vector<std::string> names;
    std::error_code ec;
    const auto dir = configDir / "profiles";
    if (!std::filesystem::exists(dir, ec)) return names;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        std::string fn = entry.path().filename().string();
        constexpr const char* kSuffix = ".modpack.json";
        if (fn.size() > 13 && fn.compare(fn.size() - 13, 13, kSuffix) == 0) {
            names.push_back(fn.substr(0, fn.size() - 13));
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

} // namespace opennexus
