#pragma once

#include <filesystem>
#include <string>

namespace opennexus {

struct ModkitExportResult {
    bool ok = false;
    std::size_t schemasCopied = 0;
    std::size_t guidesWritten = 0;
    std::size_t templatesWritten = 0;
    std::size_t baseFilesIndexed = 0;
    std::size_t moviesIndexed = 0;
    std::size_t audioBanksIndexed = 0;
    std::size_t stageAssetsIndexed = 0;
    std::string error;
};

class ModkitExporter {
public:
    static ModkitExportResult Export(
        const std::filesystem::path& baseDir,
        const std::filesystem::path& modkitDir,
        const std::filesystem::path& schemasSourceDir = {});
};

} // namespace opennexus
