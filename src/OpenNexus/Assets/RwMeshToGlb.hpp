#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct SkeletonNode {
    std::string name;
    int parentIndex = -1;
    int hanimNodeId = -1;
    float translation[3]{0.0f, 0.0f, 0.0f};
    float rotation[4]{0.0f, 0.0f, 0.0f, 1.0f}; // x, y, z, w unit quaternion
    float scale[3]{1.0f, 1.0f, 1.0f};
};

struct SkinData {
    std::vector<int> jointNodeIndices;       // bone index -> index into ConvertedMesh::nodes
    std::vector<float> inverseBindMatrices;  // 16 floats per joint (column-major)
};

struct AnimChannel {
    int targetNode = -1;
    std::vector<float> times;
    std::vector<float> rotations;    // 4 floats per keyframe (x, y, z, w)
    std::vector<float> translations; // 3 floats per keyframe (x, y, z)
};

struct AnimationClip {
    std::string name;
    float duration = 0.0f;
    std::vector<AnimChannel> channels;
};

struct MeshPrimitive {
    std::string materialName;
    int frameIndex = -1;
    uint8_t rgba[4]{255, 255, 255, 255};
    std::vector<float> positions;   // x, y, z
    std::vector<float> normals;     // nx, ny, nz (optional, same vertex count as positions)
    std::vector<float> uvs;         // u, v (optional)
    std::vector<uint8_t> colors;    // r, g, b, a (optional prelit COLOR_0)
    std::vector<uint8_t> joints;    // 4 bone indices per vertex (JOINTS_0)
    std::vector<float> weights;     // 4 normalized weights per vertex (WEIGHTS_0)
    std::vector<uint32_t> indices;
};

struct ConvertedMesh {
    std::string name;
    std::vector<MeshPrimitive> primitives;
    std::vector<SkeletonNode> nodes;
    SkinData skin;
    std::vector<AnimationClip> animations;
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

    // Parses a RenderWare RtAnimAnimation (0x001B, typeId == 1, 36B/keyframe) chunk.
    // Maps bone indices through outMesh.skin.jointNodeIndices when skinned.
    static bool ParseRtAnimAnimation(
        const std::vector<uint8_t>& chunkBytes,
        const std::string& name,
        const ConvertedMesh& skeletonRef,
        AnimationClip& outClip,
        std::string& outError);

    // Writes a spec-compliant binary glTF 2.0 (.glb) preserving material names,
    // skeletal hierarchy (TRS), skin weights/inverseBindMatrices, prelit colors, and animations.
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
