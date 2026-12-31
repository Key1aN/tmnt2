#include "Assets/WavOggWriter.hpp"

#include <vorbis/vorbisenc.h>
#include <vorbis/vorbisfile.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

namespace opennexus {

namespace {

void WriteU16LE(std::ofstream& ofs, uint16_t v) {
    uint8_t b[2] = {static_cast<uint8_t>(v & 0xFFu), static_cast<uint8_t>((v >> 8) & 0xFFu)};
    ofs.write(reinterpret_cast<const char*>(b), 2);
}

void WriteU32LE(std::ofstream& ofs, uint32_t v) {
    uint8_t b[4] = {
        static_cast<uint8_t>(v & 0xFFu),
        static_cast<uint8_t>((v >> 8) & 0xFFu),
        static_cast<uint8_t>((v >> 16) & 0xFFu),
        static_cast<uint8_t>((v >> 24) & 0xFFu)
    };
    ofs.write(reinterpret_cast<const char*>(b), 4);
}

uint16_t ReadU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

void WriteInfoSubchunk(std::ofstream& ofs, const char id[4], const std::string& val) {
    std::string z = val;
    z.push_back('\0');
    const uint32_t sz = static_cast<uint32_t>(z.size());
    ofs.write(id, 4);
    WriteU32LE(ofs, sz);
    ofs.write(z.data(), sz);
    if (sz & 1u) {
        char pad = 0;
        ofs.write(&pad, 1);
    }
}

struct MemReader {
    const uint8_t* data = nullptr;
    std::size_t size = 0;
    std::size_t pos = 0;
};

std::size_t MemRead(void* ptr, std::size_t size, std::size_t nmemb, void* datasource) {
    auto* r = static_cast<MemReader*>(datasource);
    const std::size_t want = size * nmemb;
    const std::size_t avail = (r->pos < r->size) ? (r->size - r->pos) : 0;
    const std::size_t copy = (want < avail) ? want : avail;
    if (copy > 0) {
        std::memcpy(ptr, r->data + r->pos, copy);
        r->pos += copy;
    }
    return (size > 0) ? (copy / size) : 0;
}

int MemSeek(void* datasource, ogg_int64_t offset, int whence) {
    auto* r = static_cast<MemReader*>(datasource);
    int64_t next = 0;
    if (whence == SEEK_SET) next = offset;
    else if (whence == SEEK_CUR) next = static_cast<int64_t>(r->pos) + offset;
    else if (whence == SEEK_END) next = static_cast<int64_t>(r->size) + offset;
    else return -1;
    if (next < 0 || static_cast<uint64_t>(next) > r->size) return -1;
    r->pos = static_cast<std::size_t>(next);
    return 0;
}

long MemTell(void* datasource) {
    auto* r = static_cast<MemReader*>(datasource);
    return static_cast<long>(r->pos);
}

int MemClose(void*) {
    return 0;
}

std::string ToUpperAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return s;
}

std::string ToLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

} // namespace

bool WavOggWriter::WriteWavPcm16(
    const std::filesystem::path& path,
    const int16_t* pcmSamples,
    std::size_t sampleCountTotal,
    uint32_t sampleRate,
    uint16_t channels,
    uint32_t loopStartSample,
    uint32_t loopLengthSamples,
    std::string& outError) {
    if (channels == 0 || sampleRate == 0) {
        outError = "Invalid WAV sampleRate or channel count.";
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed creating WAV file: " + path.string();
        return false;
    }

    const uint32_t dataBytes = static_cast<uint32_t>(sampleCountTotal * sizeof(int16_t));
    const uint16_t blockAlign = static_cast<uint16_t>(channels * 2);
    const uint32_t byteRate = sampleRate * blockAlign;
    const bool hasLoop = (loopLengthSamples > 0);

    // Optional LIST/INFO payload with LOOPSTART & LOOPLENGTH tags
    std::string lsVal = std::to_string(loopStartSample);
    std::string llVal = std::to_string(loopLengthSamples);
    auto paddedLen = [](const std::string& s) -> uint32_t {
        uint32_t n = static_cast<uint32_t>(s.size() + 1);
        return n + (n & 1u);
    };
    const uint32_t infoBytes = hasLoop ? (4u + 8u + paddedLen("LOOPSTART=" + lsVal) + 8u + paddedLen("LOOPLENGTH=" + llVal)) : 0u;
    const uint32_t smplBytes = hasLoop ? (36u + 24u) : 0u;

    const uint32_t riffPayload = 4u + (8u + 16u) + (8u + dataBytes) +
                                 (hasLoop ? (8u + smplBytes) + (8u + infoBytes) : 0u);

    ofs.write("RIFF", 4);
    WriteU32LE(ofs, riffPayload);
    ofs.write("WAVE", 4);

    // fmt chunk
    ofs.write("fmt ", 4);
    WriteU32LE(ofs, 16u);
    WriteU16LE(ofs, 1u); // PCM
    WriteU16LE(ofs, channels);
    WriteU32LE(ofs, sampleRate);
    WriteU32LE(ofs, byteRate);
    WriteU16LE(ofs, blockAlign);
    WriteU16LE(ofs, 16u);

    // data chunk
    ofs.write("data", 4);
    WriteU32LE(ofs, dataBytes);
    if (dataBytes > 0 && pcmSamples != nullptr) {
        ofs.write(reinterpret_cast<const char*>(pcmSamples), dataBytes);
    }

    if (hasLoop) {
        // Standard RIFF smpl chunk (1 forward loop)
        const uint32_t loopEnd = loopStartSample + loopLengthSamples - 1u;
        const uint32_t samplePeriodNs = 1000000000u / sampleRate;
        ofs.write("smpl", 4);
        WriteU32LE(ofs, smplBytes);
        WriteU32LE(ofs, 0u);             // manufacturer
        WriteU32LE(ofs, 0u);             // product
        WriteU32LE(ofs, samplePeriodNs); // sample period
        WriteU32LE(ofs, 60u);            // MIDI unity note
        WriteU32LE(ofs, 0u);             // pitch fraction
        WriteU32LE(ofs, 0u);             // SMPTE format
        WriteU32LE(ofs, 0u);             // SMPTE offset
        WriteU32LE(ofs, 1u);             // num sample loops
        WriteU32LE(ofs, 0u);             // sampler data
        // SampleLoop
        WriteU32LE(ofs, 0u);              // cue point ID
        WriteU32LE(ofs, 0u);              // type: forward loop
        WriteU32LE(ofs, loopStartSample); // start
        WriteU32LE(ofs, loopEnd);         // end (inclusive)
        WriteU32LE(ofs, 0u);              // fraction
        WriteU32LE(ofs, 0u);              // play count (0 = infinite)

        // LIST/INFO chunk carrying human-readable LOOPSTART/LOOPLENGTH
        ofs.write("LIST", 4);
        WriteU32LE(ofs, infoBytes);
        ofs.write("INFO", 4);
        WriteInfoSubchunk(ofs, "ICMT", "LOOPSTART=" + lsVal);
        WriteInfoSubchunk(ofs, "ISFT", "LOOPLENGTH=" + llVal);
    }

    if (!ofs.good()) {
        outError = "Failed writing WAV data: " + path.string();
        return false;
    }
    return true;
}

bool WavOggWriter::ReadWavPcm16(
    const std::vector<uint8_t>& bytes,
    DecodedAudio& out,
    std::string& outError) {
    out = DecodedAudio{};
    if (bytes.size() < 44 ||
        std::memcmp(bytes.data(), "RIFF", 4) != 0 ||
        std::memcmp(bytes.data() + 8, "WAVE", 4) != 0) {
        outError = "Invalid RIFF/WAVE header.";
        return false;
    }

    bool gotFmt = false;
    bool gotData = false;
    std::size_t pos = 12;
    while (pos + 8 <= bytes.size()) {
        const char* id = reinterpret_cast<const char*>(bytes.data() + pos);
        const uint32_t sz = ReadU32LE(bytes.data() + pos + 4);
        const std::size_t payload = pos + 8;
        if (payload + sz > bytes.size()) break;

        if (std::memcmp(id, "fmt ", 4) == 0 && sz >= 16) {
            const uint16_t fmt = ReadU16LE(bytes.data() + payload);
            if (fmt != 1u) {
                outError = "Unsupported WAV format tag (only PCM16 supported).";
                return false;
            }
            out.channels = ReadU16LE(bytes.data() + payload + 2);
            out.sampleRate = ReadU32LE(bytes.data() + payload + 4);
            gotFmt = true;
        } else if (std::memcmp(id, "data", 4) == 0) {
            const std::size_t count = sz / sizeof(int16_t);
            out.samples.resize(count);
            if (count > 0) {
                std::memcpy(out.samples.data(), bytes.data() + payload, count * sizeof(int16_t));
            }
            gotData = true;
        } else if (std::memcmp(id, "smpl", 4) == 0 && sz >= 60) {
            const uint32_t numLoops = ReadU32LE(bytes.data() + payload + 28);
            if (numLoops > 0) {
                const uint32_t start = ReadU32LE(bytes.data() + payload + 36 + 8);
                const uint32_t end = ReadU32LE(bytes.data() + payload + 36 + 12);
                if (end >= start) {
                    out.loopStartSample = start;
                    out.loopLengthSamples = (end - start) + 1u;
                }
            }
        }
        pos = payload + sz + (sz & 1u);
    }

    if (!gotFmt || !gotData || out.channels == 0 || out.sampleRate == 0) {
        outError = "WAV missing fmt or data chunk.";
        return false;
    }
    return true;
}

bool WavOggWriter::WriteOggVorbisPcm16(
    const std::filesystem::path& path,
    const int16_t* pcmSamples,
    std::size_t frameCount,
    uint32_t sampleRate,
    uint16_t channels,
    float quality,
    uint32_t loopStartSample,
    uint32_t loopLengthSamples,
    std::string& outError) {
    if (channels == 0 || sampleRate == 0) {
        outError = "Invalid OGG sampleRate or channel count.";
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed creating OGG file: " + path.string();
        return false;
    }

    vorbis_info vi;
    vorbis_info_init(&vi);
    if (vorbis_encode_init_vbr(&vi, channels, static_cast<long>(sampleRate), quality) != 0) {
        vorbis_info_clear(&vi);
        outError = "vorbis_encode_init_vbr failed.";
        return false;
    }

    vorbis_comment vc;
    vorbis_comment_init(&vc);
    vorbis_comment_add_tag(&vc, "ENCODER", "OpenNexus");
    if (loopLengthSamples > 0) {
        vorbis_comment_add_tag(&vc, "LOOPSTART", std::to_string(loopStartSample).c_str());
        vorbis_comment_add_tag(&vc, "LOOPLENGTH", std::to_string(loopLengthSamples).c_str());
    }

    vorbis_dsp_state vd;
    vorbis_block vb;
    vorbis_analysis_init(&vd, &vi);
    vorbis_block_init(&vd, &vb);

    ogg_stream_state os;
    ogg_stream_init(&os, 0x4F4E5832); // deterministic serialno

    ogg_packet header, headerComm, headerCode;
    vorbis_analysis_headerout(&vd, &vc, &header, &headerComm, &headerCode);
    ogg_stream_packetin(&os, &header);
    ogg_stream_packetin(&os, &headerComm);
    ogg_stream_packetin(&os, &headerCode);

    ogg_page og;
    while (ogg_stream_flush(&os, &og) != 0) {
        ofs.write(reinterpret_cast<const char*>(og.header), og.header_len);
        ofs.write(reinterpret_cast<const char*>(og.body), og.body_len);
    }

    constexpr std::size_t kChunkFrames = 4096;
    std::size_t offsetFrames = 0;
    ogg_packet op;
    bool eos = false;

    while (!eos) {
        const std::size_t remaining = frameCount - offsetFrames;
        if (remaining == 0) {
            vorbis_analysis_wrote(&vd, 0);
        } else {
            const std::size_t todo = (remaining < kChunkFrames) ? remaining : kChunkFrames;
            float** buffer = vorbis_analysis_buffer(&vd, static_cast<int>(todo));
            for (std::size_t i = 0; i < todo; ++i) {
                for (uint16_t ch = 0; ch < channels; ++ch) {
                    const int16_t s = pcmSamples[(offsetFrames + i) * channels + ch];
                    buffer[ch][i] = static_cast<float>(s) / 32768.0f;
                }
            }
            vorbis_analysis_wrote(&vd, static_cast<int>(todo));
            offsetFrames += todo;
        }

        while (vorbis_analysis_blockout(&vd, &vb) == 1) {
            vorbis_analysis(&vb, nullptr);
            vorbis_bitrate_addblock(&vb);
            while (vorbis_bitrate_flushpacket(&vd, &op) != 0) {
                ogg_stream_packetin(&os, &op);
                while (!eos && ogg_stream_pageout(&os, &og) != 0) {
                    ofs.write(reinterpret_cast<const char*>(og.header), og.header_len);
                    ofs.write(reinterpret_cast<const char*>(og.body), og.body_len);
                    if (ogg_page_eos(&og)) eos = true;
                }
            }
        }
    }

    ogg_stream_clear(&os);
    vorbis_block_clear(&vb);
    vorbis_dsp_clear(&vd);
    vorbis_comment_clear(&vc);
    vorbis_info_clear(&vi);

    if (!ofs.good()) {
        outError = "Failed writing OGG stream: " + path.string();
        return false;
    }
    return true;
}

bool WavOggWriter::ReadOggVorbisPcm16(
    const std::vector<uint8_t>& bytes,
    DecodedAudio& out,
    std::string& outError) {
    out = DecodedAudio{};
    MemReader reader{bytes.data(), bytes.size(), 0};
    ov_callbacks cb{MemRead, MemSeek, MemClose, MemTell};

    OggVorbis_File vf{};
    if (ov_open_callbacks(&reader, &vf, nullptr, 0, cb) != 0) {
        outError = "Failed opening Ogg Vorbis stream from memory.";
        return false;
    }

    vorbis_info* vi = ov_info(&vf, -1);
    if (!vi || vi->channels <= 0 || vi->rate <= 0) {
        ov_clear(&vf);
        outError = "Invalid Ogg Vorbis stream info.";
        return false;
    }
    out.channels = static_cast<uint16_t>(vi->channels);
    out.sampleRate = static_cast<uint32_t>(vi->rate);

    if (vorbis_comment* vc = ov_comment(&vf, -1)) {
        for (int i = 0; i < vc->comments; ++i) {
            std::string entry(vc->user_comments[i], static_cast<std::size_t>(vc->comment_lengths[i]));
            auto eq = entry.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = ToUpperAscii(entry.substr(0, eq));
            const std::string val = entry.substr(eq + 1);
            if (key == "LOOPSTART") {
                out.loopStartSample = static_cast<uint32_t>(std::strtoul(val.c_str(), nullptr, 10));
            } else if (key == "LOOPLENGTH") {
                out.loopLengthSamples = static_cast<uint32_t>(std::strtoul(val.c_str(), nullptr, 10));
            }
        }
    }

    char pcmBuf[8192];
    int bitstream = 0;
    while (true) {
        long ret = ov_read(&vf, pcmBuf, sizeof(pcmBuf), 0, 2, 1, &bitstream);
        if (ret == 0) break;
        if (ret < 0) {
            ov_clear(&vf);
            outError = "Error decoding Ogg Vorbis stream.";
            return false;
        }
        const std::size_t samplesRead = static_cast<std::size_t>(ret) / sizeof(int16_t);
        const std::size_t oldSize = out.samples.size();
        out.samples.resize(oldSize + samplesRead);
        std::memcpy(out.samples.data() + oldSize, pcmBuf, samplesRead * sizeof(int16_t));
    }

    ov_clear(&vf);
    return true;
}

bool WavOggWriter::LoadAudioFromBytes(
    const std::string& virtualPath,
    const std::vector<uint8_t>& bytes,
    DecodedAudio& out,
    std::string& outError) {
    const std::string low = ToLowerAscii(virtualPath);
    if (low.size() >= 4 && low.substr(low.size() - 4) == ".ogg") {
        return ReadOggVorbisPcm16(bytes, out, outError);
    }
    if (low.size() >= 4 && low.substr(low.size() - 4) == ".wav") {
        return ReadWavPcm16(bytes, out, outError);
    }
    // Magic fallback
    if (bytes.size() >= 4 && std::memcmp(bytes.data(), "OggS", 4) == 0) {
        return ReadOggVorbisPcm16(bytes, out, outError);
    }
    return ReadWavPcm16(bytes, out, outError);
}

} // namespace opennexus
