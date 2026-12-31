#include "Assets/RwMeshToGlb.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>

namespace opennexus {

namespace {

uint16_t ReadU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

float ReadF32LE(const uint8_t* p) {
    uint32_t u = ReadU32LE(p);
    float f = 0.0f;
    std::memcpy(&f, &u, sizeof(float));
    return f;
}

void WriteU32LE(std::vector<uint8_t>& dst, uint32_t v) {
    dst.push_back(static_cast<uint8_t>(v & 0xFFu));
    dst.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    dst.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    dst.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
}

void AppendBytes(std::vector<uint8_t>& dst, const void* src, std::size_t n) {
    const auto* b = static_cast<const uint8_t*>(src);
    dst.insert(dst.end(), b, b + n);
}

void Pad4(std::vector<uint8_t>& dst, uint8_t fill) {
    while ((dst.size() & 3u) != 0) dst.push_back(fill);
}

struct RwMatInfo {
    std::string name;
    uint8_t rgba[4]{255, 255, 255, 255};
};

std::vector<RwMatInfo> ParseMaterialList(const uint8_t* p, std::size_t sz) {
    std::vector<RwMatInfo> mats;
    std::size_t pos = 0;
    const uint8_t* end = p + sz;

    while (pos + 12 <= sz) {
        const uint32_t cid = ReadU32LE(p + pos);
        const uint32_t csz = ReadU32LE(p + pos + 4);
        if (p + pos + 12 + csz > end) break;

        if (cid == 0x0007u) { // rwID_MATERIAL
            RwMatInfo mi;
            std::size_t mp = pos + 12;
            const std::size_t mend = mp + csz;
            while (mp + 12 <= mend) {
                const uint32_t mid = ReadU32LE(p + mp);
                const uint32_t msz = ReadU32LE(p + mp + 4);
                if (mp + 12 + msz > mend) break;
                if (mid == 0x0001u && msz >= 8) {
                    // flags(4), RwRGBA(4)
                    std::memcpy(mi.rgba, p + mp + 12 + 4, 4);
                } else if (mid == 0x0006u) { // rwID_TEXTURE
                    std::size_t tp = mp + 12;
                    const std::size_t tend = tp + msz;
                    while (tp + 12 <= tend) {
                        const uint32_t tid = ReadU32LE(p + tp);
                        const uint32_t tsz = ReadU32LE(p + tp + 4);
                        if (tp + 12 + tsz > tend) break;
                        if (tid == 0x0002u && mi.name.empty()) { // first String is texture name
                            const char* s = reinterpret_cast<const char*>(p + tp + 12);
                            mi.name = std::string(s, strnlen(s, tsz));
                            break;
                        }
                        tp += 12 + tsz;
                    }
                }
                mp += 12 + msz;
            }
            mats.push_back(std::move(mi));
        }
        pos += 12 + csz;
    }
    return mats;
}

void ComputeTriNormal(
    const float* v0, const float* v1, const float* v2, float outN[3]) {
    const float ax = v1[0] - v0[0], ay = v1[1] - v0[1], az = v1[2] - v0[2];
    const float bx = v2[0] - v0[0], by = v2[1] - v0[1], bz = v2[2] - v0[2];
    float nx = ay * bz - az * by;
    float ny = az * bx - ax * bz;
    float nz = ax * by - ay * bx;
    const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
    if (len > 1e-6f) {
        nx /= len; ny /= len; nz /= len;
    } else {
        nx = 0.0f; ny = 1.0f; nz = 0.0f;
    }
    outN[0] = nx; outN[1] = ny; outN[2] = nz;
}

void TraverseWorldSectors(
    const uint8_t* p,
    std::size_t sz,
    uint32_t worldFlags,
    const std::vector<RwMatInfo>& mats,
    std::map<uint32_t, MeshPrimitive>& outPrims) {
    std::size_t pos = 0;
    while (pos + 12 <= sz) {
        const uint32_t cid = ReadU32LE(p + pos);
        const uint32_t csz = ReadU32LE(p + pos + 4);
        if (pos + 12 + csz > sz) break;

        if (cid == 0x000Au) { // rwID_PLANESECTOR
            TraverseWorldSectors(p + pos + 12, csz, worldFlags, mats, outPrims);
        } else if (cid == 0x0009u) { // rwID_ATOMICSECTOR
            const uint8_t* sp = p + pos + 12;
            if (csz >= 12 && ReadU32LE(sp) == 0x0001u) {
                const uint32_t stSz = ReadU32LE(sp + 4);
                const uint8_t* st = sp + 12;
                if (stSz >= 44 && 12u + stSz <= csz) {
                    const uint32_t matBase = ReadU32LE(st + 0);
                    const uint32_t numTris = ReadU32LE(st + 4);
                    const uint32_t numVerts = ReadU32LE(st + 8);
                    // bbox(24) + collSectorPresent(4) + unused(4) => vertex data starts at +44
                    if (numTris > 0 && numVerts > 0) {
                        std::size_t cur = 44;
                        const std::size_t vBytes = static_cast<std::size_t>(numVerts) * 12u;
                        if (cur + vBytes <= stSz) {
                            const uint8_t* vPtr = st + cur;
                            cur += vBytes;

                            const bool hasNormals = (worldFlags & 0x10u) != 0;
                            const bool hasPrelit  = (worldFlags & 0x08u) != 0;
                            const bool hasTex1    = (worldFlags & 0x04u) != 0;
                            const bool hasTex2    = (worldFlags & 0x80u) != 0;
                            const uint32_t numTexSets = hasTex2 ? ((worldFlags >> 16) & 0xFFu) : (hasTex1 ? 1u : 0u);

                            if (hasNormals) cur += static_cast<std::size_t>(numVerts) * 4u; // compressed RwV3dNormal
                            if (hasPrelit)  cur += static_cast<std::size_t>(numVerts) * 4u; // RwRGBA
                            const uint8_t* uvPtr = nullptr;
                            if (numTexSets > 0 && cur + static_cast<std::size_t>(numVerts) * 8u <= stSz) {
                                uvPtr = st + cur;
                                cur += static_cast<std::size_t>(numVerts) * 8u * numTexSets;
                            }

                            const std::size_t triBytes = static_cast<std::size_t>(numTris) * 8u;
                            if (cur + triBytes <= stSz) {
                                const uint8_t* tPtr = st + cur;
                                for (uint32_t ti = 0; ti < numTris; ++ti) {
                                    const uint16_t matLocal = ReadU16LE(tPtr + ti * 8 + 0);
                                    const uint16_t i0 = ReadU16LE(tPtr + ti * 8 + 2);
                                    const uint16_t i1 = ReadU16LE(tPtr + ti * 8 + 4);
                                    const uint16_t i2 = ReadU16LE(tPtr + ti * 8 + 6);
                                    if (i0 >= numVerts || i1 >= numVerts || i2 >= numVerts) continue;

                                    const uint32_t matIdx = matBase + matLocal;
                                    auto& prim = outPrims[matIdx];
                                    if (prim.positions.empty()) {
                                        if (matIdx < mats.size()) {
                                            prim.materialName = mats[matIdx].name;
                                            std::memcpy(prim.rgba, mats[matIdx].rgba, 4);
                                        } else {
                                            prim.materialName = "mat_" + std::to_string(matIdx);
                                        }
                                    }

                                    const uint16_t idxs[3] = {i0, i1, i2};
                                    float fv[3][3];
                                    for (int k = 0; k < 3; ++k) {
                                        fv[k][0] = ReadF32LE(vPtr + idxs[k] * 12 + 0);
                                        fv[k][1] = ReadF32LE(vPtr + idxs[k] * 12 + 4);
                                        fv[k][2] = ReadF32LE(vPtr + idxs[k] * 12 + 8);
                                    }
                                    float nrm[3];
                                    ComputeTriNormal(fv[0], fv[1], fv[2], nrm);

                                    const uint32_t baseV = static_cast<uint32_t>(prim.positions.size() / 3);
                                    for (int k = 0; k < 3; ++k) {
                                        prim.positions.push_back(fv[k][0]);
                                        prim.positions.push_back(fv[k][1]);
                                        prim.positions.push_back(fv[k][2]);
                                        prim.normals.push_back(nrm[0]);
                                        prim.normals.push_back(nrm[1]);
                                        prim.normals.push_back(nrm[2]);
                                        if (uvPtr) {
                                            prim.uvs.push_back(ReadF32LE(uvPtr + idxs[k] * 8 + 0));
                                            prim.uvs.push_back(ReadF32LE(uvPtr + idxs[k] * 8 + 4));
                                        } else {
                                            prim.uvs.push_back(0.0f);
                                            prim.uvs.push_back(0.0f);
                                        }
                                        prim.indices.push_back(baseV + k);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        pos += 12 + csz;
    }
}

void ParseGeometryChunk(
    const uint8_t* p, std::size_t sz, std::vector<MeshPrimitive>& outPrims) {
    std::vector<RwMatInfo> mats;
    std::size_t pos = 0;
    const uint8_t* stPtr = nullptr;
    std::size_t stSz = 0;

    while (pos + 12 <= sz) {
        const uint32_t cid = ReadU32LE(p + pos);
        const uint32_t csz = ReadU32LE(p + pos + 4);
        if (pos + 12 + csz > sz) break;
        if (cid == 0x0001u && !stPtr) {
            stPtr = p + pos + 12;
            stSz = csz;
        } else if (cid == 0x0008u) {
            mats = ParseMaterialList(p + pos + 12, csz);
        }
        pos += 12 + csz;
    }
    if (!stPtr || stSz < 16) return;

    const uint32_t flags = ReadU32LE(stPtr + 0);
    const uint32_t numTris = ReadU32LE(stPtr + 4);
    const uint32_t numVerts = ReadU32LE(stPtr + 8);
    if (numTris == 0 || numVerts == 0) return;

    std::size_t cur = 16;
    const bool isNative = (flags & 0x01000000u) != 0;
    if (isNative) return;

    const bool hasPrelit = (flags & 0x08u) != 0;
    const uint32_t numTexSets = (flags & 0x00FF0000u) ? ((flags >> 16) & 0xFFu) : ((flags & 0x04u) ? 1u : 0u);
    const bool hasPos = (flags & 0x02u) != 0 || (flags & 0x01u) != 0;
    const bool hasNrm = (flags & 0x10u) != 0;

    if (hasPrelit) cur += static_cast<std::size_t>(numVerts) * 4u;
    const uint8_t* uvPtr = nullptr;
    if (numTexSets > 0 && cur + static_cast<std::size_t>(numVerts) * 8u <= stSz) {
        uvPtr = stPtr + cur;
        cur += static_cast<std::size_t>(numVerts) * 8u * numTexSets;
    }
    const uint8_t* triPtr = nullptr;
    if (cur + static_cast<std::size_t>(numTris) * 8u <= stSz) {
        triPtr = stPtr + cur;
        cur += static_cast<std::size_t>(numTris) * 8u;
    }
    cur += 16; // bounding sphere (cx,cy,cz,r)
    if (cur + 8 > stSz) return;
    const uint32_t flagPos = ReadU32LE(stPtr + cur);
    const uint32_t flagNrm = ReadU32LE(stPtr + cur + 4);
    cur += 8;

    const uint8_t* vPtr = nullptr;
    if ((flagPos || hasPos) && cur + static_cast<std::size_t>(numVerts) * 12u <= stSz) {
        vPtr = stPtr + cur;
        cur += static_cast<std::size_t>(numVerts) * 12u;
    }
    const uint8_t* nPtr = nullptr;
    if ((flagNrm || hasNrm) && cur + static_cast<std::size_t>(numVerts) * 12u <= stSz) {
        nPtr = stPtr + cur;
    }
    if (!vPtr || !triPtr) return;

    std::map<uint16_t, MeshPrimitive> grouped;
    for (uint32_t ti = 0; ti < numTris; ++ti) {
        // RW Geometry triangle order: v1, v0, matId, v2
        const uint16_t i1 = ReadU16LE(triPtr + ti * 8 + 0);
        const uint16_t i0 = ReadU16LE(triPtr + ti * 8 + 2);
        const uint16_t matId = ReadU16LE(triPtr + ti * 8 + 4);
        const uint16_t i2 = ReadU16LE(triPtr + ti * 8 + 6);
        if (i0 >= numVerts || i1 >= numVerts || i2 >= numVerts) continue;

        auto& prim = grouped[matId];
        if (prim.positions.empty()) {
            if (matId < mats.size()) {
                prim.materialName = mats[matId].name;
                std::memcpy(prim.rgba, mats[matId].rgba, 4);
            } else {
                prim.materialName = "mat_" + std::to_string(matId);
            }
        }

        const uint16_t idxs[3] = {i0, i1, i2};
        const uint32_t baseV = static_cast<uint32_t>(prim.positions.size() / 3);
        for (int k = 0; k < 3; ++k) {
            prim.positions.push_back(ReadF32LE(vPtr + idxs[k] * 12 + 0));
            prim.positions.push_back(ReadF32LE(vPtr + idxs[k] * 12 + 4));
            prim.positions.push_back(ReadF32LE(vPtr + idxs[k] * 12 + 8));
            if (nPtr) {
                prim.normals.push_back(ReadF32LE(nPtr + idxs[k] * 12 + 0));
                prim.normals.push_back(ReadF32LE(nPtr + idxs[k] * 12 + 4));
                prim.normals.push_back(ReadF32LE(nPtr + idxs[k] * 12 + 8));
            } else {
                prim.normals.push_back(0.0f);
                prim.normals.push_back(1.0f);
                prim.normals.push_back(0.0f);
            }
            if (uvPtr) {
                prim.uvs.push_back(ReadF32LE(uvPtr + idxs[k] * 8 + 0));
                prim.uvs.push_back(ReadF32LE(uvPtr + idxs[k] * 8 + 4));
            } else {
                prim.uvs.push_back(0.0f);
                prim.uvs.push_back(0.0f);
            }
            prim.indices.push_back(baseV + k);
        }
    }

    for (auto& [_, prim] : grouped) outPrims.push_back(std::move(prim));
}

} // namespace

bool RwMeshToGlb::ParseRwWorld(
    const std::vector<uint8_t>& chunkBytes,
    const std::string& name,
    ConvertedMesh& outMesh,
    std::string& outError) {
    outMesh = ConvertedMesh{};
    outMesh.name = name;
    if (chunkBytes.size() < 12 || ReadU32LE(chunkBytes.data()) != 0x000Bu) {
        outError = "Not a RenderWare World (0x000B) chunk.";
        return false;
    }

    const uint32_t worldSize = ReadU32LE(chunkBytes.data() + 4);
    const std::size_t end = std::min<std::size_t>(chunkBytes.size(), 12u + worldSize);
    std::size_t pos = 12;
    uint32_t worldFlags = 0;
    std::vector<RwMatInfo> mats;
    std::map<uint32_t, MeshPrimitive> grouped;

    while (pos + 12 <= end) {
        const uint32_t cid = ReadU32LE(chunkBytes.data() + pos);
        const uint32_t csz = ReadU32LE(chunkBytes.data() + pos + 4);
        if (pos + 12 + csz > end) break;
        if (cid == 0x0001u && csz >= 4) {
            // rootIsWorld(4), invOrigin(12), numTriangles(4), numVertices(4), numPlaneSectors(4), numAtomicSectors(4), colSectorSize(4), flags(4)
            if (csz >= 40) worldFlags = ReadU32LE(chunkBytes.data() + pos + 12 + 36);
        } else if (cid == 0x0008u) {
            mats = ParseMaterialList(chunkBytes.data() + pos + 12, csz);
        } else if (cid == 0x000Au || cid == 0x0009u) {
            TraverseWorldSectors(chunkBytes.data() + pos, 12u + csz, worldFlags, mats, grouped);
        }
        pos += 12 + csz;
    }

    for (auto& [_, prim] : grouped) outMesh.primitives.push_back(std::move(prim));
    if (outMesh.primitives.empty()) {
        outError = "No geometry triangles extracted from RW World '" + name + "'.";
        return false;
    }
    return true;
}

bool RwMeshToGlb::ParseRwClump(
    const std::vector<uint8_t>& chunkBytes,
    const std::string& name,
    ConvertedMesh& outMesh,
    std::string& outError) {
    outMesh = ConvertedMesh{};
    outMesh.name = name;
    if (chunkBytes.size() < 12 || ReadU32LE(chunkBytes.data()) != 0x0010u) {
        outError = "Not a RenderWare Clump (0x0010) chunk.";
        return false;
    }

    const uint32_t clumpSz = ReadU32LE(chunkBytes.data() + 4);
    const std::size_t end = std::min<std::size_t>(chunkBytes.size(), 12u + clumpSz);
    std::size_t pos = 12;

    while (pos + 12 <= end) {
        const uint32_t cid = ReadU32LE(chunkBytes.data() + pos);
        const uint32_t csz = ReadU32LE(chunkBytes.data() + pos + 4);
        if (pos + 12 + csz > end) break;
        if (cid == 0x001Au) { // rwID_GEOMETRYLIST
            std::size_t gp = pos + 12;
            const std::size_t gend = gp + csz;
            while (gp + 12 <= gend) {
                const uint32_t gid = ReadU32LE(chunkBytes.data() + gp);
                const uint32_t gsz = ReadU32LE(chunkBytes.data() + gp + 4);
                if (gp + 12 + gsz > gend) break;
                if (gid == 0x000Fu) { // rwID_GEOMETRY
                    ParseGeometryChunk(chunkBytes.data() + gp + 12, gsz, outMesh.primitives);
                }
                gp += 12 + gsz;
            }
        }
        pos += 12 + csz;
    }

    if (outMesh.primitives.empty()) {
        outError = "No geometry primitives extracted from RW Clump '" + name + "'.";
        return false;
    }
    return true;
}

bool RwMeshToGlb::WriteGlb(
    const std::filesystem::path& path,
    const ConvertedMesh& mesh,
    std::string& outError) {
    if (mesh.primitives.empty()) {
        outError = "Cannot write empty mesh to GLB.";
        return false;
    }

    std::vector<uint8_t> bin;
    nlohmann::ordered_json bufferViews = nlohmann::ordered_json::array();
    nlohmann::ordered_json accessors = nlohmann::ordered_json::array();
    nlohmann::ordered_json materials = nlohmann::ordered_json::array();
    nlohmann::ordered_json gltfPrims = nlohmann::ordered_json::array();

    auto addView = [&](const void* data, std::size_t byteLen, int target) -> int {
        Pad4(bin, 0);
        const std::size_t offset = bin.size();
        AppendBytes(bin, data, byteLen);
        const int idx = static_cast<int>(bufferViews.size());
        bufferViews.push_back({
            {"buffer", 0},
            {"byteOffset", offset},
            {"byteLength", byteLen},
            {"target", target}
        });
        return idx;
    };

    for (std::size_t pi = 0; pi < mesh.primitives.size(); ++pi) {
        const auto& prim = mesh.primitives[pi];
        const std::size_t vertCount = prim.positions.size() / 3;
        if (vertCount == 0 || prim.indices.empty()) continue;

        float mn[3] = {prim.positions[0], prim.positions[1], prim.positions[2]};
        float mx[3] = {mn[0], mn[1], mn[2]};
        for (std::size_t i = 0; i < vertCount; ++i) {
            for (int k = 0; k < 3; ++k) {
                mn[k] = std::min(mn[k], prim.positions[i * 3 + k]);
                mx[k] = std::max(mx[k], prim.positions[i * 3 + k]);
            }
        }

        const int posView = addView(prim.positions.data(), prim.positions.size() * sizeof(float), 34962);
        const int posAcc = static_cast<int>(accessors.size());
        accessors.push_back({
            {"bufferView", posView},
            {"componentType", 5126}, // FLOAT
            {"count", vertCount},
            {"type", "VEC3"},
            {"min", {mn[0], mn[1], mn[2]}},
            {"max", {mx[0], mx[1], mx[2]}}
        });

        nlohmann::ordered_json attrs = {{"POSITION", posAcc}};

        if (prim.normals.size() == prim.positions.size()) {
            const int nView = addView(prim.normals.data(), prim.normals.size() * sizeof(float), 34962);
            const int nAcc = static_cast<int>(accessors.size());
            accessors.push_back({
                {"bufferView", nView},
                {"componentType", 5126},
                {"count", vertCount},
                {"type", "VEC3"}
            });
            attrs["NORMAL"] = nAcc;
        }

        if (prim.uvs.size() == vertCount * 2) {
            const int uView = addView(prim.uvs.data(), prim.uvs.size() * sizeof(float), 34962);
            const int uAcc = static_cast<int>(accessors.size());
            accessors.push_back({
                {"bufferView", uView},
                {"componentType", 5126},
                {"count", vertCount},
                {"type", "VEC2"}
            });
            attrs["TEXCOORD_0"] = uAcc;
        }

        const int iView = addView(prim.indices.data(), prim.indices.size() * sizeof(uint32_t), 34963);
        const int iAcc = static_cast<int>(accessors.size());
        accessors.push_back({
            {"bufferView", iView},
            {"componentType", 5125}, // UNSIGNED_INT
            {"count", prim.indices.size()},
            {"type", "SCALAR"}
        });

        const int matIdx = static_cast<int>(materials.size());
        materials.push_back({
            {"name", prim.materialName},
            {"pbrMetallicRoughness", {
                {"baseColorFactor", {
                    prim.rgba[0] / 255.0f,
                    prim.rgba[1] / 255.0f,
                    prim.rgba[2] / 255.0f,
                    prim.rgba[3] / 255.0f
                }},
                {"metallicFactor", 0.0f},
                {"roughnessFactor", 0.8f}
            }}
        });

        gltfPrims.push_back({
            {"attributes", attrs},
            {"indices", iAcc},
            {"material", matIdx}
        });
    }

    Pad4(bin, 0);

    nlohmann::ordered_json gltf = {
        {"asset", {{"version", "2.0"}, {"generator", "OpenNexus"}}},
        {"scene", 0},
        {"scenes", nlohmann::ordered_json::array({{{"nodes", {0}}}})},
        {"nodes", nlohmann::ordered_json::array({{{"mesh", 0}, {"name", mesh.name}}})},
        {"meshes", nlohmann::ordered_json::array({{{"name", mesh.name}, {"primitives", gltfPrims}}})},
        {"materials", materials},
        {"buffers", nlohmann::ordered_json::array({{{"byteLength", bin.size()}}})},
        {"bufferViews", bufferViews},
        {"accessors", accessors}
    };

    std::string jsonStr = gltf.dump();
    std::vector<uint8_t> jsonBytes(jsonStr.begin(), jsonStr.end());
    Pad4(jsonBytes, 0x20); // space-pad JSON chunk per glTF 2.0 spec

    std::vector<uint8_t> out;
    const uint32_t totalLen = static_cast<uint32_t>(12 + 8 + jsonBytes.size() + 8 + bin.size());
    WriteU32LE(out, 0x46546C67u); // "glTF"
    WriteU32LE(out, 2u);          // version 2
    WriteU32LE(out, totalLen);

    WriteU32LE(out, static_cast<uint32_t>(jsonBytes.size()));
    WriteU32LE(out, 0x4E4F534Au); // "JSON"
    AppendBytes(out, jsonBytes.data(), jsonBytes.size());

    WriteU32LE(out, static_cast<uint32_t>(bin.size()));
    WriteU32LE(out, 0x004E4942u); // "BIN\0"
    AppendBytes(out, bin.data(), bin.size());

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed creating GLB file: " + path.string();
        return false;
    }
    ofs.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return ofs.good();
}

bool RwMeshToGlb::LoadGlb(
    const std::vector<uint8_t>& bytes,
    ConvertedMesh& outMesh,
    std::string& outError) {
    outMesh = ConvertedMesh{};
    if (bytes.size() < 20 || ReadU32LE(bytes.data()) != 0x46546C67u || ReadU32LE(bytes.data() + 4) != 2u) {
        outError = "Invalid binary glTF 2.0 header.";
        return false;
    }

    std::size_t pos = 12;
    std::string jsonText;
    const uint8_t* binData = nullptr;
    std::size_t binSize = 0;

    while (pos + 8 <= bytes.size()) {
        const uint32_t clen = ReadU32LE(bytes.data() + pos);
        const uint32_t ctype = ReadU32LE(bytes.data() + pos + 4);
        if (pos + 8 + clen > bytes.size()) break;
        if (ctype == 0x4E4F534Au) {
            jsonText.assign(reinterpret_cast<const char*>(bytes.data() + pos + 8), clen);
        } else if (ctype == 0x004E4942u) {
            binData = bytes.data() + pos + 8;
            binSize = clen;
        }
        pos += 8 + clen;
    }

    if (jsonText.empty() || !binData) {
        outError = "GLB missing JSON or BIN chunk.";
        return false;
    }

    nlohmann::json j;
    try {
        j = nlohmann::json::parse(jsonText);
    } catch (const std::exception& e) {
        outError = std::string("Invalid GLB JSON: ") + e.what();
        return false;
    }

    const auto& views = j.at("bufferViews");
    const auto& accs = j.at("accessors");
    const auto& mats = j.value("materials", nlohmann::json::array());
    const auto& mesh0 = j.at("meshes").at(0);
    outMesh.name = mesh0.value("name", "mesh");

    auto readFloats = [&](int accIdx, std::size_t comps, std::vector<float>& dst) -> bool {
        const auto& a = accs.at(accIdx);
        const auto& v = views.at(a.at("bufferView").get<int>());
        const std::size_t off = v.at("byteOffset").get<std::size_t>();
        const std::size_t cnt = a.at("count").get<std::size_t>() * comps;
        if (off + cnt * sizeof(float) > binSize) return false;
        dst.resize(cnt);
        std::memcpy(dst.data(), binData + off, cnt * sizeof(float));
        return true;
    };

    for (const auto& p : mesh0.at("primitives")) {
        MeshPrimitive mp;
        const int matIdx = p.value("material", -1);
        if (matIdx >= 0 && static_cast<std::size_t>(matIdx) < mats.size()) {
            const auto& m = mats[matIdx];
            mp.materialName = m.value("name", "");
            if (m.contains("pbrMetallicRoughness") && m["pbrMetallicRoughness"].contains("baseColorFactor")) {
                const auto& cf = m["pbrMetallicRoughness"]["baseColorFactor"];
                for (int k = 0; k < 4 && k < static_cast<int>(cf.size()); ++k) {
                    mp.rgba[k] = static_cast<uint8_t>(std::clamp(cf[k].get<float>() * 255.0f, 0.0f, 255.0f));
                }
            }
        }
        const auto& attrs = p.at("attributes");
        if (!readFloats(attrs.at("POSITION").get<int>(), 3, mp.positions)) continue;
        if (attrs.contains("NORMAL")) readFloats(attrs.at("NORMAL").get<int>(), 3, mp.normals);
        if (attrs.contains("TEXCOORD_0")) readFloats(attrs.at("TEXCOORD_0").get<int>(), 2, mp.uvs);

        const int iAccIdx = p.at("indices").get<int>();
        const auto& ia = accs.at(iAccIdx);
        const auto& iv = views.at(ia.at("bufferView").get<int>());
        const std::size_t ioff = iv.at("byteOffset").get<std::size_t>();
        const std::size_t icnt = ia.at("count").get<std::size_t>();
        if (ioff + icnt * sizeof(uint32_t) > binSize) continue;
        mp.indices.resize(icnt);
        std::memcpy(mp.indices.data(), binData + ioff, icnt * sizeof(uint32_t));
        outMesh.primitives.push_back(std::move(mp));
    }
    return !outMesh.primitives.empty();
}

bool RwMeshToGlb::LoadGlbFile(
    const std::filesystem::path& path,
    ConvertedMesh& outMesh,
    std::string& outError) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        outError = "Failed opening GLB file: " + path.string();
        return false;
    }
    const std::streamsize sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<std::size_t>(sz > 0 ? sz : 0));
    if (sz > 0) ifs.read(reinterpret_cast<char*>(buf.data()), sz);
    return LoadGlb(buf, outMesh, outError);
}

} // namespace opennexus
