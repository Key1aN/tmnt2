#include "Assets/AfsExtractor.hpp"

#include "Core/Sha256.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_set>

namespace opennexus {

namespace {

uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

std::string SanitizeEntryName(const std::string& raw, std::size_t index) {
    std::string s = raw;
    for (char& ch : s) {
        if (ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' ||
            ch == '"' || ch == '<' || ch == '>' || ch == '|') {
            ch = '_';
        }
    }
    if (s.empty()) {
        std::ostringstream oss;
        oss << "entry_" << std::setw(4) << std::setfill('0') << index << ".bin";
        return oss.str();
    }
    return s;
}

} // namespace

bool AfsExtractor::Extract(
    const std::filesystem::path& afsPath,
    const std::filesystem::path& outDir,
    std::vector<ExtractedFileInfo>& outFiles,
    std::string& outError,
    const ExtractProgressFn& progress) {
    outFiles.clear();

    std::ifstream ifs(afsPath, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Failed to open AFS archive: " + afsPath.string();
        return false;
    }

    uint8_t hdr[8];
    ifs.read(reinterpret_cast<char*>(hdr), 8);
    if (ifs.gcount() != 8 || std::memcmp(hdr, "AFS\0", 4) != 0) {
        outError = "Invalid AFS magic in: " + afsPath.string();
        return false;
    }

    const uint32_t count = ReadU32LE(hdr + 4);
    if (count > 65536) {
        outError = "Unreasonable AFS entry count: " + std::to_string(count);
        return false;
    }

    struct EntryLoc {
        uint32_t offset = 0;
        uint32_t size = 0;
    };
    std::vector<EntryLoc> locs(count);
    std::vector<uint8_t> tableBytes(static_cast<std::size_t>(count + 1) * 8);
    ifs.read(reinterpret_cast<char*>(tableBytes.data()), static_cast<std::streamsize>(tableBytes.size()));
    if (static_cast<std::size_t>(ifs.gcount()) != tableBytes.size()) {
        outError = "Truncated AFS entry table in: " + afsPath.string();
        return false;
    }

    for (uint32_t i = 0; i < count; ++i) {
        locs[i].offset = ReadU32LE(tableBytes.data() + i * 8);
        locs[i].size = ReadU32LE(tableBytes.data() + i * 8 + 4);
    }

    const uint32_t fdOffset = ReadU32LE(tableBytes.data() + count * 8);
    const uint32_t fdSize = ReadU32LE(tableBytes.data() + count * 8 + 4);

    std::vector<std::string> names(count);
    if (fdOffset > 0 && fdSize >= count * 48u) {
        ifs.seekg(static_cast<std::streamoff>(fdOffset), std::ios::beg);
        std::vector<uint8_t> fdBuf(static_cast<std::size_t>(count) * 48);
        ifs.read(reinterpret_cast<char*>(fdBuf.data()), static_cast<std::streamsize>(fdBuf.size()));
        if (static_cast<std::size_t>(ifs.gcount()) == fdBuf.size()) {
            for (uint32_t i = 0; i < count; ++i) {
                const char* rawName = reinterpret_cast<const char*>(fdBuf.data() + i * 48);
                std::size_t len = 0;
                while (len < 32 && rawName[len] != '\0') ++len;
                names[i] = std::string(rawName, len);
            }
        }
    }

    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);
    if (ec) {
        outError = "Failed to create output directory '" + outDir.string() + "': " + ec.message();
        return false;
    }

    std::vector<uint8_t> chunk(1024 * 1024);
    std::unordered_set<std::string> usedLowerNames;
    for (uint32_t i = 0; i < count; ++i) {
        std::string entryName = SanitizeEntryName(names[i], i);
        std::string lowerKey = entryName;
        std::transform(lowerKey.begin(), lowerKey.end(), lowerKey.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (!usedLowerNames.insert(lowerKey).second) {
            // Retail AFS archives (e.g. TMNT.DAT) contain duplicate/32-char-truncated names.
            std::filesystem::path ep(entryName);
            std::ostringstream oss;
            oss << ep.stem().string() << "_idx" << std::setw(3) << std::setfill('0') << i
                << ep.extension().string();
            entryName = oss.str();
            std::string lowerUnique = entryName;
            std::transform(lowerUnique.begin(), lowerUnique.end(), lowerUnique.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            usedLowerNames.insert(lowerUnique);
        }
        if (progress) {
            progress(i + 1, count, afsPath.filename().string() + ": " + entryName);
        }

        const auto outPath = outDir / entryName;
        std::ofstream ofs(outPath, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            outError = "Failed to write extracted file: " + outPath.string();
            return false;
        }

        ifs.clear();
        ifs.seekg(static_cast<std::streamoff>(locs[i].offset), std::ios::beg);

        Sha256 sha;
        uint32_t remaining = locs[i].size;
        while (remaining > 0) {
            const std::size_t toRead = (remaining < chunk.size()) ? remaining : chunk.size();
            ifs.read(reinterpret_cast<char*>(chunk.data()), static_cast<std::streamsize>(toRead));
            const std::streamsize got = ifs.gcount();
            if (got <= 0) {
                outError = "Unexpected EOF reading entry '" + entryName + "' in " + afsPath.string();
                return false;
            }
            ofs.write(reinterpret_cast<const char*>(chunk.data()), got);
            sha.Update(chunk.data(), static_cast<std::size_t>(got));
            remaining -= static_cast<uint32_t>(got);
        }

        outFiles.push_back(ExtractedFileInfo{outPath, entryName, locs[i].size, sha.FinalizeHex()});
    }

    return true;
}

} // namespace opennexus
