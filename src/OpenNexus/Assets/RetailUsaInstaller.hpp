#pragma once

#include "Assets/AfsExtractor.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct InstallResult {
    bool ok = false;
    std::string sourceKind;
    std::string tmntDatSha256;
    std::size_t manifestFileCount = 0;
    std::string error;
};

struct VerifyResult {
    bool ok = false;
    std::size_t filesChecked = 0;
    std::vector<std::string> missingFiles;
    std::vector<std::string> mismatchedFiles;
    std::string error;
};

class RetailUsaInstaller {
public:
    static constexpr const char* kCanonicalTmntDatSha256 =
        "cadae3cea3ad60a1f61acf4984f47adb15efccc880fe82c254b332196caa04b2";

    static InstallResult InstallFromFolder(
        const std::filesystem::path& usaFolder,
        const std::filesystem::path& baseDir,
        const std::filesystem::path& modkitDir,
        const std::filesystem::path& schemasSourceDir = {},
        const ExtractProgressFn& progress = nullptr);

    static InstallResult InstallFromIsos(
        const std::filesystem::path& iso1Path,
        const std::filesystem::path& iso2Path,
        const std::filesystem::path& iso3Path,
        const std::filesystem::path& baseDir,
        const std::filesystem::path& modkitDir,
        const std::filesystem::path& schemasSourceDir = {},
        const ExtractProgressFn& progress = nullptr);

    static InstallResult InstallFromZip(
        const std::filesystem::path& zipPath,
        const std::filesystem::path& baseDir,
        const std::filesystem::path& modkitDir,
        const std::filesystem::path& schemasSourceDir = {},
        const ExtractProgressFn& progress = nullptr);

    static VerifyResult VerifyBase(const std::filesystem::path& baseDir);
};

} // namespace opennexus
