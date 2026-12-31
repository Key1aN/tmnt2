#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace opennexus {

struct StoragePaths {
    std::filesystem::path root;
    std::filesystem::path baseDir;
    std::filesystem::path modsDir;
    std::filesystem::path coreModulesDir;
    std::filesystem::path modkitDir;
    std::filesystem::path savesDir;
    std::filesystem::path configDir;
    bool isPortable = false;

    static constexpr const char* kPortableMarkerFile = "portable.txt";

    static StoragePaths Resolve(
        const std::filesystem::path& exeDir,
        const std::optional<std::filesystem::path>& overrideRoot = std::nullopt);

    static bool CreatePortableMarker(const std::filesystem::path& exeDir, std::string& outError);
    static bool RemovePortableMarker(const std::filesystem::path& exeDir, std::string& outError);

    bool EnsureDirectories(std::string& outError) const;
};

} // namespace opennexus
