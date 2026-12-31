#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct LegacyConvertReport {
    bool ok = false;
    std::string modId;
    std::filesystem::path outputModDir;
    std::size_t convertedAssets = 0;
    std::vector<std::string> warnings;
    std::string error;
};

class LegacyModConverter {
public:
    static LegacyConvertReport ConvertT2ModPackage(
        const std::filesystem::path& t2modPath,
        const std::filesystem::path& outModsDir,
        const std::filesystem::path& modkitDir = {});

    static LegacyConvertReport ConvertStandaloneLpac(
        const std::filesystem::path& lpacPath,
        const std::string& modId,
        const std::filesystem::path& outModsDir,
        const std::filesystem::path& modkitDir = {});

    // Presets: "ultimate_slashuur", "extended_difficulties", "cold_breath"
    static LegacyConvertReport GenerateLegacyPresetMod(
        const std::string& presetName,
        const std::filesystem::path& outModsDir,
        const std::filesystem::path& modkitDir = {});
};

} // namespace opennexus
