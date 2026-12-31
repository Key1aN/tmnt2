#include "Assets/Ps2DvdImporter.hpp"

#include "Assets/IsoCabExtractor.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace opennexus {

Ps2IsoInfo Ps2DvdImporter::InspectPs2Iso(const std::filesystem::path& isoPath) {
    Ps2IsoInfo info;
    std::vector<IsoFileRange> files;
    if (!IsoCabExtractor::ListRootFiles(isoPath, files, info.error)) {
        return info;
    }
    for (const auto& f : files) {
        info.rootFiles.push_back(f.fileName);
        if (f.fileName.rfind("SLUS_", 0) == 0 || f.fileName.rfind("SLES_", 0) == 0 ||
            f.fileName.rfind("SLPM_", 0) == 0) {
            info.serial = f.fileName;
            info.valid = true;
        }
    }
    if (!info.valid) info.error = "No PS2 boot ELF serial (SLUS_/SLES_/SLPM_) found in ISO root.";
    return info;
}

bool Ps2DvdImporter::DecodeSpu2Vag(const std::vector<uint8_t>& vagBytes, DecodedVagAudio& out) {
    out = {};
    if (vagBytes.size() < 16) return false;

    static constexpr double kFilter[5][2] = {
        {0.0, 0.0},
        {60.0 / 64.0, 0.0},
        {115.0 / 64.0, -52.0 / 64.0},
        {98.0 / 64.0, -55.0 / 64.0},
        {122.0 / 64.0, -60.0 / 64.0}
    };

    double s1 = 0.0, s2 = 0.0;
    const std::size_t numBlocks = vagBytes.size() / 16;
    out.samples.reserve(numBlocks * 28);

    for (std::size_t b = 0; b < numBlocks; ++b) {
        const uint8_t* blk = vagBytes.data() + b * 16;
        const int predictNr = std::min(4, (blk[0] >> 4) & 0x0F);
        const int shiftFactor = blk[0] & 0x0F;
        const uint8_t flags = blk[1];

        if (flags & 0x04) {
            out.loopStartSample = static_cast<int64_t>(out.samples.size());
        }

        for (int i = 0; i < 14; ++i) {
            const uint8_t packed = blk[2 + i];
            const int nibbles[2] = {packed & 0x0F, (packed >> 4) & 0x0F};
            for (int n = 0; n < 2; ++n) {
                int s = nibbles[n] << 12;
                if (s & 0x8000) s |= ~0xFFFF;
                double sample = static_cast<double>(s >> shiftFactor) +
                                s1 * kFilter[predictNr][0] +
                                s2 * kFilter[predictNr][1];
                s2 = s1;
                s1 = sample;
                int clamped = std::max(-32768, std::min(32767, static_cast<int>(std::llround(sample))));
                out.samples.push_back(static_cast<int16_t>(clamped));
            }
        }

        if (flags & 0x01) {
            if (out.loopStartSample >= 0) {
                out.loopLengthSamples = static_cast<int64_t>(out.samples.size()) - out.loopStartSample;
            }
            break;
        }
    }
    return !out.samples.empty();
}

bool Ps2DvdImporter::DecodeGsIndexedTexture(
    const uint8_t* indices,
    const uint8_t* clutRgba256,
    int width,
    int height,
    std::vector<uint8_t>& outRgba) {
    if (!indices || !clutRgba256 || width <= 0 || height <= 0) return false;

    // PS2 GS CSM1 8-bit CLUT unswizzle: swap indices [8..15] <-> [16..23] in every 32-entry block.
    uint8_t unswizzledClut[256 * 4]{};
    std::memcpy(unswizzledClut, clutRgba256, sizeof(unswizzledClut));
    for (int block = 0; block < 256; block += 32) {
        for (int i = 0; i < 8; ++i) {
            const int a = (block + 8 + i) * 4;
            const int b = (block + 16 + i) * 4;
            for (int c = 0; c < 4; ++c) std::swap(unswizzledClut[a + c], unswizzledClut[b + c]);
        }
    }

    const std::size_t pixels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    outRgba.resize(pixels * 4);
    for (std::size_t p = 0; p < pixels; ++p) {
        const uint8_t idx = indices[p];
        const uint8_t* col = unswizzledClut + static_cast<std::size_t>(idx) * 4;
        outRgba[p * 4 + 0] = col[0];
        outRgba[p * 4 + 1] = col[1];
        outRgba[p * 4 + 2] = col[2];
        // Expand PS2 GS alpha [0..128] -> PC [0..255].
        outRgba[p * 4 + 3] = static_cast<uint8_t>(std::min(255, int(col[3]) * 2));
    }
    return true;
}

bool Ps2DvdImporter::UnpackVifVerticesToMesh(
    const std::vector<float>& xyzStream,
    const std::string& name,
    const std::string& materialName,
    ConvertedMesh& outMesh) {
    outMesh = {};
    if (xyzStream.size() < 9 || (xyzStream.size() % 3) != 0) return false;
    outMesh.name = name;
    MeshPrimitive prim;
    prim.materialName = materialName;
    prim.positions = xyzStream;
    const std::size_t vcount = xyzStream.size() / 3;
    prim.normals.resize(vcount * 3, 0.0f);
    prim.uvs.resize(vcount * 2, 0.0f);
    for (std::size_t i = 0; i < vcount; ++i) prim.normals[i * 3 + 1] = 1.0f;
    for (std::size_t i = 0; i + 2 < vcount; i += 3) {
        prim.indices.push_back(static_cast<uint32_t>(i));
        prim.indices.push_back(static_cast<uint32_t>(i + 1));
        prim.indices.push_back(static_cast<uint32_t>(i + 2));
    }
    outMesh.primitives.push_back(std::move(prim));
    return !outMesh.primitives[0].indices.empty();
}

} // namespace opennexus
