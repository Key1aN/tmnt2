#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

namespace LpacType {
inline constexpr uint32_t MODEL            = 0;
inline constexpr uint32_t MODEL_TOON       = 1;
inline constexpr uint32_t MOTION_SET       = 2;
inline constexpr uint32_t MOTION           = 3;
inline constexpr uint32_t MOTION_PARAMETER = 4;
inline constexpr uint32_t TEXTURE_DICT     = 7;
inline constexpr uint32_t MODEL_BSP        = 8;
inline constexpr uint32_t CAMERA           = 9;
inline constexpr uint32_t EFFECT           = 10;
inline constexpr uint32_t ANIM2D           = 11;
inline constexpr uint32_t UVANIM           = 12;
inline constexpr uint32_t FONT             = 13;
inline constexpr uint32_t MAP_MODEL        = 14;
inline constexpr uint32_t MAP_INFO         = 15;
inline constexpr uint32_t ADD_TEXTURE_DICT = 16;
inline constexpr uint32_t GIMMICK          = 17;
inline constexpr uint32_t STRINGS          = 18;
inline constexpr uint32_t ENEMY_PARAMETER  = 19;
} // namespace LpacType

struct LpacChunk {
    uint32_t type = 0;
    uint32_t size = 0;
    std::string name;
    uint8_t extraHeader[32]{};
    std::vector<uint8_t> payload;
};

class LpacReader {
public:
    static bool LoadFile(const std::filesystem::path& path, std::vector<LpacChunk>& outChunks, std::string& outError);
    static bool Parse(const std::vector<uint8_t>& bytes, std::vector<LpacChunk>& outChunks, std::string& outError);
};

} // namespace opennexus
