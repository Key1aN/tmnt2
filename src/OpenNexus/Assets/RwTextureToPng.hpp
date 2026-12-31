#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct DecodedTexture {
    std::string name;
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgbaPixels;
};

class RwTextureToPng {
public:
    // Decodes a RenderWare RtPITexDictionary (0x0023) chunk into RGBA8 textures.
    static bool DecodePITexDictionary(
        const std::vector<uint8_t>& chunkBytes,
        std::vector<DecodedTexture>& outTextures,
        std::string& outError);

    static bool WritePngRgba(
        const std::filesystem::path& path,
        const uint8_t* rgbaPixels,
        int width,
        int height,
        std::string& outError);
};

} // namespace opennexus
