#include "Assets/RwMeshToGlb.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>
#include <unordered_map>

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

int32_t ReadI32LE(const uint8_t* p) {
    return static_cast<int32_t>(ReadU32LE(p));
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

void DecomposeRwBasisToTrs(
    const float r[3], const float u[3], const float a[3], const float p[3],
    float outT[3], float outQ[4], float outS[3]) {
    outT[0] = p[0]; outT[1] = p[1]; outT[2] = p[2];

    float sx = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    float sy = std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    float sz = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
    if (sx < 1e-6f) sx = 1.0f;
    if (sy < 1e-6f) sy = 1.0f;
    if (sz < 1e-6f) sz = 1.0f;
    outS[0] = sx; outS[1] = sy; outS[2] = sz;

    // Columns are normalized right, up, at
    const float m00 = r[0] / sx, m01 = u[0] / sy, m02 = a[0] / sz;
    const float m10 = r[1] / sx, m11 = u[1] / sy, m12 = a[1] / sz;
    const float m20 = r[2] / sx, m21 = u[2] / sy, m22 = a[2] / sz;

    const float trace = m00 + m11 + m22;
    float qx = 0.0f, qy = 0.0f, qz = 0.0f, qw = 1.0f;
    if (trace > 0.0f) {
        const float s = 0.5f / std::sqrt(trace + 1.0f);
        qw = 0.25f / s;
        qx = (m21 - m12) * s;
        qy = (m02 - m20) * s;
        qz = (m10 - m01) * s;
    } else if (m00 > m11 && m00 > m22) {
        const float s = 2.0f * std::sqrt(std::max(1e-8f, 1.0f + m00 - m11 - m22));
        qw = (m21 - m12) / s;
        qx = 0.25f * s;
        qy = (m01 + m10) / s;
        qz = (m02 + m20) / s;
    } else if (m11 > m22) {
        const float s = 2.0f * std::sqrt(std::max(1e-8f, 1.0f + m11 - m00 - m22));
        qw = (m02 - m20) / s;
        qx = (m01 + m10) / s;
        qy = 0.25f * s;
        qz = (m12 + m21) / s;
    } else {
        const float s = 2.0f * std::sqrt(std::max(1e-8f, 1.0f + m22 - m00 - m11));
        qw = (m10 - m01) / s;
        qx = (m02 + m20) / s;
        qy = (m12 + m21) / s;
        qz = 0.25f * s;
    }
    const float qlen = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
    if (qlen > 1e-6f) { qx /= qlen; qy /= qlen; qz /= qlen; qw /= qlen; }
    outQ[0] = qx; outQ[1] = qy; outQ[2] = qz; outQ[3] = qw;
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
                    std::memcpy(mi.rgba, p + mp + 12 + 4, 4);
                } else if (mid == 0x0006u) { // rwID_TEXTURE
                    std::size_t tp = mp + 12;
                    const std::size_t tend = tp + msz;
                    while (tp + 12 <= tend) {
                        const uint32_t tid = ReadU32LE(p + tp);
                        const uint32_t tsz = ReadU32LE(p + tp + 4);
                        if (tp + 12 + tsz > tend) break;
                        if (tid == 0x0002u && mi.name.empty()) {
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

void ComputeTriNormal(const float* v0, const float* v1, const float* v2, float outN[3]) {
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

                            if (hasNormals) cur += static_cast<std::size_t>(numVerts) * 4u;
                            if (hasPrelit)  cur += static_cast<std::size_t>(numVerts) * 4u;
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

struct ParsedSkinChunk {
    bool valid = false;
    uint8_t numBones = 0;
    std::vector<uint8_t> vertexBoneIndices; // nv * 4
    std::vector<float> vertexBoneWeights;   // nv * 4
    std::vector<float> inverseBindMatrices; // numBones * 16
};

ParsedSkinChunk ParseSkinPlugin(const uint8_t* p, std::size_t sz, uint32_t numVerts) {
    ParsedSkinChunk sc;
    if (sz < 4) return sc;
    const uint8_t numBones = p[0];
    const uint8_t numUsedBones = p[1];
    // p[2] = maxWeightsPerVertex, p[3] = pad
    std::size_t cur = 4 + numUsedBones;
    const std::size_t idxBytes = static_cast<std::size_t>(numVerts) * 4u;
    const std::size_t wtBytes = static_cast<std::size_t>(numVerts) * 16u;
    const std::size_t ibmBytes = static_cast<std::size_t>(numBones) * 64u;
    if (numBones == 0 || cur + idxBytes + wtBytes + ibmBytes > sz) return sc;

    sc.numBones = numBones;
    sc.vertexBoneIndices.assign(p + cur, p + cur + idxBytes);
    cur += idxBytes;

    sc.vertexBoneWeights.resize(static_cast<std::size_t>(numVerts) * 4u);
    std::memcpy(sc.vertexBoneWeights.data(), p + cur, wtBytes);
    cur += wtBytes;

    sc.inverseBindMatrices.resize(static_cast<std::size_t>(numBones) * 16u);
    for (uint8_t bi = 0; bi < numBones; ++bi) {
        float* m = sc.inverseBindMatrices.data() + static_cast<std::size_t>(bi) * 16u;
        std::memcpy(m, p + cur + static_cast<std::size_t>(bi) * 64u, 64);
        // Clear RenderWare internal matrix flags column (column 3 must be 0,0,0,1 in glTF)
        m[3] = 0.0f; m[7] = 0.0f; m[11] = 0.0f; m[15] = 1.0f;
    }
    sc.valid = true;
    return sc;
}

void ParseGeometryChunk(
    const uint8_t* p,
    std::size_t sz,
    int attachedFrameIndex,
    std::vector<MeshPrimitive>& outPrims,
    std::vector<float>& outInverseBindMatrices) {
    std::vector<RwMatInfo> mats;
    std::size_t pos = 0;
    const uint8_t* stPtr = nullptr;
    std::size_t stSz = 0;
    const uint8_t* extPtr = nullptr;
    std::size_t extSz = 0;

    while (pos + 12 <= sz) {
        const uint32_t cid = ReadU32LE(p + pos);
        const uint32_t csz = ReadU32LE(p + pos + 4);
        if (pos + 12 + csz > sz) break;
        if (cid == 0x0001u && !stPtr) {
            stPtr = p + pos + 12;
            stSz = csz;
        } else if (cid == 0x0008u) {
            mats = ParseMaterialList(p + pos + 12, csz);
        } else if (cid == 0x0003u) {
            extPtr = p + pos + 12;
            extSz = csz;
        }
        pos += 12 + csz;
    }
    if (!stPtr || stSz < 16) return;

    const uint32_t flags = ReadU32LE(stPtr + 0);
    const uint32_t numTris = ReadU32LE(stPtr + 4);
    const uint32_t numVerts = ReadU32LE(stPtr + 8);
    if (numTris == 0 || numVerts == 0) return;

    std::size_t cur = 16;
    if ((flags & 0x01000000u) != 0) return; // rwNATIVE

    const bool hasPrelit = (flags & 0x08u) != 0;
    const uint32_t numTexSets = (flags & 0x00FF0000u) ? ((flags >> 16) & 0xFFu) : ((flags & 0x04u) ? 1u : 0u);
    const bool hasPos = (flags & 0x02u) != 0 || (flags & 0x01u) != 0;
    const bool hasNrm = (flags & 0x10u) != 0;

    const uint8_t* colPtr = nullptr;
    if (hasPrelit && cur + static_cast<std::size_t>(numVerts) * 4u <= stSz) {
        colPtr = stPtr + cur;
        cur += static_cast<std::size_t>(numVerts) * 4u;
    }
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
    cur += 16; // bounding sphere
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

    // Optional SkinPlugin (0x0116)
    ParsedSkinChunk skin;
    if (extPtr && extSz >= 12) {
        std::size_t ep = 0;
        while (ep + 12 <= extSz) {
            const uint32_t eid = ReadU32LE(extPtr + ep);
            const uint32_t esz = ReadU32LE(extPtr + ep + 4);
            if (ep + 12 + esz > extSz) break;
            if (eid == 0x0116u) {
                skin = ParseSkinPlugin(extPtr + ep + 12, esz, numVerts);
                if (skin.valid && outInverseBindMatrices.empty()) {
                    outInverseBindMatrices = skin.inverseBindMatrices;
                }
                break;
            }
            ep += 12 + esz;
        }
    }

    std::map<uint16_t, MeshPrimitive> grouped;
    for (uint32_t ti = 0; ti < numTris; ++ti) {
        const uint16_t i1 = ReadU16LE(triPtr + ti * 8 + 0);
        const uint16_t i0 = ReadU16LE(triPtr + ti * 8 + 2);
        const uint16_t matId = ReadU16LE(triPtr + ti * 8 + 4);
        const uint16_t i2 = ReadU16LE(triPtr + ti * 8 + 6);
        if (i0 >= numVerts || i1 >= numVerts || i2 >= numVerts) continue;

        auto& prim = grouped[matId];
        if (prim.positions.empty()) {
            prim.frameIndex = attachedFrameIndex;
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
            const uint16_t vi = idxs[k];
            prim.positions.push_back(ReadF32LE(vPtr + vi * 12 + 0));
            prim.positions.push_back(ReadF32LE(vPtr + vi * 12 + 4));
            prim.positions.push_back(ReadF32LE(vPtr + vi * 12 + 8));
            if (nPtr) {
                prim.normals.push_back(ReadF32LE(nPtr + vi * 12 + 0));
                prim.normals.push_back(ReadF32LE(nPtr + vi * 12 + 4));
                prim.normals.push_back(ReadF32LE(nPtr + vi * 12 + 8));
            } else {
                prim.normals.push_back(0.0f);
                prim.normals.push_back(1.0f);
                prim.normals.push_back(0.0f);
            }
            if (uvPtr) {
                prim.uvs.push_back(ReadF32LE(uvPtr + vi * 8 + 0));
                prim.uvs.push_back(ReadF32LE(uvPtr + vi * 8 + 4));
            } else {
                prim.uvs.push_back(0.0f);
                prim.uvs.push_back(0.0f);
            }
            if (colPtr) {
                prim.colors.push_back(colPtr[vi * 4 + 0]);
                prim.colors.push_back(colPtr[vi * 4 + 1]);
                prim.colors.push_back(colPtr[vi * 4 + 2]);
                prim.colors.push_back(colPtr[vi * 4 + 3]);
            }
            if (skin.valid) {
                uint8_t j0 = skin.vertexBoneIndices[vi * 4 + 0];
                uint8_t j1 = skin.vertexBoneIndices[vi * 4 + 1];
                uint8_t j2 = skin.vertexBoneIndices[vi * 4 + 2];
                uint8_t j3 = skin.vertexBoneIndices[vi * 4 + 3];
                float w0 = skin.vertexBoneWeights[vi * 4 + 0];
                float w1 = skin.vertexBoneWeights[vi * 4 + 1];
                float w2 = skin.vertexBoneWeights[vi * 4 + 2];
                float w3 = skin.vertexBoneWeights[vi * 4 + 3];
                if (j0 >= skin.numBones) { j0 = 0; w0 = 0.0f; }
                if (j1 >= skin.numBones) { j1 = 0; w1 = 0.0f; }
                if (j2 >= skin.numBones) { j2 = 0; w2 = 0.0f; }
                if (j3 >= skin.numBones) { j3 = 0; w3 = 0.0f; }
                float sum = w0 + w1 + w2 + w3;
                if (sum > 1e-6f) {
                    w0 /= sum; w1 /= sum; w2 /= sum; w3 /= sum;
                } else {
                    j0 = 0; w0 = 1.0f; w1 = w2 = w3 = 0.0f;
                }
                prim.joints.push_back(j0); prim.joints.push_back(j1);
                prim.joints.push_back(j2); prim.joints.push_back(j3);
                prim.weights.push_back(w0); prim.weights.push_back(w1);
                prim.weights.push_back(w2); prim.weights.push_back(w3);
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
        if (cid == 0x0001u && csz >= 40) {
            worldFlags = ReadU32LE(chunkBytes.data() + pos + 12 + 36);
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

    std::vector<int> hanimHierarchyNodeIds;
    std::unordered_map<int, int> nodeIdToFrameIndex;
    std::unordered_map<uint32_t, int> geomToFrameIndex;
    const uint8_t* geomListPtr = nullptr;
    std::size_t geomListSz = 0;

    while (pos + 12 <= end) {
        const uint32_t cid = ReadU32LE(chunkBytes.data() + pos);
        const uint32_t csz = ReadU32LE(chunkBytes.data() + pos + 4);
        if (pos + 12 + csz > end) break;

        if (cid == 0x000Eu) { // rwID_FRAMELIST
            const uint8_t* fl = chunkBytes.data() + pos + 12;
            if (csz >= 12 && ReadU32LE(fl) == 0x0001u) {
                const uint32_t stSz = ReadU32LE(fl + 4);
                if (stSz >= 4 && 12u + stSz <= csz) {
                    const uint32_t numFrames = ReadU32LE(fl + 12);
                    if (4u + static_cast<std::size_t>(numFrames) * 56u <= stSz) {
                        outMesh.nodes.resize(numFrames);
                        for (uint32_t fi = 0; fi < numFrames; ++fi) {
                            const uint8_t* fe = fl + 16 + static_cast<std::size_t>(fi) * 56u;
                            float r[3] = {ReadF32LE(fe + 0), ReadF32LE(fe + 4), ReadF32LE(fe + 8)};
                            float u[3] = {ReadF32LE(fe + 12), ReadF32LE(fe + 16), ReadF32LE(fe + 20)};
                            float a[3] = {ReadF32LE(fe + 24), ReadF32LE(fe + 28), ReadF32LE(fe + 32)};
                            float p[3] = {ReadF32LE(fe + 36), ReadF32LE(fe + 40), ReadF32LE(fe + 44)};
                            int32_t parent = ReadI32LE(fe + 48);

                            auto& node = outMesh.nodes[fi];
                            node.name = "frame_" + std::to_string(fi);
                            node.parentIndex = (parent >= 0 && static_cast<uint32_t>(parent) < numFrames) ? parent : -1;
                            DecomposeRwBasisToTrs(r, u, a, p, node.translation, node.rotation, node.scale);
                        }

                        // Walk each frame's rwID_EXTENSION (0x0003) for rwID_HANIMPLUGIN (0x011E)
                        std::size_t ep = 12u + stSz;
                        for (uint32_t fi = 0; fi < numFrames && ep + 12 <= csz; ++fi) {
                            const uint32_t eid = ReadU32LE(fl + ep);
                            const uint32_t esz = ReadU32LE(fl + ep + 4);
                            if (ep + 12 + esz > csz) break;
                            if (eid == 0x0003u) {
                                std::size_t sp = ep + 12;
                                const std::size_t send = sp + esz;
                                while (sp + 12 <= send) {
                                    const uint32_t hid = ReadU32LE(fl + sp);
                                    const uint32_t hsz = ReadU32LE(fl + sp + 4);
                                    if (sp + 12 + hsz > send) break;
                                    if (hid == 0x011Eu && hsz >= 12) {
                                        const int32_t nodeId = ReadI32LE(fl + sp + 12 + 4);
                                        const uint32_t numNodes = ReadU32LE(fl + sp + 12 + 8);
                                        outMesh.nodes[fi].hanimNodeId = nodeId;
                                        nodeIdToFrameIndex[nodeId] = static_cast<int>(fi);
                                        if (numNodes > 0 && hsz >= 20u + static_cast<std::size_t>(numNodes) * 12u) {
                                            hanimHierarchyNodeIds.clear();
                                            for (uint32_t ni = 0; ni < numNodes; ++ni) {
                                                const int32_t bNodeId = ReadI32LE(fl + sp + 12 + 20 + ni * 12);
                                                hanimHierarchyNodeIds.push_back(bNodeId);
                                            }
                                        }
                                    }
                                    sp += 12 + hsz;
                                }
                            }
                            ep += 12 + esz;
                        }
                    }
                }
            }
        } else if (cid == 0x001Au) { // rwID_GEOMETRYLIST
            geomListPtr = chunkBytes.data() + pos + 12;
            geomListSz = csz;
        } else if (cid == 0x0014u) { // rwID_ATOMIC
            const uint8_t* ap = chunkBytes.data() + pos + 12;
            if (csz >= 28 && ReadU32LE(ap) == 0x0001u) {
                const uint32_t fIdx = ReadU32LE(ap + 12);
                const uint32_t gIdx = ReadU32LE(ap + 16);
                geomToFrameIndex[gIdx] = static_cast<int>(fIdx);
            }
        }
        pos += 12 + csz;
    }

    // Build skin.jointNodeIndices from HAnim hierarchy order
    if (!hanimHierarchyNodeIds.empty()) {
        for (int nid : hanimHierarchyNodeIds) {
            auto it = nodeIdToFrameIndex.find(nid);
            outMesh.skin.jointNodeIndices.push_back(it != nodeIdToFrameIndex.end() ? it->second : 0);
        }
    }

    if (geomListPtr) {
        std::size_t gp = 0;
        uint32_t gIdx = 0;
        while (gp + 12 <= geomListSz) {
            const uint32_t gid = ReadU32LE(geomListPtr + gp);
            const uint32_t gsz = ReadU32LE(geomListPtr + gp + 4);
            if (gp + 12 + gsz > geomListSz) break;
            if (gid == 0x000Fu) {
                auto fit = geomToFrameIndex.find(gIdx);
                const int attachedFrame = (fit != geomToFrameIndex.end()) ? fit->second : -1;
                ParseGeometryChunk(geomListPtr + gp + 12, gsz, attachedFrame,
                                   outMesh.primitives, outMesh.skin.inverseBindMatrices);
                ++gIdx;
            }
            gp += 12 + gsz;
        }
    }

    // Ensure skin joint count matches inverseBindMatrices count when both exist
    if (!outMesh.skin.inverseBindMatrices.empty()) {
        const std::size_t ibmCount = outMesh.skin.inverseBindMatrices.size() / 16u;
        if (outMesh.skin.jointNodeIndices.size() > ibmCount) {
            outMesh.skin.jointNodeIndices.resize(ibmCount);
        } else {
            while (outMesh.skin.jointNodeIndices.size() < ibmCount) {
                outMesh.skin.jointNodeIndices.push_back(0);
            }
        }
    }

    if (outMesh.primitives.empty()) {
        outError = "No geometry primitives extracted from RW Clump '" + name + "'.";
        return false;
    }
    return true;
}

bool RwMeshToGlb::ParseRtAnimAnimation(
    const std::vector<uint8_t>& chunkBytes,
    const std::string& name,
    const ConvertedMesh& skeletonRef,
    AnimationClip& outClip,
    std::string& outError) {
    outClip = AnimationClip{};
    outClip.name = name;
    if (chunkBytes.size() < 32 || ReadU32LE(chunkBytes.data()) != 0x001Bu) {
        outError = "Not a RenderWare RtAnimAnimation (0x001B) chunk.";
        return false;
    }

    const uint32_t typeId = ReadU32LE(chunkBytes.data() + 16);
    const uint32_t numFrames = ReadU32LE(chunkBytes.data() + 20);
    const float duration = ReadF32LE(chunkBytes.data() + 28);
    if (typeId != 1u || numFrames == 0) {
        outError = "Unsupported RtAnimAnimation typeId or empty frames.";
        return false;
    }
    if (32u + static_cast<std::size_t>(numFrames) * 36u > chunkBytes.size()) {
        outError = "Truncated RtAnimAnimation keyframe payload.";
        return false;
    }

    outClip.duration = duration;
    std::vector<int> boneOf(numFrames, 0);
    std::map<int, AnimChannel> channels;
    int numBonesDetected = 0;

    for (uint32_t k = 0; k < numFrames; ++k) {
        const uint8_t* kf = chunkBytes.data() + 32 + static_cast<std::size_t>(k) * 36u;
        const float time = ReadF32LE(kf + 0);
        // RW row-vector quaternion -> glTF column-vector quaternion (-x, -y, -z, w)
        float qx = -ReadF32LE(kf + 4);
        float qy = -ReadF32LE(kf + 8);
        float qz = -ReadF32LE(kf + 12);
        float qw =  ReadF32LE(kf + 16);
        const float qlen = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
        if (qlen > 1e-6f) { qx /= qlen; qy /= qlen; qz /= qlen; qw /= qlen; }
        else { qx = 0.0f; qy = 0.0f; qz = 0.0f; qw = 1.0f; }

        const float tx = ReadF32LE(kf + 20);
        const float ty = ReadF32LE(kf + 24);
        const float tz = ReadF32LE(kf + 28);
        const int32_t prevOff = ReadI32LE(kf + 32);

        int boneIdx = 0;
        if (prevOff >= 0 && (prevOff % 36) == 0 && static_cast<uint32_t>(prevOff / 36) < k) {
            boneIdx = boneOf[static_cast<std::size_t>(prevOff / 36)];
        } else {
            boneIdx = numBonesDetected++;
        }
        boneOf[k] = boneIdx;

        auto& ch = channels[boneIdx];
        if (ch.targetNode < 0) {
            if (!skeletonRef.skin.jointNodeIndices.empty() &&
                static_cast<std::size_t>(boneIdx) < skeletonRef.skin.jointNodeIndices.size()) {
                ch.targetNode = skeletonRef.skin.jointNodeIndices[static_cast<std::size_t>(boneIdx)];
            } else {
                ch.targetNode = boneIdx;
            }
        }

        // Keep quaternion hemisphere continuity with previous keyframe on this bone
        if (ch.rotations.size() >= 4) {
            const std::size_t b = ch.rotations.size() - 4;
            const float dot = ch.rotations[b + 0] * qx + ch.rotations[b + 1] * qy +
                              ch.rotations[b + 2] * qz + ch.rotations[b + 3] * qw;
            if (dot < 0.0f) { qx = -qx; qy = -qy; qz = -qz; qw = -qw; }
        }

        ch.times.push_back(time);
        ch.rotations.push_back(qx); ch.rotations.push_back(qy);
        ch.rotations.push_back(qz); ch.rotations.push_back(qw);
        ch.translations.push_back(tx); ch.translations.push_back(ty); ch.translations.push_back(tz);
    }

    for (auto& [_, ch] : channels) {
        if (!ch.times.empty()) outClip.channels.push_back(std::move(ch));
    }
    return !outClip.channels.empty();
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
        nlohmann::ordered_json bv = {
            {"buffer", 0},
            {"byteOffset", offset},
            {"byteLength", byteLen}
        };
        if (target != 0) bv["target"] = target;
        bufferViews.push_back(std::move(bv));
        return idx;
    };

    bool hasSkinOnMesh = false;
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
            {"componentType", 5126},
            {"count", vertCount},
            {"type", "VEC3"},
            {"min", {mn[0], mn[1], mn[2]}},
            {"max", {mx[0], mx[1], mx[2]}}
        });

        nlohmann::ordered_json attrs = {{"POSITION", posAcc}};

        if (prim.normals.size() == prim.positions.size()) {
            const int nView = addView(prim.normals.data(), prim.normals.size() * sizeof(float), 34962);
            const int nAcc = static_cast<int>(accessors.size());
            accessors.push_back({{"bufferView", nView}, {"componentType", 5126}, {"count", vertCount}, {"type", "VEC3"}});
            attrs["NORMAL"] = nAcc;
        }
        if (prim.uvs.size() == vertCount * 2) {
            const int uView = addView(prim.uvs.data(), prim.uvs.size() * sizeof(float), 34962);
            const int uAcc = static_cast<int>(accessors.size());
            accessors.push_back({{"bufferView", uView}, {"componentType", 5126}, {"count", vertCount}, {"type", "VEC2"}});
            attrs["TEXCOORD_0"] = uAcc;
        }
        if (prim.colors.size() == vertCount * 4) {
            const int cView = addView(prim.colors.data(), prim.colors.size(), 34962);
            const int cAcc = static_cast<int>(accessors.size());
            accessors.push_back({{"bufferView", cView}, {"componentType", 5121}, {"normalized", true}, {"count", vertCount}, {"type", "VEC4"}});
            attrs["COLOR_0"] = cAcc;
        }
        if (prim.joints.size() == vertCount * 4 && prim.weights.size() == vertCount * 4 &&
            !mesh.skin.jointNodeIndices.empty()) {
            const int jView = addView(prim.joints.data(), prim.joints.size(), 34962);
            const int jAcc = static_cast<int>(accessors.size());
            accessors.push_back({{"bufferView", jView}, {"componentType", 5121}, {"count", vertCount}, {"type", "VEC4"}});
            attrs["JOINTS_0"] = jAcc;

            const int wView = addView(prim.weights.data(), prim.weights.size() * sizeof(float), 34962);
            const int wAcc = static_cast<int>(accessors.size());
            accessors.push_back({{"bufferView", wView}, {"componentType", 5126}, {"count", vertCount}, {"type", "VEC4"}});
            attrs["WEIGHTS_0"] = wAcc;
            hasSkinOnMesh = true;
        }

        const int iView = addView(prim.indices.data(), prim.indices.size() * sizeof(uint32_t), 34963);
        const int iAcc = static_cast<int>(accessors.size());
        accessors.push_back({{"bufferView", iView}, {"componentType", 5125}, {"count", prim.indices.size()}, {"type", "SCALAR"}});

        const int matIdx = static_cast<int>(materials.size());
        materials.push_back({
            {"name", prim.materialName},
            {"pbrMetallicRoughness", {
                {"baseColorFactor", {prim.rgba[0] / 255.0f, prim.rgba[1] / 255.0f, prim.rgba[2] / 255.0f, prim.rgba[3] / 255.0f}},
                {"metallicFactor", 0.0f},
                {"roughnessFactor", 0.8f}
            }}
        });

        gltfPrims.push_back({{"attributes", attrs}, {"indices", iAcc}, {"material", matIdx}});
    }

    // Build nodes (skeleton hierarchy + mesh node)
    nlohmann::ordered_json gltfNodes = nlohmann::ordered_json::array();
    nlohmann::ordered_json sceneRoots = nlohmann::ordered_json::array();
    std::vector<std::vector<int>> childrenMap(mesh.nodes.size());
    for (std::size_t ni = 0; ni < mesh.nodes.size(); ++ni) {
        const int p = mesh.nodes[ni].parentIndex;
        if (p >= 0 && static_cast<std::size_t>(p) < mesh.nodes.size()) {
            childrenMap[static_cast<std::size_t>(p)].push_back(static_cast<int>(ni));
        } else {
            sceneRoots.push_back(static_cast<int>(ni));
        }
    }
    for (std::size_t ni = 0; ni < mesh.nodes.size(); ++ni) {
        const auto& n = mesh.nodes[ni];
        nlohmann::ordered_json nodeJson = {
            {"name", n.name},
            {"translation", {n.translation[0], n.translation[1], n.translation[2]}},
            {"rotation", {n.rotation[0], n.rotation[1], n.rotation[2], n.rotation[3]}},
            {"scale", {n.scale[0], n.scale[1], n.scale[2]}}
        };
        if (!childrenMap[ni].empty()) nodeJson["children"] = childrenMap[ni];
        gltfNodes.push_back(std::move(nodeJson));
    }

    const int meshNodeIdx = static_cast<int>(gltfNodes.size());
    nlohmann::ordered_json meshNode = {{"mesh", 0}, {"name", mesh.name}};
    const bool emitSkin = hasSkinOnMesh && !mesh.skin.jointNodeIndices.empty() &&
                          mesh.skin.inverseBindMatrices.size() == mesh.skin.jointNodeIndices.size() * 16u;
    if (emitSkin) meshNode["skin"] = 0;
    gltfNodes.push_back(std::move(meshNode));
    sceneRoots.push_back(meshNodeIdx);

    nlohmann::ordered_json gltf = {
        {"asset", {{"version", "2.0"}, {"generator", "OpenNexus"}}},
        {"scene", 0},
        {"scenes", nlohmann::ordered_json::array({{{"nodes", sceneRoots}}})},
        {"nodes", gltfNodes},
        {"meshes", nlohmann::ordered_json::array({{{"name", mesh.name}, {"primitives", gltfPrims}}})},
        {"materials", materials}
    };

    if (emitSkin) {
        const int ibmView = addView(mesh.skin.inverseBindMatrices.data(),
                                    mesh.skin.inverseBindMatrices.size() * sizeof(float), 0);
        const int ibmAcc = static_cast<int>(accessors.size());
        accessors.push_back({
            {"bufferView", ibmView},
            {"componentType", 5126},
            {"count", mesh.skin.jointNodeIndices.size()},
            {"type", "MAT4"}
        });
        gltf["skins"] = nlohmann::ordered_json::array({{
            {"joints", mesh.skin.jointNodeIndices},
            {"inverseBindMatrices", ibmAcc}
        }});
    }

    if (!mesh.animations.empty() && !mesh.nodes.empty()) {
        nlohmann::ordered_json gltfAnims = nlohmann::ordered_json::array();
        for (const auto& clip : mesh.animations) {
            nlohmann::ordered_json samplers = nlohmann::ordered_json::array();
            nlohmann::ordered_json channels = nlohmann::ordered_json::array();
            for (const auto& ch : clip.channels) {
                if (ch.targetNode < 0 || static_cast<std::size_t>(ch.targetNode) >= mesh.nodes.size() || ch.times.empty()) {
                    continue;
                }
                const float tMin = *std::min_element(ch.times.begin(), ch.times.end());
                const float tMax = *std::max_element(ch.times.begin(), ch.times.end());
                const int tView = addView(ch.times.data(), ch.times.size() * sizeof(float), 0);
                const int tAcc = static_cast<int>(accessors.size());
                accessors.push_back({
                    {"bufferView", tView},
                    {"componentType", 5126},
                    {"count", ch.times.size()},
                    {"type", "SCALAR"},
                    {"min", {tMin}},
                    {"max", {tMax}}
                });

                if (ch.rotations.size() == ch.times.size() * 4) {
                    const int rView = addView(ch.rotations.data(), ch.rotations.size() * sizeof(float), 0);
                    const int rAcc = static_cast<int>(accessors.size());
                    accessors.push_back({{"bufferView", rView}, {"componentType", 5126}, {"count", ch.times.size()}, {"type", "VEC4"}});
                    const int sampIdx = static_cast<int>(samplers.size());
                    samplers.push_back({{"input", tAcc}, {"output", rAcc}, {"interpolation", "LINEAR"}});
                    channels.push_back({{"sampler", sampIdx}, {"target", {{"node", ch.targetNode}, {"path", "rotation"}}}});
                }
                if (ch.translations.size() == ch.times.size() * 3) {
                    const int trView = addView(ch.translations.data(), ch.translations.size() * sizeof(float), 0);
                    const int trAcc = static_cast<int>(accessors.size());
                    accessors.push_back({{"bufferView", trView}, {"componentType", 5126}, {"count", ch.times.size()}, {"type", "VEC3"}});
                    const int sampIdx = static_cast<int>(samplers.size());
                    samplers.push_back({{"input", tAcc}, {"output", trAcc}, {"interpolation", "LINEAR"}});
                    channels.push_back({{"sampler", sampIdx}, {"target", {{"node", ch.targetNode}, {"path", "translation"}}}});
                }
            }
            if (!channels.empty()) {
                gltfAnims.push_back({{"name", clip.name}, {"samplers", samplers}, {"channels", channels}});
            }
        }
        if (!gltfAnims.empty()) gltf["animations"] = std::move(gltfAnims);
    }

    Pad4(bin, 0);
    gltf["buffers"] = nlohmann::ordered_json::array({{{"byteLength", bin.size()}}});
    gltf["bufferViews"] = std::move(bufferViews);
    gltf["accessors"] = std::move(accessors);

    std::string jsonStr = gltf.dump();
    std::vector<uint8_t> jsonBytes(jsonStr.begin(), jsonStr.end());
    Pad4(jsonBytes, 0x20);

    std::vector<uint8_t> out;
    const uint32_t totalLen = static_cast<uint32_t>(12 + 8 + jsonBytes.size() + 8 + bin.size());
    WriteU32LE(out, 0x46546C67u);
    WriteU32LE(out, 2u);
    WriteU32LE(out, totalLen);

    WriteU32LE(out, static_cast<uint32_t>(jsonBytes.size()));
    WriteU32LE(out, 0x4E4F534Au);
    AppendBytes(out, jsonBytes.data(), jsonBytes.size());

    WriteU32LE(out, static_cast<uint32_t>(bin.size()));
    WriteU32LE(out, 0x004E4942u);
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
        if (ctype == 0x4E4F534Au) jsonText.assign(reinterpret_cast<const char*>(bytes.data() + pos + 8), clen);
        else if (ctype == 0x004E4942u) { binData = bytes.data() + pos + 8; binSize = clen; }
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
    auto readU8s = [&](int accIdx, std::size_t comps, std::vector<uint8_t>& dst) -> bool {
        const auto& a = accs.at(accIdx);
        const auto& v = views.at(a.at("bufferView").get<int>());
        const std::size_t off = v.at("byteOffset").get<std::size_t>();
        const std::size_t cnt = a.at("count").get<std::size_t>() * comps;
        if (off + cnt > binSize) return false;
        dst.resize(cnt);
        std::memcpy(dst.data(), binData + off, cnt);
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
        if (attrs.contains("COLOR_0")) readU8s(attrs.at("COLOR_0").get<int>(), 4, mp.colors);
        if (attrs.contains("JOINTS_0")) readU8s(attrs.at("JOINTS_0").get<int>(), 4, mp.joints);
        if (attrs.contains("WEIGHTS_0")) readFloats(attrs.at("WEIGHTS_0").get<int>(), 4, mp.weights);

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

    // Load skeleton nodes (excluding trailing mesh node when present)
    if (j.contains("nodes") && j["nodes"].is_array()) {
        const auto& nj = j["nodes"];
        outMesh.nodes.reserve(nj.size());
        for (const auto& item : nj) {
            if (item.contains("mesh")) continue;
            SkeletonNode sn;
            sn.name = item.value("name", "");
            if (item.contains("translation") && item["translation"].size() == 3) {
                for (int k = 0; k < 3; ++k) sn.translation[k] = item["translation"][k].get<float>();
            }
            if (item.contains("rotation") && item["rotation"].size() == 4) {
                for (int k = 0; k < 4; ++k) sn.rotation[k] = item["rotation"][k].get<float>();
            }
            if (item.contains("scale") && item["scale"].size() == 3) {
                for (int k = 0; k < 3; ++k) sn.scale[k] = item["scale"][k].get<float>();
            }
            outMesh.nodes.push_back(std::move(sn));
        }
        for (std::size_t ni = 0; ni < nj.size(); ++ni) {
            if (!nj[ni].contains("children")) continue;
            for (const auto& c : nj[ni]["children"]) {
                const std::size_t ci = c.get<std::size_t>();
                if (ci < outMesh.nodes.size()) outMesh.nodes[ci].parentIndex = static_cast<int>(ni);
            }
        }
    }

    // Load skin
    if (j.contains("skins") && j["skins"].is_array() && !j["skins"].empty()) {
        const auto& sk = j["skins"][0];
        if (sk.contains("joints")) {
            for (const auto& ji : sk["joints"]) outMesh.skin.jointNodeIndices.push_back(ji.get<int>());
        }
        if (sk.contains("inverseBindMatrices")) {
            readFloats(sk["inverseBindMatrices"].get<int>(), 16, outMesh.skin.inverseBindMatrices);
        }
    }

    // Load animations
    if (j.contains("animations") && j["animations"].is_array()) {
        for (const auto& aj : j["animations"]) {
            AnimationClip clip;
            clip.name = aj.value("name", "anim");
            const auto& samps = aj.value("samplers", nlohmann::json::array());
            std::map<int, AnimChannel> chMap;
            for (const auto& cj : aj.value("channels", nlohmann::json::array())) {
                const int sIdx = cj.value("sampler", -1);
                if (sIdx < 0 || static_cast<std::size_t>(sIdx) >= samps.size()) continue;
                const auto& tgt = cj.at("target");
                const int nodeIdx = tgt.at("node").get<int>();
                const std::string pathStr = tgt.at("path").get<std::string>();
                auto& ch = chMap[nodeIdx];
                ch.targetNode = nodeIdx;
                if (ch.times.empty()) readFloats(samps[sIdx].at("input").get<int>(), 1, ch.times);
                if (pathStr == "rotation") readFloats(samps[sIdx].at("output").get<int>(), 4, ch.rotations);
                else if (pathStr == "translation") readFloats(samps[sIdx].at("output").get<int>(), 3, ch.translations);
            }
            for (auto& [_, ch] : chMap) clip.channels.push_back(std::move(ch));
            outMesh.animations.push_back(std::move(clip));
        }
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
