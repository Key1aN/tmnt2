#pragma once

#include "Assets/AfsExtractor.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct IsoFileRange {
    std::filesystem::path isoPath;
    std::string fileName;
    uint64_t byteOffset = 0;
    uint64_t byteSize = 0;
};

class IsoCabExtractor {
public:
    static bool ListRootFiles(
        const std::filesystem::path& isoPath,
        std::vector<IsoFileRange>& outFiles,
        std::string& outError);

    static bool FindRootFile(
        const std::filesystem::path& isoPath,
        const std::string& fileName,
        IsoFileRange& outRange,
        std::string& outError);

    // Extracts all retail game files from the 3-disc USA ISO set's multi-volume
    // MSCF (MSZIP) cabinets directly into outDir without mounting discs.
    static bool ExtractUsa3DiscCabinets(
        const std::filesystem::path& iso1Path,
        const std::filesystem::path& iso2Path,
        const std::filesystem::path& iso3Path,
        const std::filesystem::path& outDir,
        std::vector<std::filesystem::path>& outExtractedFiles,
        std::string& outError,
        const ExtractProgressFn& progress = nullptr);
};

} // namespace opennexus
