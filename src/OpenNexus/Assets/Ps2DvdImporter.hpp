#pragma once

#include "Assets/RwMeshToGlb.hpp"
#include "Assets/RwTextureToPng.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct Ps2IsoInfo {
    bool valid = false;
    std::string serial; // e.g. SLUS_210.50 / SLES_526.27
    std::vector<std::string> rootFiles;
    std::string error;
};

struct DecodedVagAudio {
    std::vector<int16_t> samples;
    int64_t loopStartSample = -1;
    int64_t loopLengthSamples = 0;
};

class Ps2DvdImporter {
public:
    static Ps2IsoInfo InspectPs2Iso(const std::filesystem::path& isoPath);

    // Full SPU2 VAG / PS-ADPCM decoder (16-byte block -> 28 PCM16 samples + loop flags).
    static bool DecodeSpu2Vag(const std::vector<uint8_t>& vagBytes, DecodedVagAudio& out);

    // PS2 GS 8-bit indexed texture unswizzler (CSM1 palette swap [8..15]<->[16..23] + alpha * 2).
    static bool DecodeGsIndexedTexture(
        const uint8_t* indices,
        const uint8_t* clutRgba256,
        int width,
        int height,
        std::vector<uint8_t>& outRgba);

    // Decodes a PS2 VIF V3-32 vertex stream into a glTF-ready ConvertedMesh.
    static bool UnpackVifVerticesToMesh(
        const std::vector<float>& xyzStream,
        const std::string& name,
        const std::string& materialName,
        ConvertedMesh& outMesh);
};

} // namespace opennexus
