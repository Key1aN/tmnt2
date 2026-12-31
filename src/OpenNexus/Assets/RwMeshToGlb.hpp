#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct MeshPrimitive {
    std::string materialName;
    uint8_t rgba[4]{255, 255, 255, 255};
    std::vector<float> positions; // x, y, z
    std::vector<float> normals;   // nx, ny, nz (optional, same vertex count as positions)
    std::vector<float> uvs;       // u, v (optional)
    std::vector<uint32_t> indices;
};

struct ConvertedMesh {
    std::string name;
    std::vector<MeshPrimitive> primitives;
};

class RwMeshToGlb {
public:
    static bool ParseRwWorld(
        const std::vector<uint8_t>& chunkBytes,
        const std::string& name,
        ConvertedMesh& outMesh,
        std::string& outError);

    static bool ParseRwClump(
        const std::vector<uint8_t>& chunkBytes,
        const std::string& name,
        ConvertedMesh& outMesh,
        std::string& outError);

    // Writes a spec-compliant binary glTF 2.0 (.glb) preserving material names for collision tags.
    static bool WriteGlb(
        const std::filesystem::path& path,
        const ConvertedMesh& mesh,
        std::string& outError);

    static bool LoadGlb(
        const std::vector<uint8_t>& bytes,
        ConvertedMesh& outMesh,
        std::string& outError);

    static bool LoadGlbFile(
        const std::filesystem::path& path,
        ConvertedMesh& outMesh,
        std::string& outError);
};

} // namespace opennexus
