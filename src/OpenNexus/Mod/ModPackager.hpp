#pragma once

#include <filesystem>
#include <string>

namespace opennexus {

struct ModUpdateInfo {
    bool updateAvailable = false;
    std::string latestVersion;
    std::string downloadUrl;
    std::string releaseUrl;
    std::string changelog;
};

class ModPackager {
public:
    static bool PackageFolderToOnx(
        const std::filesystem::path& modFolder,
        const std::filesystem::path& outOnxPath,
        std::string& outError);

    static bool InstallPackageFile(
        const std::filesystem::path& archivePath,
        const std::filesystem::path& modsDir,
        const std::filesystem::path& modkitDir,
        std::filesystem::path& outInstalledPath,
        std::string& outError);

    // Supports both OpenNexus catalog JSON and GitHub Releases API JSON.
    static bool ParseUpdateInfo(
        const std::string& jsonText,
        const std::string& currentVersion,
        ModUpdateInfo& outInfo,
        std::string& outError);
};

} // namespace opennexus
