#include "Assets/IsoCabExtractor.hpp"

#include <miniz.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>

namespace opennexus {

namespace {

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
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

std::string StripIsoVersion(const std::string& raw) {
    auto semi = raw.find(';');
    return (semi == std::string::npos) ? raw : raw.substr(0, semi);
}

struct CabFolder {
    uint32_t coffCabStart = 0;
    uint16_t cCFData = 0;
    uint16_t typeCompress = 0;
};

struct CabFile {
    uint32_t cbFile = 0;
    uint32_t uoffFolderStart = 0;
    uint16_t iFolder = 0;
    std::string name;
};

struct CabHeader {
    IsoFileRange source;
    uint32_t cbCab = 0;
    uint32_t coffFiles = 0;
    uint16_t cFolders = 0;
    uint16_t cFiles = 0;
    uint16_t flags = 0;
    std::string prevCab;
    std::string nextCab;
    std::vector<CabFolder> folders;
    std::vector<CabFile> files;
};

std::string ReadCStrFromFile(std::ifstream& ifs) {
    std::string out;
    char ch = 0;
    while (ifs.get(ch) && ch != '\0') {
        out.push_back(ch);
    }
    return out;
}

bool ParseCabHeader(const IsoFileRange& range, CabHeader& out, std::string& outError) {
    out = CabHeader{};
    out.source = range;

    std::ifstream ifs(range.isoPath, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Failed to open ISO: " + range.isoPath.string();
        return false;
    }
    ifs.seekg(static_cast<std::streamoff>(range.byteOffset), std::ios::beg);

    uint8_t hdr[36];
    ifs.read(reinterpret_cast<char*>(hdr), 36);
    if (ifs.gcount() != 36) {
        outError = "Truncated cabinet header: " + range.fileName;
        return false;
    }
    if (std::memcmp(hdr, "ISc(", 4) == 0) {
        outError = "InstallShield CAB ('ISc(') detected in " + range.fileName +
                   " — not a Microsoft MSCF data cabinet";
        return false;
    }
    if (std::memcmp(hdr, "MSCF", 4) != 0) {
        outError = "Invalid MSCF signature in cabinet: " + range.fileName;
        return false;
    }

    out.cbCab = ReadU32LE(hdr + 8);
    out.coffFiles = ReadU32LE(hdr + 16);
    out.cFolders = ReadU16LE(hdr + 26);
    out.cFiles = ReadU16LE(hdr + 28);
    out.flags = ReadU16LE(hdr + 30);

    if (out.flags & 0x0004u) { // cfhdrRESERVE_PRESENT
        uint8_t res[4];
        ifs.read(reinterpret_cast<char*>(res), 4);
        const uint16_t cbCFHeader = ReadU16LE(res);
        if (cbCFHeader > 0) {
            ifs.seekg(static_cast<std::streamoff>(cbCFHeader), std::ios::cur);
        }
    }
    if (out.flags & 0x0001u) { // cfhdrPREV_CABINET
        out.prevCab = ReadCStrFromFile(ifs);
        (void)ReadCStrFromFile(ifs); // prevDisk
    }
    if (out.flags & 0x0002u) { // cfhdrNEXT_CABINET
        out.nextCab = ReadCStrFromFile(ifs);
        (void)ReadCStrFromFile(ifs); // nextDisk
    }

    out.folders.resize(out.cFolders);
    for (uint16_t i = 0; i < out.cFolders; ++i) {
        uint8_t fbuf[8];
        ifs.read(reinterpret_cast<char*>(fbuf), 8);
        if (ifs.gcount() != 8) {
            outError = "Truncated CFFOLDER in " + range.fileName;
            return false;
        }
        out.folders[i].coffCabStart = ReadU32LE(fbuf);
        out.folders[i].cCFData = ReadU16LE(fbuf + 4);
        out.folders[i].typeCompress = ReadU16LE(fbuf + 6);
    }

    ifs.seekg(static_cast<std::streamoff>(range.byteOffset + out.coffFiles), std::ios::beg);
    out.files.resize(out.cFiles);
    for (uint16_t i = 0; i < out.cFiles; ++i) {
        uint8_t fbuf[16];
        ifs.read(reinterpret_cast<char*>(fbuf), 16);
        if (ifs.gcount() != 16) {
            outError = "Truncated CFFILE in " + range.fileName;
            return false;
        }
        out.files[i].cbFile = ReadU32LE(fbuf);
        out.files[i].uoffFolderStart = ReadU32LE(fbuf + 4);
        out.files[i].iFolder = ReadU16LE(fbuf + 8);
        out.files[i].name = ReadCStrFromFile(ifs);
    }

    return true;
}

class MsZipFolderReader {
public:
    static constexpr std::size_t kDictSize = 32768;

    MsZipFolderReader() : m_dict{}, m_dictFilled(0) {}

    bool DecompressBlock(
        const uint8_t* compData,
        std::size_t compSize,
        std::size_t expectedUncompSize,
        std::vector<uint8_t>& outBlock,
        std::string& outError) {
        if (compSize < 2 || compData[0] != 'C' || compData[1] != 'K') {
            outError = "Invalid MSZIP block signature (expected 'CK').";
            return false;
        }

        // Build contiguous output buffer with trailing dictionary history when available.
        // tinfl expects the dictionary at the start of the output ring buffer.
        std::vector<uint8_t> ring(kDictSize + expectedUncompSize, 0);
        if (m_dictFilled > 0) {
            std::memcpy(ring.data() + (kDictSize - m_dictFilled), m_dict.data() + (kDictSize - m_dictFilled), m_dictFilled);
        }

        tinfl_decompressor decomp;
        tinfl_init(&decomp);

        std::size_t inBytes = compSize - 2;
        std::size_t outBytes = expectedUncompSize;
        const tinfl_status status = tinfl_decompress(
            &decomp,
            compData + 2,
            &inBytes,
            ring.data(),
            ring.data() + kDictSize,
            &outBytes,
            TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);

        if (status != TINFL_STATUS_DONE) {
            outError = "MSZIP tinfl_decompress failed with status " + std::to_string(static_cast<int>(status));
            return false;
        }
        if (outBytes != expectedUncompSize) {
            outError = "MSZIP block size mismatch: got " + std::to_string(outBytes) +
                       ", expected " + std::to_string(expectedUncompSize);
            return false;
        }

        outBlock.assign(ring.data() + kDictSize, ring.data() + kDictSize + outBytes);

        // Update sliding 32KB dictionary with tail of combined buffer.
        const std::size_t totalValid = m_dictFilled + outBytes;
        if (totalValid >= kDictSize) {
            std::memcpy(m_dict.data(), ring.data() + (kDictSize + outBytes - kDictSize), kDictSize);
            m_dictFilled = kDictSize;
        } else {
            std::memcpy(m_dict.data() + (kDictSize - totalValid), ring.data() + (kDictSize - m_dictFilled), totalValid);
            m_dictFilled = totalValid;
        }
        return true;
    }

private:
    std::array<uint8_t, kDictSize> m_dict;
    std::size_t m_dictFilled;
};

struct OutputTarget {
    std::string name;
    uint32_t startOffset = 0;
    uint32_t size = 0;
    uint32_t written = 0;
    std::unique_ptr<std::ofstream> stream;
    std::filesystem::path path;
};

bool StreamFolderToTargets(
    const CabHeader& firstCab,
    uint16_t folderIndex,
    const CabHeader* nextCab,
    std::vector<OutputTarget>& targets,
    std::string& outError,
    const ExtractProgressFn& progress,
    std::size_t& progressStep,
    std::size_t progressTotal) {
    const CabFolder& folder = firstCab.folders[folderIndex];
    if ((folder.typeCompress & 0x0Fu) != 1u) {
        outError = "Unsupported CAB compression type: " + std::to_string(folder.typeCompress & 0x0Fu) +
                   " (only MSZIP is supported in Phase 1).";
        return false;
    }

    std::ifstream ifs(firstCab.source.isoPath, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Failed to open ISO: " + firstCab.source.isoPath.string();
        return false;
    }
    ifs.seekg(static_cast<std::streamoff>(firstCab.source.byteOffset + folder.coffCabStart), std::ios::beg);

    MsZipFolderReader mszip;
    uint64_t folderOffset = 0;
    std::vector<uint8_t> carryComp;

    auto feedUncompressed = [&](const std::vector<uint8_t>& block) -> bool {
        const uint64_t blockStart = folderOffset;
        const uint64_t blockEnd = folderOffset + block.size();

        for (auto& t : targets) {
            const uint64_t fStart = t.startOffset;
            const uint64_t fEnd = static_cast<uint64_t>(t.startOffset) + t.size;
            const uint64_t lo = std::max(blockStart, fStart);
            const uint64_t hi = std::min(blockEnd, fEnd);
            if (hi > lo) {
                t.stream->write(
                    reinterpret_cast<const char*>(block.data() + (lo - blockStart)),
                    static_cast<std::streamsize>(hi - lo));
                if (!t.stream->good()) {
                    outError = "Write failed for extracted file: " + t.name;
                    return false;
                }
                t.written += static_cast<uint32_t>(hi - lo);
            }
        }
        folderOffset = blockEnd;
        return true;
    };

    auto processCabinetBlocks = [&](std::ifstream& curIfs, uint16_t numBlocks, bool isContinuation) -> bool {
        for (uint16_t bi = 0; bi < numBlocks; ++bi) {
            uint8_t dbuf[8];
            curIfs.read(reinterpret_cast<char*>(dbuf), 8);
            if (curIfs.gcount() != 8) {
                outError = "Truncated CFDATA header in cabinet.";
                return false;
            }
            const uint16_t cbData = ReadU16LE(dbuf + 4);
            const uint16_t cbUncomp = ReadU16LE(dbuf + 6);

            std::vector<uint8_t> raw(cbData);
            if (cbData > 0) {
                curIfs.read(reinterpret_cast<char*>(raw.data()), cbData);
                if (static_cast<std::size_t>(curIfs.gcount()) != cbData) {
                    outError = "Truncated CFDATA payload in cabinet.";
                    return false;
                }
            }

            if (cbUncomp == 0) {
                // Split block spanning into next cabinet.
                carryComp.insert(carryComp.end(), raw.begin(), raw.end());
                continue;
            }

            const uint8_t* compPtr = raw.data();
            std::size_t compLen = raw.size();
            if (!carryComp.empty() && isContinuation && bi == 0) {
                carryComp.insert(carryComp.end(), raw.begin(), raw.end());
                compPtr = carryComp.data();
                compLen = carryComp.size();
            } else if (!carryComp.empty()) {
                carryComp.insert(carryComp.end(), raw.begin(), raw.end());
                compPtr = carryComp.data();
                compLen = carryComp.size();
            }

            std::vector<uint8_t> uncomp;
            if (!mszip.DecompressBlock(compPtr, compLen, cbUncomp, uncomp, outError)) {
                return false;
            }
            carryComp.clear();

            if (!feedUncompressed(uncomp)) {
                return false;
            }

            ++progressStep;
            if (progress && (progressStep % 250 == 0 || progressStep == progressTotal)) {
                progress(progressStep, progressTotal, "Extracting ISO cabinet: " + firstCab.source.fileName);
            }
        }
        return true;
    };

    if (!processCabinetBlocks(ifs, folder.cCFData, false)) {
        return false;
    }

    if (!carryComp.empty() && nextCab != nullptr && !nextCab->folders.empty()) {
        std::ifstream nextIfs(nextCab->source.isoPath, std::ios::binary);
        if (!nextIfs.is_open()) {
            outError = "Failed to open continuation ISO: " + nextCab->source.isoPath.string();
            return false;
        }
        const CabFolder& contFolder = nextCab->folders[0];
        nextIfs.seekg(static_cast<std::streamoff>(nextCab->source.byteOffset + contFolder.coffCabStart), std::ios::beg);
        if (!processCabinetBlocks(nextIfs, contFolder.cCFData, true)) {
            return false;
        }
    }

    if (!carryComp.empty()) {
        outError = "Cabinet folder ended with incomplete split CFDATA block in " + firstCab.source.fileName;
        return false;
    }

    for (const auto& t : targets) {
        if (t.written != t.size) {
            outError = "Incomplete extraction for '" + t.name + "': wrote " +
                       std::to_string(t.written) + " of " + std::to_string(t.size) + " bytes.";
            return false;
        }
    }

    return true;
}

} // namespace

bool IsoCabExtractor::ListRootFiles(
    const std::filesystem::path& isoPath,
    std::vector<IsoFileRange>& outFiles,
    std::string& outError) {
    outFiles.clear();

    std::ifstream ifs(isoPath, std::ios::binary);
    if (!ifs.is_open()) {
        outError = "Failed to open ISO file: " + isoPath.string();
        return false;
    }

    ifs.seekg(16LL * 2048LL, std::ios::beg);
    uint8_t pvd[2048];
    ifs.read(reinterpret_cast<char*>(pvd), 2048);
    if (ifs.gcount() != 2048 || std::memcmp(pvd + 1, "CD001", 5) != 0) {
        outError = "Invalid ISO9660 Primary Volume Descriptor in: " + isoPath.string();
        return false;
    }

    const uint8_t* rootRec = pvd + 156;
    const uint32_t rootLba = ReadU32LE(rootRec + 2);
    const uint32_t rootSize = ReadU32LE(rootRec + 10);

    ifs.seekg(static_cast<std::streamoff>(static_cast<uint64_t>(rootLba) * 2048ULL), std::ios::beg);
    std::vector<uint8_t> dirData(rootSize);
    ifs.read(reinterpret_cast<char*>(dirData.data()), static_cast<std::streamsize>(dirData.size()));
    if (static_cast<std::size_t>(ifs.gcount()) != dirData.size()) {
        outError = "Failed reading ISO9660 root directory in: " + isoPath.string();
        return false;
    }

    std::size_t pos = 0;
    while (pos < dirData.size()) {
        const uint8_t rlen = dirData[pos];
        if (rlen == 0) {
            pos = ((pos / 2048) + 1) * 2048;
            continue;
        }
        if (pos + rlen > dirData.size() || rlen < 34) break;

        const uint32_t lba = ReadU32LE(dirData.data() + pos + 2);
        const uint32_t size = ReadU32LE(dirData.data() + pos + 10);
        const uint8_t flags = dirData[pos + 25];
        const uint8_t nameLen = dirData[pos + 32];
        if (nameLen > 0 && !(flags & 0x02u)) {
            std::string name(reinterpret_cast<const char*>(dirData.data() + pos + 33), nameLen);
            name = StripIsoVersion(name);
            outFiles.push_back(IsoFileRange{
                isoPath,
                name,
                static_cast<uint64_t>(lba) * 2048ULL,
                size
            });
        }
        pos += rlen;
    }

    return true;
}

bool IsoCabExtractor::FindRootFile(
    const std::filesystem::path& isoPath,
    const std::string& fileName,
    IsoFileRange& outRange,
    std::string& outError) {
    std::vector<IsoFileRange> files;
    if (!ListRootFiles(isoPath, files, outError)) return false;

    const std::string want = ToLower(fileName);
    for (const auto& f : files) {
        if (ToLower(f.fileName) == want) {
            outRange = f;
            return true;
        }
    }
    outError = "File '" + fileName + "' not found in ISO root: " + isoPath.string();
    return false;
}

bool IsoCabExtractor::ExtractUsa3DiscCabinets(
    const std::filesystem::path& iso1Path,
    const std::filesystem::path& iso2Path,
    const std::filesystem::path& iso3Path,
    const std::filesystem::path& outDir,
    std::vector<std::filesystem::path>& outExtractedFiles,
    std::string& outError,
    const ExtractProgressFn& progress) {
    outExtractedFiles.clear();

    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);
    if (ec) {
        outError = "Failed to create staging directory: " + ec.message();
        return false;
    }

    struct CabSpec {
        std::filesystem::path iso;
        std::string name;
    };
    const CabSpec specs[] = {
        {iso1Path, "DATA1.CAB"},
        {iso2Path, "DATA11.CAB"},
        {iso2Path, "DATA2.CAB"},
        {iso3Path, "DATA21.CAB"},
        {iso3Path, "DATA3.CAB"}
    };

    std::map<std::string, CabHeader> cabs;
    std::size_t totalBlocks = 0;
    for (const auto& s : specs) {
        IsoFileRange range;
        if (!FindRootFile(s.iso, s.name, range, outError)) return false;
        CabHeader hdr;
        if (!ParseCabHeader(range, hdr, outError)) return false;
        for (const auto& f : hdr.folders) totalBlocks += f.cCFData;
        cabs[ToLower(s.name)] = std::move(hdr);
    }

    struct CabPair {
        const char* primary;
        const char* continuation; // nullptr if none
    };
    const CabPair groups[] = {
        {"data1.cab", "data11.cab"},
        {"data2.cab", "data21.cab"},
        {"data3.cab", nullptr}
    };

    std::size_t progressStep = 0;
    for (const auto& g : groups) {
        const CabHeader& primary = cabs.at(g.primary);
        const CabHeader* cont = g.continuation ? &cabs.at(g.continuation) : nullptr;

        for (uint16_t fi = 0; fi < primary.cFolders; ++fi) {
            const bool isContinuedFolder = (fi + 1 == primary.cFolders) && (cont != nullptr);
            std::vector<OutputTarget> targets;

            for (const auto& cf : primary.files) {
                const bool matches = (cf.iFolder == fi) || (isContinuedFolder && cf.iFolder == 0xFFFEu);
                if (!matches) continue;

                OutputTarget t;
                t.name = cf.name;
                t.startOffset = cf.uoffFolderStart;
                t.size = cf.cbFile;
                t.path = outDir / cf.name;
                t.stream = std::make_unique<std::ofstream>(t.path, std::ios::binary | std::ios::trunc);
                if (!t.stream->is_open()) {
                    outError = "Failed creating output file: " + t.path.string();
                    return false;
                }
                targets.push_back(std::move(t));
            }

            if (targets.empty()) continue;

            if (!StreamFolderToTargets(
                    primary,
                    fi,
                    isContinuedFolder ? cont : nullptr,
                    targets,
                    outError,
                    progress,
                    progressStep,
                    totalBlocks)) {
                return false;
            }

            for (auto& t : targets) {
                t.stream->close();
                outExtractedFiles.push_back(t.path);
            }
        }
    }

    if (progress) {
        progress(totalBlocks, totalBlocks, "Finished extracting 3-disc ISO cabinets.");
    }
    return true;
}

} // namespace opennexus
