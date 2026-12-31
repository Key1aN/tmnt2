#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct DecodedAudio {
    std::vector<int16_t> samples; // interleaved signed 16-bit PCM
    uint32_t sampleRate = 22050;
    uint16_t channels = 1;
    uint32_t loopStartSample = 0;
    uint32_t loopLengthSamples = 0; // 0 = non-looping
};

class WavOggWriter {
public:
    static bool WriteWavPcm16(
        const std::filesystem::path& path,
        const int16_t* pcmSamples,
        std::size_t sampleCountTotal, // frames * channels
        uint32_t sampleRate,
        uint16_t channels,
        uint32_t loopStartSample,
        uint32_t loopLengthSamples,
        std::string& outError);

    static bool ReadWavPcm16(
        const std::vector<uint8_t>& bytes,
        DecodedAudio& out,
        std::string& outError);

    static bool WriteOggVorbisPcm16(
        const std::filesystem::path& path,
        const int16_t* pcmSamples,
        std::size_t frameCount,
        uint32_t sampleRate,
        uint16_t channels,
        float quality, // -0.1..1.0 (0.5..0.6 typical)
        uint32_t loopStartSample,
        uint32_t loopLengthSamples,
        std::string& outError);

    static bool ReadOggVorbisPcm16(
        const std::vector<uint8_t>& bytes,
        DecodedAudio& out,
        std::string& outError);

    static bool LoadAudioFromBytes(
        const std::string& virtualPath,
        const std::vector<uint8_t>& bytes,
        DecodedAudio& out,
        std::string& outError);
};

} // namespace opennexus
