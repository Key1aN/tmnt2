#include "Core/StoragePaths.hpp"

#include <cstdlib>
#include <fstream>

namespace opennexus {

namespace {

std::filesystem::path DefaultStandardRoot() {
#if defined(_WIN32)
    if (const char* appData = std::getenv("APPDATA"); appData && appData[0] != '\0') {
        return std::filesystem::path(appData) / "OpenNexus";
    }
    if (const char* userProfile = std::getenv("USERPROFILE"); userProfile && userProfile[0] != '\0') {
        return std::filesystem::path(userProfile) / "AppData" / "Roaming" / "OpenNexus";
    }
    return std::filesystem::current_path() / "OpenNexus";
#else
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && xdg[0] != '\0') {
        return std::filesystem::path(xdg) / "OpenNexus";
    }
    if (const char* home = std::getenv("HOME"); home && home[0] != '\0') {
        return std::filesystem::path(home) / ".local" / "share" / "OpenNexus";
    }
    return std::filesystem::current_path() / "OpenNexus";
#endif
}

} // namespace

StoragePaths StoragePaths::Resolve(
    const std::filesystem::path& exeDir,
    const std::optional<std::filesystem::path>& overrideRoot) {
    StoragePaths paths;
    std::error_code ec;

    if (overrideRoot.has_value() && !overrideRoot->empty()) {
        paths.root = *overrideRoot;
        paths.isPortable = std::filesystem::exists(paths.root / kPortableMarkerFile, ec);
    } else if (!exeDir.empty() && std::filesystem::exists(exeDir / kPortableMarkerFile, ec)) {
        paths.root = exeDir;
        paths.isPortable = true;
    } else {
        paths.root = DefaultStandardRoot();
        paths.isPortable = false;
    }

    paths.baseDir = paths.root / "base";
    paths.modsDir = paths.root / "mods";
    paths.coreModulesDir = paths.root / "core_modules";
    paths.modkitDir = paths.root / "modkit";
    paths.savesDir = paths.root / "saves";
    paths.configDir = paths.root / "config";
    return paths;
}

bool StoragePaths::CreatePortableMarker(const std::filesystem::path& exeDir, std::string& outError) {
    std::error_code ec;
    std::filesystem::create_directories(exeDir, ec);
    if (ec) {
        outError = "Failed to create directory for portable.txt: " + ec.message();
        return false;
    }
    const auto marker = exeDir / kPortableMarkerFile;
    std::ofstream ofs(marker, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed to create portable.txt at: " + marker.string();
        return false;
    }
    return true;
}

bool StoragePaths::RemovePortableMarker(const std::filesystem::path& exeDir, std::string& outError) {
    std::error_code ec;
    const auto marker = exeDir / kPortableMarkerFile;
    if (std::filesystem::exists(marker, ec)) {
        std::filesystem::remove(marker, ec);
        if (ec) {
            outError = "Failed to remove portable.txt: " + ec.message();
            return false;
        }
    }
    return true;
}

bool StoragePaths::EnsureDirectories(std::string& outError) const {
    const std::filesystem::path dirs[] = {
        root, baseDir, modsDir, coreModulesDir, modkitDir, savesDir, configDir
    };
    std::error_code ec;
    for (const auto& d : dirs) {
        std::filesystem::create_directories(d, ec);
        if (ec) {
            outError = "Failed to create directory '" + d.string() + "': " + ec.message();
            return false;
        }
    }
    return true;
}

} // namespace opennexus
