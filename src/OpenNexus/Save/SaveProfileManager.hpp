#pragma once

#include "Save/SaveConverter.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace opennexus {

struct SaveProfileInfo {
    std::string id;
    std::string displayName;
    std::filesystem::path savePath;
    bool exists = false;
    SaveSummary summary{};
    int difficulty = 1;
    std::optional<int> normalizedFromLegacyDifficulty;
};

class SaveProfileManager {
public:
    explicit SaveProfileManager(std::filesystem::path savesDir);

    std::filesystem::path ProfileSavePath(const std::string& profileId) const;
    std::vector<SaveProfileInfo> ListProfiles() const;

    bool SaveProfile(const std::string& profileId, const ModernSaveData& save, std::string& outError) const;
    bool LoadProfile(const std::string& profileId, ModernSaveData& out, std::string& outError) const;
    bool CreateSandboxProfile(std::string& outError) const;

    bool ImportLegacySaveIntoProfile(
        const std::filesystem::path& tmntSavePath,
        const std::string& profileId,
        ModernSaveData& outImported,
        std::string& outError) const;

    static std::optional<std::filesystem::path> AutoDetectLegacySave(
        const std::vector<std::filesystem::path>& searchDirs);

private:
    std::filesystem::path m_savesDir;
};

} // namespace opennexus
