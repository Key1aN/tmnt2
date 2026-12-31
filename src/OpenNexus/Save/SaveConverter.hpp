#pragma once

#include "Save/LegacySaveTypes.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace opennexus {

struct SaveSummary {
    int secretsUnlocked = 0;
    int antiquesCollected = 0;
    int databaseEntries = 0;
    float attackEnhance = 1.0f;
    float defenceEnhance = 1.0f;
};

struct ModernSaveData {
    int schemaVersion = 1;
    std::string profile = "vanilla";
    std::optional<int> normalizedFromLegacyDifficulty;
    LegacySavePayload payload{};

    static int NormalizeDifficulty(int rawDifficulty, std::optional<int>& outNormalizedFrom);
    SaveSummary ComputeSummary() const;

    std::string ToJsonString(int indent = 2) const;
    static bool FromJsonString(const std::string& jsonText, ModernSaveData& out, std::string& outError);

    std::vector<uint8_t> ToLegacyBinary() const;
    static bool FromLegacyBinary(
        const std::vector<uint8_t>& bytes,
        const std::string& profile,
        ModernSaveData& out,
        std::string& outError);

    static bool LoadFromLegacyFile(
        const std::filesystem::path& path,
        const std::string& profile,
        ModernSaveData& out,
        std::string& outError);

    static ModernSaveData CreateDefault(const std::string& profile = "vanilla");
    static ModernSaveData CreateAllUnlockedSandbox();
};

} // namespace opennexus
