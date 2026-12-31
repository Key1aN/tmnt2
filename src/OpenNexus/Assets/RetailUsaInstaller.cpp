#include "Assets/RetailUsaInstaller.hpp"

#include "Assets/IsoCabExtractor.hpp"
#include "Core/Sha256.hpp"
#include "Modkit/ModkitExporter.hpp"

#include <miniz.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace opennexus {

namespace {

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool IsAudioBankFile(const std::string& lowerName) {
    if (lowerName == "wavedata.bin" || lowerName == "sedata.bin" || lowerName == "trsedata.bin") {
        return true;
    }
    if (lowerName.rfind("strbgm", 0) == 0 && lowerName.size() > 4 &&
        lowerName.substr(lowerName.size() - 4) == ".vas") {
        return true;
    }
    if (lowerName.rfind("voice", 0) == 0 && lowerName.size() > 4 &&
        lowerName.substr(lowerName.size() - 4) == ".bin") {
        return true;
    }
    return false;
}

bool FindFileCaseInsensitive(
    const std::filesystem::path& folder,
    const std::string& name,
    std::filesystem::path& outPath) {
    const std::string want = ToLower(name);
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        if (ToLower(entry.path().filename().string()) == want) {
            outPath = entry.path();
            return true;
        }
    }
    return false;
}

bool BuildFromRetailFolder(
    const std::filesystem::path& retailFolder,
    const std::string& sourceKind,
    const std::filesystem::path& baseDir,
    const std::filesystem::path& modkitDir,
    const std::filesystem::path& schemasSourceDir,
    InstallResult& outRes,
    const ExtractProgressFn& progress) {
    outRes.sourceKind = sourceKind;

    std::filesystem::path tmntDat;
    std::filesystem::path tmnteDat;
    if (!FindFileCaseInsensitive(retailFolder, "TMNT.DAT", tmntDat)) {
        outRes.error = "Required retail file 'TMNT.DAT' not found in: " + retailFolder.string();
        return false;
    }
    if (!FindFileCaseInsensitive(retailFolder, "TMNTE.DAT", tmnteDat)) {
        outRes.error = "Required retail file 'TMNTE.DAT' not found in: " + retailFolder.string();
        return false;
    }

    if (progress) progress(0, 1, "Verifying TMNT.DAT SHA-256...");
    std::string shaErr;
    if (!Sha256::HashFile(tmntDat, outRes.tmntDatSha256, shaErr)) {
        outRes.error = shaErr;
        return false;
    }
    if (outRes.tmntDatSha256 != RetailUsaInstaller::kCanonicalTmntDatSha256) {
        outRes.error = "TMNT.DAT SHA-256 mismatch! Got " + outRes.tmntDatSha256 +
                       ", expected canonical USA retail hash " + RetailUsaInstaller::kCanonicalTmntDatSha256;
        return false;
    }

    std::error_code ec;
    const auto afsCommonDir = baseDir / "afs" / "common";
    const auto afsEnDir = baseDir / "afs" / "en";
    const auto moviesDir = baseDir / "movies";
    const auto audioDir = baseDir / "audio_banks";
    std::filesystem::create_directories(afsCommonDir, ec);
    std::filesystem::create_directories(afsEnDir, ec);
    std::filesystem::create_directories(moviesDir, ec);
    std::filesystem::create_directories(audioDir, ec);

    nlohmann::ordered_json manifestFiles = nlohmann::ordered_json::array();
    auto recordFile = [&](const std::filesystem::path& fullPath, uint64_t size, const std::string& sha) {
        auto rel = std::filesystem::relative(fullPath, baseDir, ec);
        manifestFiles.push_back({
            {"path", rel.generic_string()},
            {"size", size},
            {"sha256", sha}
        });
    };

    // 1. Extract TMNT.DAT
    std::vector<ExtractedFileInfo> extracted;
    if (!AfsExtractor::Extract(tmntDat, afsCommonDir, extracted, outRes.error, progress)) {
        return false;
    }
    for (const auto& f : extracted) recordFile(f.outputPath, f.size, f.sha256);

    // 2. Extract TMNTE.DAT
    extracted.clear();
    if (!AfsExtractor::Extract(tmnteDat, afsEnDir, extracted, outRes.error, progress)) {
        return false;
    }
    for (const auto& f : extracted) recordFile(f.outputPath, f.size, f.sha256);

    // 3. Extract cutscene AFS archives TMNT2V00..05.DAT
    for (int i = 0; i <= 5; ++i) {
        std::string vname = "TMNT2V0" + std::to_string(i) + ".DAT";
        std::filesystem::path vpath;
        if (!FindFileCaseInsensitive(retailFolder, vname, vpath)) continue;
        extracted.clear();
        if (!AfsExtractor::Extract(vpath, moviesDir, extracted, outRes.error, progress)) {
            return false;
        }
        for (const auto& f : extracted) recordFile(f.outputPath, f.size, f.sha256);
    }

    // 4. Copy & index audio banks (ready for Phase 2 CRIware removal)
    for (const auto& entry : std::filesystem::directory_iterator(retailFolder, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::string fname = entry.path().filename().string();
        if (!IsAudioBankFile(ToLower(fname))) continue;
        const auto dst = audioDir / fname;
        if (progress) progress(1, 1, "Indexing audio bank: " + fname);
        std::filesystem::copy_file(entry.path(), dst, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            outRes.error = "Failed copying audio bank '" + fname + "': " + ec.message();
            return false;
        }
        std::string bankSha;
        if (!Sha256::HashFile(dst, bankSha, outRes.error)) return false;
        recordFile(dst, std::filesystem::file_size(dst, ec), bankSha);
    }

    // 5. Write base/manifest.json
    nlohmann::ordered_json manifest;
    manifest["schema_version"] = 1;
    manifest["source_kind"] = sourceKind;
    manifest["region"] = "USA";
    manifest["tmnt_dat_sha256"] = outRes.tmntDatSha256;
    manifest["files"] = manifestFiles;

    std::ofstream mfs(baseDir / "manifest.json", std::ios::binary | std::ios::trunc);
    if (!mfs.is_open()) {
        outRes.error = "Failed writing base/manifest.json";
        return false;
    }
    mfs << manifest.dump(2) << "\n";
    mfs.close();

    outRes.manifestFileCount = manifestFiles.size();

    // 6. Export Phase 1 modkit/ schemas & local catalogs
    auto mkRes = ModkitExporter::Export(baseDir, modkitDir, schemasSourceDir);
    if (!mkRes.ok) {
        outRes.error = "Base extracted, but modkit export failed: " + mkRes.error;
        return false;
    }

    outRes.ok = true;
    return true;
}

} // namespace

InstallResult RetailUsaInstaller::InstallFromFolder(
    const std::filesystem::path& usaFolder,
    const std::filesystem::path& baseDir,
    const std::filesystem::path& modkitDir,
    const std::filesystem::path& schemasSourceDir,
    const ExtractProgressFn& progress) {
    InstallResult res;
    BuildFromRetailFolder(usaFolder, "retail_pc_usa_folder", baseDir, modkitDir, schemasSourceDir, res, progress);
    return res;
}

InstallResult RetailUsaInstaller::InstallFromIsos(
    const std::filesystem::path& iso1Path,
    const std::filesystem::path& iso2Path,
    const std::filesystem::path& iso3Path,
    const std::filesystem::path& baseDir,
    const std::filesystem::path& modkitDir,
    const std::filesystem::path& schemasSourceDir,
    const ExtractProgressFn& progress) {
    InstallResult res;
    std::error_code ec;
    const auto stagingDir = baseDir / ".staging";
    std::filesystem::remove_all(stagingDir, ec);
    std::filesystem::create_directories(stagingDir, ec);

    std::vector<std::filesystem::path> cabFiles;
    if (!IsoCabExtractor::ExtractUsa3DiscCabinets(iso1Path, iso2Path, iso3Path, stagingDir, cabFiles, res.error, progress)) {
        std::filesystem::remove_all(stagingDir, ec);
        return res;
    }

    BuildFromRetailFolder(stagingDir, "retail_pc_usa_isos", baseDir, modkitDir, schemasSourceDir, res, progress);
    std::filesystem::remove_all(stagingDir, ec);
    return res;
}

InstallResult RetailUsaInstaller::InstallFromZip(
    const std::filesystem::path& zipPath,
    const std::filesystem::path& baseDir,
    const std::filesystem::path& modkitDir,
    const std::filesystem::path& schemasSourceDir,
    const ExtractProgressFn& progress) {
    InstallResult res;
    std::error_code ec;
    const auto stagingDir = baseDir / ".staging";
    std::filesystem::remove_all(stagingDir, ec);
    std::filesystem::create_directories(stagingDir, ec);

    mz_zip_archive zip{};
    const std::string zipStr = zipPath.string();
    if (!mz_zip_reader_init_file(&zip, zipStr.c_str(), 0)) {
        res.error = "Failed to open PC ZIP archive: " + zipStr;
        std::filesystem::remove_all(stagingDir, ec);
        return res;
    }

    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    for (mz_uint i = 0; i < count; ++i) {
        if (mz_zip_reader_is_file_a_directory(&zip, i)) continue;
        mz_zip_archive_file_stat st{};
        if (!mz_zip_reader_file_stat(&zip, i, &st)) continue;

        const std::filesystem::path entryPath(st.m_filename);
        const std::string fname = entryPath.filename().string();
        if (fname.empty()) continue;

        if (progress) progress(i + 1, count, "Unpacking ZIP: " + fname);
        const auto dst = stagingDir / fname;
        if (!mz_zip_reader_extract_to_file(&zip, i, dst.string().c_str(), 0)) {
            mz_zip_reader_end(&zip);
            res.error = "Failed extracting '" + fname + "' from ZIP archive.";
            std::filesystem::remove_all(stagingDir, ec);
            return res;
        }
    }
    mz_zip_reader_end(&zip);

    BuildFromRetailFolder(stagingDir, "retail_pc_usa_zip", baseDir, modkitDir, schemasSourceDir, res, progress);
    std::filesystem::remove_all(stagingDir, ec);
    return res;
}

VerifyResult RetailUsaInstaller::VerifyBase(const std::filesystem::path& baseDir) {
    VerifyResult res;
    const auto manifestPath = baseDir / "manifest.json";
    std::ifstream ifs(manifestPath, std::ios::binary);
    if (!ifs.is_open()) {
        res.error = "Missing base/manifest.json";
        return res;
    }

    nlohmann::json j;
    try {
        ifs >> j;
    } catch (const std::exception& e) {
        res.error = std::string("Invalid base/manifest.json: ") + e.what();
        return res;
    }

    if (!j.contains("files") || !j["files"].is_array()) {
        res.error = "base/manifest.json missing 'files' array";
        return res;
    }

    std::error_code ec;
    for (const auto& f : j["files"]) {
        const std::string rel = f.value("path", "");
        const uint64_t expectedSize = f.value("size", uint64_t{0});
        const std::string expectedSha = f.value("sha256", "");
        const auto fullPath = baseDir / std::filesystem::path(rel);
        ++res.filesChecked;

        if (!std::filesystem::exists(fullPath, ec)) {
            res.missingFiles.push_back(rel);
            continue;
        }
        if (std::filesystem::file_size(fullPath, ec) != expectedSize) {
            res.mismatchedFiles.push_back(rel);
            continue;
        }
        std::string actualSha;
        std::string shaErr;
        if (!Sha256::HashFile(fullPath, actualSha, shaErr) || actualSha != expectedSha) {
            res.mismatchedFiles.push_back(rel);
        }
    }

    res.ok = res.missingFiles.empty() && res.mismatchedFiles.empty();
    return res;
}

} // namespace opennexus
