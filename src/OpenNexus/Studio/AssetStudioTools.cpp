#include "Studio/AssetStudioTools.hpp"

#include "Assets/RwMeshToGlb.hpp"

#include <nlohmann/json.hpp>

#include <fstream>

namespace opennexus {

bool AssetStudioTools::ScaffoldNewMod(
    const std::filesystem::path& modsDir,
    const std::string& modId,
    const std::string& displayName,
    bool aiAssisted,
    const std::string& aiDisclosure,
    std::filesystem::path& outModDir,
    std::string& outError) {
    if (modId.empty()) {
        outError = "mod_id cannot be empty.";
        return false;
    }
    std::error_code ec;
    outModDir = modsDir / modId;
    std::filesystem::create_directories(outModDir / "scripts", ec);
    std::filesystem::create_directories(outModDir / "textures", ec);
    std::filesystem::create_directories(outModDir / "models", ec);
    std::filesystem::create_directories(outModDir / "audio", ec);
    std::filesystem::create_directories(outModDir / "shaders", ec);
    std::filesystem::create_directories(outModDir / "levels", ec);

    nlohmann::ordered_json mj = {
        {"id", modId},
        {"name", displayName.empty() ? modId : displayName},
        {"version", "0.1.0"},
        {"engine_api", "1.x"},
        {"author", "Modder"},
        {"category", "gameplay"},
        {"ai_assisted", aiAssisted},
        {"ai_disclosure", aiDisclosure}
    };
    std::ofstream ofs(outModDir / "mod.json", std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed creating mod.json";
        return false;
    }
    ofs << mj.dump(2) << "\n";

    std::ofstream lfs(outModDir / "scripts" / "main.luau", std::ios::binary | std::ios::trunc);
    lfs << "--!strict\nonx.log(\"Mod loaded: \" .. onx.mod.id())\n";
    return true;
}

bool AssetStudioTools::ValidateGlbImport(const std::filesystem::path& glbPath, std::size_t& outTriangles, std::string& outError) {
    outTriangles = 0;
    ConvertedMesh mesh;
    if (!RwMeshToGlb::LoadGlbFile(glbPath, mesh, outError)) return false;
    for (const auto& p : mesh.primitives) {
        outTriangles += p.indices.size() / 3;
    }
    return true;
}

} // namespace opennexus
