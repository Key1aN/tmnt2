#include "Save/SaveProfileManager.hpp"

#include <fstream>
#include <sstream>

namespace opennexus {

SaveProfileManager::SaveProfileManager(std::filesystem::path savesDir)
    : m_savesDir(std::move(savesDir)) {}

std::filesystem::path SaveProfileManager::ProfileSavePath(const std::string& profileId) const {
    return m_savesDir / "profiles" / profileId / "save.json";
}

std::vector<SaveProfileInfo> SaveProfileManager::ListProfiles() const {
    struct Def { const char* id; const char* name; };
    const Def defs[] = {
        {"vanilla", "Vanilla (Pure 2004 Progress)"},
        {"modded", "Modded (Isolated Mod Progress)"},
        {"sandbox", "All-Unlocked Sandbox"}
    };

    std::vector<SaveProfileInfo> out;
    std::error_code ec;
    for (const auto& d : defs) {
        SaveProfileInfo info;
        info.id = d.id;
        info.displayName = d.name;
        info.savePath = ProfileSavePath(d.id);
        info.exists = std::filesystem::exists(info.savePath, ec);
        if (info.exists) {
            ModernSaveData loaded;
            std::string err;
            if (LoadProfile(d.id, loaded, err)) {
                info.summary = loaded.ComputeSummary();
                info.difficulty = loaded.payload.option.play.difficulty;
                info.normalizedFromLegacyDifficulty = loaded.normalizedFromLegacyDifficulty;
            }
        }
        out.push_back(std::move(info));
    }
    return out;
}

bool SaveProfileManager::SaveProfile(
    const std::string& profileId,
    const ModernSaveData& save,
    std::string& outError) const {
    const auto p = ProfileSavePath(profileId);
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    if (ec) {
        outError = "Failed creating save profile directory: " + ec.message();
        return false;
    }
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed writing save file: " + p.string();
        return false;
    }
    ModernSaveData copy = save;
    copy.profile = profileId;
    ofs << copy.ToJsonString(2);
    return true;
}

bool SaveProfileManager::LoadProfile(
    const std::string& profileId,
    ModernSaveData& out,
    std::string& outError) const {
    const auto p = ProfileSavePath(profileId);
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Save profile file not found: " + p.string();
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return ModernSaveData::FromJsonString(oss.str(), out, outError);
}

bool SaveProfileManager::CreateSandboxProfile(std::string& outError) const {
    return SaveProfile("sandbox", ModernSaveData::CreateAllUnlockedSandbox(), outError);
}

bool SaveProfileManager::ImportLegacySaveIntoProfile(
    const std::filesystem::path& tmntSavePath,
    const std::string& profileId,
    ModernSaveData& outImported,
    std::string& outError) const {
    if (!ModernSaveData::LoadFromLegacyFile(tmntSavePath, profileId, outImported, outError)) {
        return false;
    }
    return SaveProfile(profileId, outImported, outError);
}

std::optional<std::filesystem::path> SaveProfileManager::AutoDetectLegacySave(
    const std::vector<std::filesystem::path>& searchDirs) {
    std::error_code ec;
    for (const auto& dir : searchDirs) {
        if (dir.empty() || !std::filesystem::exists(dir, ec)) continue;
        const auto direct = dir / "tmntsave.dat";
        if (std::filesystem::exists(direct, ec) && std::filesystem::is_regular_file(direct, ec)) {
            return direct;
        }
        const auto nested = dir / "legacy-saves" / "tmntsave.dat";
        if (std::filesystem::exists(nested, ec) && std::filesystem::is_regular_file(nested, ec)) {
            return nested;
        }
    }
    return std::nullopt;
}

} // namespace opennexus
