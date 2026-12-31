#include "Assets/AudioBankExtractor.hpp"

#include "Assets/WavOggWriter.hpp"
#include "Core/Sha256.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>

namespace opennexus {

namespace {

int16_t ReadI16LE(const uint8_t* p) {
    return static_cast<int16_t>(static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8));
}

uint16_t ReadU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

int32_t ReadI32LE(const uint8_t* p) {
    return static_cast<int32_t>(
        static_cast<uint32_t>(p[0]) |
        (static_cast<uint32_t>(p[1]) << 8) |
        (static_cast<uint32_t>(p[2]) << 16) |
        (static_cast<uint32_t>(p[3]) << 24));
}

uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

std::string BytesToHex(const uint8_t* data, std::size_t size) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.resize(size * 2);
    for (std::size_t i = 0; i < size; ++i) {
        out[i * 2] = kHex[(data[i] >> 4) & 0xF];
        out[i * 2 + 1] = kHex[data[i] & 0xF];
    }
    return out;
}

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

struct SdWaveHdr {
    int32_t format = 1;
    int32_t channels = 1;
    int32_t blockAlign = 2;
    int32_t samplesPerSec = 22050;
    int32_t loopPoint = 0;
    int32_t endPoint = 0;
    int32_t volume = 255;
    int32_t playPoint = 0;
    int32_t page = 0;
    int32_t size = 0;
};

SdWaveHdr ParseWaveHdr(const uint8_t p[40]) {
    SdWaveHdr h;
    h.format = ReadI32LE(p + 0);
    h.channels = ReadI32LE(p + 4);
    h.blockAlign = ReadI32LE(p + 8);
    h.samplesPerSec = ReadI32LE(p + 12);
    h.loopPoint = ReadI32LE(p + 16);
    h.endPoint = ReadI32LE(p + 20);
    h.volume = ReadI32LE(p + 24);
    h.playPoint = ReadI32LE(p + 28);
    h.page = ReadI32LE(p + 32);
    h.size = ReadI32LE(p + 36);
    return h;
}

bool WriteJson(const std::filesystem::path& path, const nlohmann::ordered_json& j, std::string& outError) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed writing JSON: " + path.string();
        return false;
    }
    ofs << j.dump(2) << "\n";
    return true;
}

} // namespace

bool AudioBankExtractor::ExtractWaveDataBin(
    const std::filesystem::path& waveDataPath,
    const std::filesystem::path& outSfxDir,
    const std::filesystem::path& outIndexJson,
    std::vector<ExtractedFileInfo>& outFiles,
    std::string& outError,
    const ExtractProgressFn& progress) {
    outFiles.clear();

    std::ifstream ifs(waveDataPath, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Failed opening WaveData.bin: " + waveDataPath.string();
        return false;
    }

    uint8_t hdr[56];
    ifs.read(reinterpret_cast<char*>(hdr), 56);
    if (ifs.gcount() != 56) {
        outError = "Truncated WaveData.bin header.";
        return false;
    }

    const std::string title(reinterpret_cast<const char*>(hdr), strnlen(reinterpret_cast<const char*>(hdr), 32));
    const int32_t version = ReadI32LE(hdr + 32);
    const uint16_t drumCount = ReadU16LE(hdr + 48);
    const int32_t drumOffset = ReadI32LE(hdr + 52);

    struct BankRec {
        int index = 0;
        uint16_t count = 0;
        uint16_t flag = 0;
        int32_t envOffset = 0;
        int32_t waveOffset = 0;
        int32_t waveSize = 0;
    };
    std::vector<BankRec> activeBanks;
    for (int i = 0; i < 256; ++i) {
        uint8_t bbuf[16];
        ifs.read(reinterpret_cast<char*>(bbuf), 16);
        if (ifs.gcount() != 16) break;
        BankRec b;
        b.index = i;
        b.count = ReadU16LE(bbuf + 0);
        b.flag = ReadU16LE(bbuf + 2);
        b.envOffset = ReadI32LE(bbuf + 4);
        b.waveOffset = ReadI32LE(bbuf + 8);
        b.waveSize = ReadI32LE(bbuf + 12);
        if (b.count > 0 || b.waveSize > 0) activeBanks.push_back(b);
    }

    nlohmann::ordered_json banksJson = nlohmann::ordered_json::array();
    std::size_t bankDone = 0;
    for (const auto& bank : activeBanks) {
        ++bankDone;
        if (progress) {
            progress(bankDone, activeBanks.size(), "Extracting SFX bank " + std::to_string(bank.index));
        }

        std::ostringstream bname;
        bname << "bank_" << std::setw(2) << std::setfill('0') << bank.index;
        const auto bankDir = outSfxDir / bname.str();

        ifs.clear();
        ifs.seekg(bank.envOffset, std::ios::beg);

        nlohmann::ordered_json envelopesJson = nlohmann::ordered_json::array();
        std::map<int32_t, std::string> addrToFile;

        for (uint16_t ei = 0; ei < bank.count; ++ei) {
            uint8_t ebuf[12];
            ifs.read(reinterpret_cast<char*>(ebuf), 12);
            if (ifs.gcount() != 12) break;
            const int32_t addr = ReadI32LE(ebuf + 0);

            nlohmann::ordered_json envObj = {
                {"index", ei},
                {"wave_offset", addr},
                {"sample_note", static_cast<int8_t>(ebuf[4])},
                {"sample_tune", static_cast<int8_t>(ebuf[5])},
                {"ar", ebuf[6]},
                {"dr", ebuf[7]},
                {"sr", ebuf[8]},
                {"sl", ebuf[9]},
                {"rr", ebuf[10]}
            };

            if (addr >= 0 && addrToFile.find(addr) == addrToFile.end()) {
                const auto curPos = ifs.tellg();
                ifs.seekg(static_cast<std::streamoff>(bank.waveOffset) + addr, std::ios::beg);
                uint8_t wbuf[40];
                ifs.read(reinterpret_cast<char*>(wbuf), 40);
                if (ifs.gcount() == 40) {
                    const SdWaveHdr wh = ParseWaveHdr(wbuf);
                    if (wh.format == 1 && wh.size >= 0 && wh.channels > 0 && wh.blockAlign > 0) {
                        std::vector<uint8_t> pcmBytes(static_cast<std::size_t>(wh.size));
                        if (wh.size > 0) {
                            ifs.read(reinterpret_cast<char*>(pcmBytes.data()), wh.size);
                        }
                        const std::size_t sampleCount = pcmBytes.size() / sizeof(int16_t);
                        uint32_t loopStart = 0;
                        uint32_t loopLen = 0;
                        if ((wh.playPoint & 1) != 0 && wh.endPoint > wh.loopPoint) {
                            loopStart = static_cast<uint32_t>(wh.loopPoint / wh.blockAlign);
                            loopLen = static_cast<uint32_t>((wh.endPoint - wh.loopPoint) / wh.blockAlign);
                        }

                        std::ostringstream wname;
                        wname << "wave_" << std::setw(3) << std::setfill('0') << addrToFile.size() << ".wav";
                        const auto outPath = bankDir / wname.str();
                        if (!WavOggWriter::WriteWavPcm16(
                                outPath,
                                reinterpret_cast<const int16_t*>(pcmBytes.data()),
                                sampleCount,
                                static_cast<uint32_t>(wh.samplesPerSec),
                                static_cast<uint16_t>(wh.channels),
                                loopStart,
                                loopLen,
                                outError)) {
                            return false;
                        }
                        std::string sha;
                        std::string shaErr;
                        Sha256::HashFile(outPath, sha, shaErr);
                        const std::string rel = bname.str() + "/" + wname.str();
                        addrToFile[addr] = rel;
                        outFiles.push_back(ExtractedFileInfo{
                            outPath, rel, std::filesystem::file_size(outPath), sha
                        });
                    }
                }
                ifs.clear();
                ifs.seekg(curPos, std::ios::beg);
            }

            if (auto it = addrToFile.find(addr); it != addrToFile.end()) {
                envObj["file"] = it->second;
            }
            envelopesJson.push_back(envObj);
        }

        banksJson.push_back({
            {"bank", bank.index},
            {"flag", bank.flag},
            {"envelope_count", bank.count},
            {"envelopes", envelopesJson}
        });
    }

    nlohmann::ordered_json index = {
        {"schema_version", 1},
        {"title", title},
        {"version", version},
        {"drum_count", drumCount},
        {"drum_offset", drumOffset},
        {"banks", banksJson}
    };
    return WriteJson(outIndexJson, index, outError);
}

bool AudioBankExtractor::ExtractSequenceTableBin(
    const std::filesystem::path& binPath,
    const std::string& kindName,
    const std::filesystem::path& outJsonPath,
    std::string& outError) {
    std::ifstream ifs(binPath, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        outError = "Failed opening sequence table: " + binPath.string();
        return false;
    }
    const std::streamsize sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> bytes(static_cast<std::size_t>(sz > 0 ? sz : 0));
    if (sz > 0) ifs.read(reinterpret_cast<char*>(bytes.data()), sz);
    if (bytes.size() < 40) {
        outError = "Sequence table too small: " + binPath.string();
        return false;
    }

    const std::string title(reinterpret_cast<const char*>(bytes.data()), strnlen(reinterpret_cast<const char*>(bytes.data()), 32));
    const int32_t version = ReadI32LE(bytes.data() + 32);
    const int32_t totalSize = ReadI32LE(bytes.data() + 36);

    nlohmann::ordered_json groups = nlohmann::ordered_json::array();
    if (kindName == "se") {
        // SdSeHeader_t: 16 groups of { int32 Count; int32 Offset; }
        for (int i = 0; i < 16 && (40 + (i + 1) * 8) <= static_cast<int>(bytes.size()); ++i) {
            groups.push_back({
                {"index", i},
                {"count", ReadI32LE(bytes.data() + 40 + i * 8)},
                {"offset", ReadI32LE(bytes.data() + 40 + i * 8 + 4)}
            });
        }
    } else {
        // SdBgmHeader_t: 32 tracks of { int32 Count; int32 Offset; int32 Size; }
        for (int i = 0; i < 32 && (40 + (i + 1) * 12) <= static_cast<int>(bytes.size()); ++i) {
            groups.push_back({
                {"index", i},
                {"count", ReadI32LE(bytes.data() + 40 + i * 12)},
                {"offset", ReadI32LE(bytes.data() + 40 + i * 12 + 4)},
                {"size", ReadI32LE(bytes.data() + 40 + i * 12 + 8)}
            });
        }
    }

    nlohmann::ordered_json j = {
        {"schema_version", 1},
        {"kind", kindName},
        {"title", title},
        {"version", version},
        {"total_size", totalSize},
        {"groups", groups},
        {"raw_hex", BytesToHex(bytes.data(), bytes.size())}
    };
    return WriteJson(outJsonPath, j, outError);
}

bool AudioBankExtractor::ExtractStreamArchive(
    const std::filesystem::path& archivePath,
    const std::filesystem::path& outDir,
    const std::string& prefix,
    bool isBgm,
    bool encodeOgg,
    const std::filesystem::path& outIndexJson,
    std::vector<ExtractedFileInfo>& outFiles,
    std::size_t& outLoopingCount,
    std::string& outError,
    const ExtractProgressFn& progress) {
    outFiles.clear();
    outLoopingCount = 0;

    std::ifstream ifs(archivePath, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Failed opening stream archive: " + archivePath.string();
        return false;
    }

    uint8_t shdr[8];
    ifs.read(reinterpret_cast<char*>(shdr), 8);
    if (ifs.gcount() != 8) {
        outError = "Truncated stream archive header: " + archivePath.string();
        return false;
    }

    const int32_t hdrSize = ReadI32LE(shdr + 0);
    const int32_t count = ReadI32LE(shdr + 4);
    if (count < 0 || count > 10000) {
        outError = "Invalid stream entry count: " + std::to_string(count);
        return false;
    }

    struct Entry {
        uint32_t pos = 0;
        uint32_t durMs = 0;
    };
    std::vector<Entry> entries(static_cast<std::size_t>(count));
    for (int32_t i = 0; i < count; ++i) {
        uint8_t eb[8];
        ifs.read(reinterpret_cast<char*>(eb), 8);
        if (ifs.gcount() != 8) {
            outError = "Truncated stream table in: " + archivePath.string();
            return false;
        }
        entries[i].pos = ReadU32LE(eb);
        entries[i].durMs = ReadU32LE(eb + 4);
    }

    nlohmann::ordered_json itemsJson = nlohmann::ordered_json::array();
    std::vector<uint8_t> pcmBytes;
    const std::string ext = encodeOgg ? ".ogg" : ".wav";

    for (int32_t i = 0; i < count; ++i) {
        if (progress && (i == 0 || (i + 1) % 10 == 0 || i + 1 == count)) {
            progress(static_cast<std::size_t>(i + 1), static_cast<std::size_t>(count),
                     "Extracting " + archivePath.filename().string() + " [" + std::to_string(i + 1) + "/" + std::to_string(count) + "]");
        }

        ifs.clear();
        ifs.seekg(static_cast<std::streamoff>(entries[i].pos), std::ios::beg);
        uint8_t wbuf[40];
        ifs.read(reinterpret_cast<char*>(wbuf), 40);
        if (ifs.gcount() != 40) continue;
        const SdWaveHdr wh = ParseWaveHdr(wbuf);
        if (wh.format != 1 || wh.size <= 0 || wh.channels <= 0 || wh.blockAlign <= 0 || wh.samplesPerSec <= 0) {
            continue;
        }

        ifs.seekg(static_cast<std::streamoff>(entries[i].pos) + 2048LL, std::ios::beg);
        pcmBytes.resize(static_cast<std::size_t>(wh.size));
        ifs.read(reinterpret_cast<char*>(pcmBytes.data()), wh.size);
        const std::size_t actualBytes = static_cast<std::size_t>(ifs.gcount());
        const std::size_t totalSamples = actualBytes / sizeof(int16_t);
        const std::size_t frameCount = totalSamples / static_cast<std::size_t>(wh.channels);

        uint32_t loopStart = 0;
        uint32_t loopLen = 0;
        if (isBgm && wh.endPoint > wh.loopPoint && wh.loopPoint >= 0) {
            loopStart = static_cast<uint32_t>(wh.loopPoint / wh.blockAlign);
            loopLen = static_cast<uint32_t>((wh.endPoint - wh.loopPoint) / wh.blockAlign);
            if (loopStart + loopLen > frameCount) {
                loopLen = (frameCount > loopStart) ? static_cast<uint32_t>(frameCount - loopStart) : 0u;
            }
            if (loopLen > 0) ++outLoopingCount;
        }

        std::ostringstream fname;
        fname << prefix << "_" << std::setw(3) << std::setfill('0') << i << ext;
        const auto outPath = outDir / fname.str();

        bool ok = false;
        if (encodeOgg) {
            ok = WavOggWriter::WriteOggVorbisPcm16(
                outPath,
                reinterpret_cast<const int16_t*>(pcmBytes.data()),
                frameCount,
                static_cast<uint32_t>(wh.samplesPerSec),
                static_cast<uint16_t>(wh.channels),
                0.5f,
                loopStart,
                loopLen,
                outError);
        } else {
            ok = WavOggWriter::WriteWavPcm16(
                outPath,
                reinterpret_cast<const int16_t*>(pcmBytes.data()),
                totalSamples,
                static_cast<uint32_t>(wh.samplesPerSec),
                static_cast<uint16_t>(wh.channels),
                loopStart,
                loopLen,
                outError);
        }
        if (!ok) return false;

        std::string sha;
        std::string shaErr;
        Sha256::HashFile(outPath, sha, shaErr);
        outFiles.push_back(ExtractedFileInfo{outPath, fname.str(), std::filesystem::file_size(outPath), sha});

        itemsJson.push_back({
            {"index", i},
            {"file", fname.str()},
            {"duration_ms", entries[i].durMs},
            {"sample_rate", wh.samplesPerSec},
            {"channels", wh.channels},
            {"frames", frameCount},
            {"volume", wh.volume},
            {"loop_start", loopStart},
            {"loop_length", loopLen}
        });
    }

    nlohmann::ordered_json index = {
        {"schema_version", 1},
        {"archive", archivePath.filename().string()},
        {"header_size", hdrSize},
        {"count", itemsJson.size()},
        {"items", itemsJson}
    };
    return WriteJson(outIndexJson, index, outError);
}

AudioExtractSummary AudioBankExtractor::ExtractAllRetailUsaAudio(
    const std::filesystem::path& audioBanksDir,
    const std::filesystem::path& outAudioDir,
    bool encodeStreamOgg,
    const ExtractProgressFn& progress) {
    AudioExtractSummary sum;
    std::error_code ec;
    std::vector<ExtractedFileInfo> files;

    const auto wavePath = audioBanksDir / "WaveData.bin";
    if (std::filesystem::exists(wavePath, ec)) {
        if (!ExtractWaveDataBin(wavePath, outAudioDir / "sfx", outAudioDir / "sfx_banks.json", files, sum.error, progress)) {
            return sum;
        }
        sum.sfxWavesExtracted = files.size();
    }

    const auto sePath = audioBanksDir / "SeData.bin";
    if (std::filesystem::exists(sePath, ec)) {
        if (!ExtractSequenceTableBin(sePath, "se", outAudioDir / "se_table.json", sum.error)) {
            return sum;
        }
    }

    const auto trsePath = audioBanksDir / "TrSeData.bin";
    if (std::filesystem::exists(trsePath, ec)) {
        if (!ExtractSequenceTableBin(trsePath, "trse", outAudioDir / "trse_table.json", sum.error)) {
            return sum;
        }
    }

    const auto bgmPath = audioBanksDir / "strbgm.vas";
    if (std::filesystem::exists(bgmPath, ec)) {
        std::size_t loops = 0;
        if (!ExtractStreamArchive(
                bgmPath, outAudioDir / "bgm", "bgm", true, encodeStreamOgg,
                outAudioDir / "bgm_index.json", files, loops, sum.error, progress)) {
            return sum;
        }
        sum.bgmTracksExtracted = files.size();
        sum.bgmTracksLooping = loops;
    }

    for (int i = 0; i < 16; ++i) {
        const auto vpath = audioBanksDir / ("voice" + std::to_string(i) + ".bin");
        if (!std::filesystem::exists(vpath, ec)) continue;
        std::size_t loops = 0;
        const std::string pfx = "voice" + std::to_string(i);
        if (!ExtractStreamArchive(
                vpath, outAudioDir / "voice" / pfx, pfx, false, encodeStreamOgg,
                outAudioDir / ("voice" + std::to_string(i) + "_index.json"),
                files, loops, sum.error, progress)) {
            return sum;
        }
        sum.voiceClipsExtracted += files.size();
    }

    sum.ok = true;
    return sum;
}

} // namespace opennexus
