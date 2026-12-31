#pragma once

#include "Assets/AfsExtractor.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct AudioExtractSummary {
    bool ok = false;
    std::size_t sfxWavesExtracted = 0;
    std::size_t bgmTracksExtracted = 0;
    std::size_t bgmTracksLooping = 0;
    std::size_t voiceClipsExtracted = 0;
    std::string error;
};

class AudioBankExtractor {
public:
    static bool ExtractWaveDataBin(
        const std::filesystem::path& waveDataPath,
        const std::filesystem::path& outSfxDir,
        const std::filesystem::path& outIndexJson,
        std::vector<ExtractedFileInfo>& outFiles,
        std::string& outError,
        const ExtractProgressFn& progress = nullptr);

    static bool ExtractSequenceTableBin(
        const std::filesystem::path& binPath,
        const std::string& kindName,
        const std::filesystem::path& outJsonPath,
        std::string& outError);

    static bool ExtractStreamArchive(
        const std::filesystem::path& archivePath,
        const std::filesystem::path& outDir,
        const std::string& prefix,
        bool isBgm,
        bool encodeOgg,
        const std::filesystem::path& outIndexJson,
        std::vector<ExtractedFileInfo>& outFiles,
        std::size_t& outLoopingCount,
        std::string& outError,
        const ExtractProgressFn& progress = nullptr);

    // Converts all retail PC USA audio banks in audioBanksDir into open WAV/OGG + JSON under outAudioDir.
    static AudioExtractSummary ExtractAllRetailUsaAudio(
        const std::filesystem::path& audioBanksDir,
        const std::filesystem::path& outAudioDir,
        bool encodeStreamOgg = false,
        const ExtractProgressFn& progress = nullptr);
};

} // namespace opennexus
