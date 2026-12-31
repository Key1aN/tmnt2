#include "Assets/SfdRemuxer.hpp"

#include "Assets/WavOggWriter.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <vector>

namespace opennexus {

namespace {

uint16_t ReadU16BE(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

int16_t ReadI16BE(const uint8_t* p) {
    return static_cast<int16_t>(ReadU16BE(p));
}

uint32_t ReadU32BE(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

bool DecodeAdx(
    const std::vector<uint8_t>& adx,
    std::vector<int16_t>& outPcm,
    uint32_t& outSampleRate,
    uint16_t& outChannels,
    uint32_t& outTotalSamples,
    std::string& outError) {
    if (adx.size() < 20 || ReadU16BE(adx.data()) != 0x8000u) {
        outError = "Invalid CRI ADX header magic (expected 0x8000).";
        return false;
    }

    const uint16_t copyrightOff = ReadU16BE(adx.data() + 2);
    const std::size_t dataStart = static_cast<std::size_t>(copyrightOff) + 4u;
    const uint8_t encoding = adx[4];
    const uint8_t blockSize = adx[5];
    const uint8_t sampleBits = adx[6];
    const uint8_t channels = adx[7];
    const uint32_t sampleRate = ReadU32BE(adx.data() + 8);
    const uint32_t totalSamples = ReadU32BE(adx.data() + 12);
    const uint16_t highpassFreq = ReadU16BE(adx.data() + 16);

    if (encoding != 3 || blockSize != 18 || sampleBits != 4 || channels == 0 || sampleRate == 0) {
        outError = "Unsupported ADX format parameters.";
        return false;
    }
    if (dataStart >= adx.size()) {
        outError = "ADX data offset exceeds stream length.";
        return false;
    }

    // Standard CRI ADX 2-pole LPC filter coefficients
    constexpr double kPi = 3.14159265358979323846;
    const double a = std::sqrt(2.0) - std::cos(2.0 * kPi * static_cast<double>(highpassFreq) / static_cast<double>(sampleRate));
    const double b = std::sqrt(2.0) - 1.0;
    const double c = (a - std::sqrt((a + b) * (a - b))) / b;
    const int32_t coef1 = static_cast<int32_t>(std::floor(c * 8192.0 + 0.5));
    const int32_t coef2 = static_cast<int32_t>(std::floor(c * c * -4096.0 + 0.5));

    outSampleRate = sampleRate;
    outChannels = channels;
    outTotalSamples = totalSamples;
    outPcm.assign(static_cast<std::size_t>(totalSamples) * channels, 0);

    std::vector<int32_t> hist1(channels, 0);
    std::vector<int32_t> hist2(channels, 0);

    const std::size_t frameStride = static_cast<std::size_t>(blockSize) * channels;
    std::size_t pos = dataStart;
    uint32_t sampleIdx = 0;

    while (pos + frameStride <= adx.size() && sampleIdx < totalSamples) {
        const uint32_t framesToEmit = std::min<uint32_t>(32u, totalSamples - sampleIdx);
        for (uint8_t ch = 0; ch < channels; ++ch) {
            const uint8_t* blk = adx.data() + pos + static_cast<std::size_t>(ch) * blockSize;
            const int32_t scale = static_cast<int32_t>(ReadI16BE(blk)) + 1;
            int32_t h1 = hist1[ch];
            int32_t h2 = hist2[ch];

            for (uint32_t si = 0; si < framesToEmit; ++si) {
                const uint8_t byteVal = blk[2 + (si >> 1)];
                int32_t nib = (si & 1u) == 0 ? (byteVal >> 4) : (byteVal & 0x0Fu);
                if (nib >= 8) nib -= 16; // sign-extend 4-bit nibble

                int32_t predicted = (coef1 * h1 + coef2 * h2) >> 12;
                int32_t sample = nib * scale + predicted;
                sample = std::clamp(sample, -32768, 32767);
                outPcm[static_cast<std::size_t>(sampleIdx + si) * channels + ch] = static_cast<int16_t>(sample);

                h2 = h1;
                h1 = sample;
            }
            hist1[ch] = h1;
            hist2[ch] = h2;
        }
        pos += frameStride;
        sampleIdx += framesToEmit;
    }

    return true;
}

std::size_t SkipMpeg1PesHeader(const uint8_t* p, std::size_t avail) {
    std::size_t i = 0;
    while (i < avail && p[i] == 0xFF) ++i;
    if (i < avail && (p[i] & 0xC0u) == 0x40u) i += 2;
    if (i < avail) {
        if ((p[i] & 0xF0u) == 0x20u) i += 5;
        else if ((p[i] & 0xF0u) == 0x30u) i += 10;
        else i += 1;
    }
    return (i <= avail) ? i : avail;
}

} // namespace

SfdRemuxResult SfdRemuxer::Remux(
    const std::filesystem::path& sfdPath,
    const std::filesystem::path& outDir,
    float oggQuality) {
    SfdRemuxResult res;

    std::ifstream ifs(sfdPath, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        res.error = "Failed opening SFD file: " + sfdPath.string();
        return res;
    }
    const std::streamsize sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(static_cast<std::size_t>(sz > 0 ? sz : 0));
    if (sz > 0) ifs.read(reinterpret_cast<char*>(data.data()), sz);
    ifs.close();

    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);

    const std::string stem = sfdPath.stem().string();
    res.videoPath = outDir / (stem + ".m1v");
    res.audioPath = outDir / (stem + ".ogg");

    std::ofstream vfs(res.videoPath, std::ios::binary | std::ios::trunc);
    if (!vfs.is_open()) {
        res.error = "Failed creating video output: " + res.videoPath.string();
        return res;
    }

    std::vector<uint8_t> adxStream;
    std::size_t pos = 0;
    while (pos + 6 <= data.size()) {
        if (data[pos] == 0x00 && data[pos + 1] == 0x00 && data[pos + 2] == 0x01) {
            const uint8_t sid = data[pos + 3];
            if (sid == 0xBA) {
                pos += 12; // MPEG-1 pack header
                continue;
            }
            if (sid == 0xB9) {
                break; // ISO_11172_end_code
            }
            if (sid == 0xBB || sid == 0xBE || sid == 0xBF || (sid >= 0xC0 && sid <= 0xEF)) {
                const uint16_t plen = ReadU16BE(data.data() + pos + 4);
                const std::size_t payloadStart = pos + 6;
                if (payloadStart + plen > data.size()) break;

                if (sid == 0xE0 || sid == 0xC0) {
                    const std::size_t hskip = SkipMpeg1PesHeader(data.data() + payloadStart, plen);
                    const uint8_t* elem = data.data() + payloadStart + hskip;
                    const std::size_t elemLen = plen - hskip;
                    if (sid == 0xE0 && elemLen > 0) {
                        vfs.write(reinterpret_cast<const char*>(elem), static_cast<std::streamsize>(elemLen));
                        res.videoBytes += elemLen;
                    } else if (sid == 0xC0 && elemLen > 0) {
                        adxStream.insert(adxStream.end(), elem, elem + elemLen);
                    }
                }
                pos = payloadStart + plen;
                continue;
            }
        }
        ++pos;
    }
    vfs.close();

    if (res.videoBytes == 0) {
        res.error = "No MPEG-1 video stream (0xE0) found in: " + sfdPath.string();
        return res;
    }

    if (!adxStream.empty()) {
        std::vector<int16_t> pcm;
        if (!DecodeAdx(adxStream, pcm, res.sampleRate, res.channels, res.totalSamples, res.error)) {
            return res;
        }
        if (!WavOggWriter::WriteOggVorbisPcm16(
                res.audioPath,
                pcm.data(),
                res.totalSamples,
                res.sampleRate,
                res.channels,
                oggQuality,
                0,
                0,
                res.error)) {
            return res;
        }
    }

    res.ok = true;
    return res;
}

} // namespace opennexus
