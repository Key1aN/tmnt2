#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

class AssetStudioTools {
public:
    static bool ScaffoldNewMod(
        const std::filesystem::path& modsDir,
        const std::string& modId,
        const std::string& displayName,
        bool aiAssisted,
        const std::string& aiDisclosure,
        std::filesystem::path& outModDir,
        std::string& outError);

    static bool ValidateGlbImport(const std::filesystem::path& glbPath, std::size_t& outTriangles, std::string& outError);
};

} // namespace opennexus
