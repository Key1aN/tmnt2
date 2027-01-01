#include "Assets/RwTextureToPng.hpp"

#include <miniz.h>

#include <algorithm>
#include <cstring>
#include <fstream>

namespace opennexus {

namespace {

uint16_t ReadU16LE(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

std::string SanitizeFilename(const std::string& raw, std::size_t idx) {
    std::string s = raw;
    for (char& ch : s) {
        if (ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' ||
            ch == '"' || ch == '<' || ch == '>' || ch == '|') {
            ch = '_';
        }
    }
    return s.empty() ? ("tex_" + std::to_string(idx)) : s;
}

bool DecodeRwImageChunk(
    const uint8_t* data,
    std::size_t avail,
    std::size_t& outConsumed,
    DecodedTexture& outTex) {
    if (avail < 12) return false;
    const uint32_t id = ReadU32LE(data);
    const uint32_t sz = ReadU32LE(data + 4);
    if (id != 0x0018u || 12u + sz > avail) return false; // rwID_IMAGE

    const uint8_t* p = data + 12;
    const uint8_t* end = p + sz;
    if (p + 12 > end || ReadU32LE(p) != 0x0001u) return false; // rwID_STRUCT
    const uint32_t stSz = ReadU32LE(p + 4);
    const uint8_t* st = p + 12;
    if (st + 16 > end || stSz < 16) return false;

    const int32_t width = static_cast<int32_t>(ReadU32LE(st + 0));
    const int32_t height = static_cast<int32_t>(ReadU32LE(st + 4));
    const int32_t depth = static_cast<int32_t>(ReadU32LE(st + 8));
    const int32_t stride = static_cast<int32_t>(ReadU32LE(st + 12));
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096) return false;

    const uint8_t* pixels = st + 16;
    const std::size_t palCount = (depth == 8) ? 256u : (depth == 4 ? 16u : 0u);
    const std::size_t palBytes = palCount * 4u;
    const std::size_t rawBytes = static_cast<std::size_t>(stride) * static_cast<std::size_t>(height);
    const std::size_t needed = rawBytes + palBytes;
    if (pixels + needed > end) return false;

    outTex.width = width;
    outTex.height = height;
    outTex.rgbaPixels.assign(static_cast<std::size_t>(width * height * 4), 255);

    // In RenderWare rwID_IMAGE (0x0018), pixel rows come FIRST and palette entries FOLLOW.
    const uint8_t* raw = pixels;
    const uint8_t* palette = palBytes ? (pixels + rawBytes) : nullptr;

    for (int32_t y = 0; y < height; ++y) {
        const uint8_t* row = raw + static_cast<std::size_t>(y * stride);
        uint8_t* dst = outTex.rgbaPixels.data() + static_cast<std::size_t>(y * width * 4);
        if (depth == 32) {
            std::memcpy(dst, row, static_cast<std::size_t>(width * 4));
        } else if (depth == 24) {
            for (int32_t x = 0; x < width; ++x) {
                dst[x * 4 + 0] = row[x * 3 + 0];
                dst[x * 4 + 1] = row[x * 3 + 1];
                dst[x * 4 + 2] = row[x * 3 + 2];
                dst[x * 4 + 3] = 255;
            }
        } else if (depth == 8 && palette) {
            for (int32_t x = 0; x < width; ++x) {
                const uint8_t idx = row[x];
                dst[x * 4 + 0] = palette[idx * 4 + 0];
                dst[x * 4 + 1] = palette[idx * 4 + 1];
                dst[x * 4 + 2] = palette[idx * 4 + 2];
                dst[x * 4 + 3] = palette[idx * 4 + 3];
            }
        } else if (depth == 4 && palette) {
            const bool unpackedBytes = (stride >= width);
            for (int32_t x = 0; x < width; ++x) {
                const uint8_t idx = unpackedBytes
                    ? (row[x] & 0x0Fu)
                    : ((x & 1) ? (row[x >> 1] & 0x0Fu) : (row[x >> 1] >> 4));
                dst[x * 4 + 0] = palette[idx * 4 + 0];
                dst[x * 4 + 1] = palette[idx * 4 + 1];
                dst[x * 4 + 2] = palette[idx * 4 + 2];
                dst[x * 4 + 3] = palette[idx * 4 + 3];
            }
        } else {
            return false;
        }
    }

    outConsumed = 12u + sz;
    return true;
}

} // namespace

bool RwTextureToPng::DecodePITexDictionary(
    const std::vector<uint8_t>& chunkBytes,
    std::vector<DecodedTexture>& outTextures,
    std::string& outError) {
    outTextures.clear();
    if (chunkBytes.size() < 16 || ReadU32LE(chunkBytes.data()) != 0x0023u) {
        outError = "Not a RenderWare RtPITexDictionary (0x0023) chunk.";
        return false;
    }

    const uint32_t dictSize = ReadU32LE(chunkBytes.data() + 4);
    const std::size_t dictEnd = std::min<std::size_t>(chunkBytes.size(), 12u + dictSize);
    std::size_t pos = 12;

    if (pos + 4 > dictEnd) {
        outError = "Truncated PITexDictionary header.";
        return false;
    }
    const uint16_t numTextures = ReadU16LE(chunkBytes.data() + pos);
    pos += 4; // numTextures + deviceId

    for (uint16_t ti = 0; ti < numTextures; ++ti) {
        if (pos + 4 > dictEnd) break;
        const uint32_t numMips = ReadU32LE(chunkBytes.data() + pos);
        pos += 4;

        DecodedTexture baseMip;
        bool gotBase = false;
        for (uint32_t mi = 0; mi < numMips; ++mi) {
            std::size_t consumed = 0;
            DecodedTexture mip;
            if (!DecodeRwImageChunk(chunkBytes.data() + pos, dictEnd - pos, consumed, mip)) {
                outError = "Failed decoding rwID_IMAGE inside PITexDictionary at texture " + std::to_string(ti);
                return false;
            }
            if (!gotBase) {
                baseMip = std::move(mip);
                gotBase = true;
            }
            pos += consumed;
        }

        // Parse trailing texture metadata chunk (TMNT2 RW 3.7 writes full rwID_TEXTURE 0x0006).
        std::string texName;
        std::string maskName;
        uint32_t filterFlags = 0;
        if (pos + 12 <= dictEnd && ReadU32LE(chunkBytes.data() + pos) == 0x0006u) {
            const uint32_t texChunkSz = ReadU32LE(chunkBytes.data() + pos + 4);
            const std::size_t texEnd = std::min<std::size_t>(dictEnd, pos + 12 + texChunkSz);
            std::size_t tp = pos + 12;
            int strIndex = 0;
            while (tp + 12 <= texEnd) {
                const uint32_t sid = ReadU32LE(chunkBytes.data() + tp);
                const uint32_t ssz = ReadU32LE(chunkBytes.data() + tp + 4);
                if (tp + 12 + ssz > texEnd) break;
                if (sid == 0x0001u && ssz >= 4) {
                    filterFlags = ReadU32LE(chunkBytes.data() + tp + 12);
                } else if (sid == 0x0002u) {
                    const char* s = reinterpret_cast<const char*>(chunkBytes.data() + tp + 12);
                    std::string val(s, strnlen(s, ssz));
                    if (strIndex == 0) texName = std::move(val);
                    else if (strIndex == 1) maskName = std::move(val);
                    ++strIndex;
                }
                tp += 12 + ssz;
            }
            pos = texEnd;
        } else if (pos + 12 <= dictEnd && ReadU32LE(chunkBytes.data() + pos) == 0x0002u) {
            const uint32_t strSz = ReadU32LE(chunkBytes.data() + pos + 4);
            if (pos + 12 + strSz <= dictEnd) {
                const char* s = reinterpret_cast<const char*>(chunkBytes.data() + pos + 12);
                texName = std::string(s, strnlen(s, strSz));
                pos += 12 + strSz;
            }
            // Optional mask string
            if (pos + 12 <= dictEnd && ReadU32LE(chunkBytes.data() + pos) == 0x0002u) {
                const uint32_t mSz = ReadU32LE(chunkBytes.data() + pos + 4);
                if (pos + 12 + mSz <= dictEnd) {
                    const char* ms = reinterpret_cast<const char*>(chunkBytes.data() + pos + 12);
                    maskName = std::string(ms, strnlen(ms, mSz));
                    pos += 12 + mSz;
                }
            }
            // Optional filter/addressing/flags
            if (pos + 12 <= dictEnd && ReadU32LE(chunkBytes.data() + pos) == 0x0001u) {
                const uint32_t fSz = ReadU32LE(chunkBytes.data() + pos + 4);
                if (fSz >= 4 && pos + 12 + 4 <= dictEnd) {
                    filterFlags = ReadU32LE(chunkBytes.data() + pos + 12);
                }
                if (pos + 12 + fSz <= dictEnd) pos += 12 + fSz;
            }
        } else if (pos + 68 <= dictEnd) {
            // Alternate RtPITexDictionary layout: fixed 32-byte name + 32-byte mask + 4-byte flags
            const uint32_t nextId = ReadU32LE(chunkBytes.data() + pos);
            if (nextId != 0x0018u && nextId > 16u) {
                const char* s = reinterpret_cast<const char*>(chunkBytes.data() + pos);
                texName = std::string(s, strnlen(s, 32));
                const char* ms = reinterpret_cast<const char*>(chunkBytes.data() + pos + 32);
                maskName = std::string(ms, strnlen(ms, 32));
                filterFlags = ReadU32LE(chunkBytes.data() + pos + 64);
                pos += 68;
            }
        }

        if (gotBase) {
            baseMip.name = SanitizeFilename(texName, ti);
            baseMip.maskName = maskName;
            baseMip.filterFlags = filterFlags;
            outTextures.push_back(std::move(baseMip));
        }
    }

    return !outTextures.empty();
}

bool RwTextureToPng::WritePngRgba(
    const std::filesystem::path& path,
    const uint8_t* rgbaPixels,
    int width,
    int height,
    std::string& outError) {
    if (!rgbaPixels || width <= 0 || height <= 0) {
        outError = "Invalid image data for PNG export.";
        return false;
    }

    std::size_t pngSize = 0;
    void* pngData = tdefl_write_image_to_png_file_in_memory_ex(
        rgbaPixels, width, height, 4, &pngSize, 6, MZ_FALSE);
    if (!pngData || pngSize == 0) {
        outError = "miniz PNG encoding failed.";
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        mz_free(pngData);
        outError = "Failed creating PNG file: " + path.string();
        return false;
    }
    ofs.write(reinterpret_cast<const char*>(pngData), static_cast<std::streamsize>(pngSize));
    mz_free(pngData);
    return ofs.good();
}

} // namespace opennexus
