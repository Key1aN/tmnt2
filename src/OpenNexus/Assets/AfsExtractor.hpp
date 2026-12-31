#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace opennexus {

struct ExtractedFileInfo {
    std::filesystem::path outputPath;
    std::string entryName;
    uint64_t size = 0;
    std::string sha256;
};

using ExtractProgressFn = std::function<void(std::size_t current, std::size_t total, const std::string& label)>;

class AfsExtractor {
public:
    static bool Extract(
        const std::filesystem::path& afsPath,
        const std::filesystem::path& outDir,
        std::vector<ExtractedFileInfo>& outFiles,
        std::string& outError,
        const ExtractProgressFn& progress = nullptr);
};

} // namespace opennexus
