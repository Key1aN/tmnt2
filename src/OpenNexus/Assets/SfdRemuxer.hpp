#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace opennexus {

struct SfdRemuxResult {
    bool ok = false;
    std::filesystem::path videoPath;
    std::filesystem::path audioPath;
    uint64_t videoBytes = 0;
    uint32_t sampleRate = 0;
    uint16_t channels = 0;
    uint32_t totalSamples = 0;
    std::string error;
};

class SfdRemuxer {
public:
    // Fast-remuxes a CRIware Sofdec .sfd (MPEG-1 PS with 0xE0 video + 0xC0 CRI ADX audio)
    // into lossless MPEG-1 elementary video (.m1v) + Ogg Vorbis audio (.ogg).
    static SfdRemuxResult Remux(
        const std::filesystem::path& sfdPath,
        const std::filesystem::path& outDir,
        float oggQuality = 0.6f);
};

} // namespace opennexus
