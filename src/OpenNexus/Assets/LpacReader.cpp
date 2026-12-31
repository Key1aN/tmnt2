#include "Assets/LpacReader.hpp"

#include <cstring>
#include <fstream>

namespace opennexus {

namespace {

constexpr std::size_t kAlign = 64;

uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

std::size_t AlignUp(std::size_t v, std::size_t a) {
    const std::size_t r = v % a;
    return r ? (v + (a - r)) : v;
}

} // namespace

bool LpacReader::LoadFile(
    const std::filesystem::path& path,
    std::vector<LpacChunk>& outChunks,
    std::string& outError) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        outError = "Failed opening LPAC file: " + path.string();
        return false;
    }
    const std::streamsize sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<std::size_t>(sz > 0 ? sz : 0));
    if (sz > 0) ifs.read(reinterpret_cast<char*>(buf.data()), sz);
    return Parse(buf, outChunks, outError);
}

bool LpacReader::Parse(
    const std::vector<uint8_t>& bytes,
    std::vector<LpacChunk>& outChunks,
    std::string& outError) {
    outChunks.clear();
    if (bytes.size() < kAlign || std::memcmp(bytes.data(), "LPAC", 4) != 0) {
        outError = "Invalid LPAC magic header.";
        return false;
    }

    const uint32_t chunkCount = ReadU32LE(bytes.data() + 4);
    std::size_t pos = kAlign;

    for (uint32_t i = 0; i < chunkCount; ++i) {
        if (pos + kAlign > bytes.size()) {
            outError = "Truncated LPAC chunk header at index " + std::to_string(i);
            return false;
        }
        LpacChunk ch;
        ch.type = ReadU32LE(bytes.data() + pos + 0);
        ch.size = ReadU32LE(bytes.data() + pos + 4);
        const char* namePtr = reinterpret_cast<const char*>(bytes.data() + pos + 16);
        ch.name = std::string(namePtr, strnlen(namePtr, 16));
        std::memcpy(ch.extraHeader, bytes.data() + pos + 32, 32);

        const std::size_t payloadPos = pos + kAlign;
        if (payloadPos + ch.size > bytes.size()) {
            outError = "Truncated LPAC chunk payload '" + ch.name + "'";
            return false;
        }
        ch.payload.assign(bytes.begin() + static_cast<std::ptrdiff_t>(payloadPos),
                          bytes.begin() + static_cast<std::ptrdiff_t>(payloadPos + ch.size));
        outChunks.push_back(std::move(ch));
        pos = payloadPos + AlignUp(ch.size, kAlign);
    }
    return true;
}

} // namespace opennexus
