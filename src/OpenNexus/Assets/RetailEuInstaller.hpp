#pragma once

#include "Assets/AfsExtractor.hpp"
#include "Assets/RetailUsaInstaller.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct EuInstallResult {
    bool ok = false;
    std::vector<std::string> languagesInstalled;
    std::size_t manifestFileCount = 0;
    bool sourceArchivesDeleted = false;
    std::string error;
};

class RetailEuInstaller {
public:
    static EuInstallResult InstallFromFolder(
        const std::filesystem::path& euFolder,
        const std::filesystem::path& baseDir,
        const std::filesystem::path& modkitDir,
        bool deleteSourceArchivesAfterVerify = false,
        const ExtractProgressFn& progress = nullptr);
};

} // namespace opennexus
