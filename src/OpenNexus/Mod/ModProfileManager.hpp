#pragma once

#include "Mod/ModRegistry.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct ModpackEntry {
    std::string id;
    std::string version;
    bool enabled = true;
    std::string sha256;
    nlohmann::ordered_json config = nlohmann::ordered_json::object();
};

struct Modpack {
    std::string name;
    std::string description;
    std::string engineApi;
    std::vector<ModpackEntry> mods;

    std::string ToJsonString() const;
    static bool FromJsonString(const std::string& text, Modpack& out, std::string& outError);
};

class ModProfileManager {
public:
    static Modpack CaptureFromRegistry(const std::string& name, const std::string& description, const ModRegistry& reg);
    static void ApplyToRegistry(const Modpack& pack, ModRegistry& reg, const std::string& engineApi, const std::string& engineVer);

    static bool SaveProfile(const std::filesystem::path& configDir, const Modpack& pack, std::string& outError);
    static bool LoadProfile(const std::filesystem::path& path, Modpack& out, std::string& outError);
    static std::vector<std::string> ListProfiles(const std::filesystem::path& configDir);
};

} // namespace opennexus
