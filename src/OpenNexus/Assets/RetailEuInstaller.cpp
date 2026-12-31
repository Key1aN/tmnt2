#include "Assets/RetailEuInstaller.hpp"

#include "Core/SemVer.hpp"
#include "Core/Sha256.hpp"
#include "Modkit/ModkitExporter.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>

namespace opennexus {

namespace {

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::filesystem::path FindCaseInsensitive(const std::filesystem::path& dir, const std::string& name) {
    std::error_code ec;
    const std::string target = ToLower(name);
    for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
        if (!e.is_regular_file(ec)) continue;
        if (ToLower(e.path().filename().string()) == target) return e.path();
    }
    return {};
}

} // namespace

EuInstallResult RetailEuInstaller::InstallFromFolder(
    const std::filesystem::path& euFolder,
    const std::filesystem::path& baseDir,
    const std::filesystem::path& modkitDir,
    bool deleteSourceArchivesAfterVerify,
    const ExtractProgressFn& progress) {
    EuInstallResult res;
    std::error_code ec;
    if (!std::filesystem::exists(euFolder, ec)) {
        res.error = "EU PC folder does not exist: " + euFolder.string();
        return res;
    }

    const auto commonDat = FindCaseInsensitive(euFolder, "TMNT.DAT");
    if (commonDat.empty()) {
        res.error = "Missing TMNT.DAT in EU PC folder.";
        return res;
    }

    std::vector<std::filesystem::path> sourceArchivesToDelete;
    sourceArchivesToDelete.push_back(commonDat);

    std::filesystem::create_directories(baseDir / "afs" / "common", ec);
    std::vector<ExtractedFileInfo> extracted;
    if (!AfsExtractor::Extract(commonDat, baseDir / "afs" / "common", extracted, res.error, progress)) {
        return res;
    }

    // Multi-language EU DATs mapped to normalized lang folders.
    const std::pair<const char*, const char*> kLangs[] = {
        {"TMNTE.DAT", "en"},
        {"TMNTG.DAT", "de"},
        {"TMNTF.DAT", "fr"},
        {"TMNTS.DAT", "es"},
        {"TMNTI.DAT", "it"}
    };
    for (const auto& [datName, langCode] : kLangs) {
        auto langDat = FindCaseInsensitive(euFolder, datName);
        if (langDat.empty()) continue;
        std::vector<ExtractedFileInfo> langExtracted;
        std::string lerr;
        if (AfsExtractor::Extract(langDat, baseDir / "afs" / langCode, langExtracted, lerr, progress)) {
            res.languagesInstalled.push_back(langCode);
            sourceArchivesToDelete.push_back(langDat);
        }
    }

    // Build base/manifest.json matching RetailUsaInstaller::VerifyBase().
    nlohmann::ordered_json filesObj = nlohmann::ordered_json::object();
    std::size_t count = 0;
    for (std::filesystem::recursive_directory_iterator it(baseDir, ec), end; it != end; it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file(ec)) continue;
        const auto rel = std::filesystem::relative(it->path(), baseDir, ec).generic_string();
        if (rel == "manifest.json") continue;
        std::string hex, herr;
        if (Sha256::HashFile(it->path(), hex, herr)) {
            filesObj[rel] = {{"sha256", hex}, {"size", it->file_size(ec)}};
            ++count;
        }
    }
    res.manifestFileCount = count;

    std::ofstream ofs(baseDir / "manifest.json", std::ios::binary | std::ios::trunc);
    ofs << nlohmann::ordered_json{
        {"schema_version", 1},
        {"edition", "pc_eu"},
        {"engine_api", kEngineApiVersion},
        {"file_count", count},
        {"files", filesObj}
    }.dump(2) + "\n";
    ofs.close();

    if (!modkitDir.empty()) {
        ModkitExporter::Export(baseDir, modkitDir);
    }

    // Verify integrity BEFORE deleting any source archives (when explicitly requested).
    auto vr = RetailUsaInstaller::VerifyBase(baseDir);
    if (!vr.ok) {
        res.error = "Base verification failed after EU extraction.";
        return res;
    }

    if (deleteSourceArchivesAfterVerify) {
        for (const auto& p : sourceArchivesToDelete) {
            std::filesystem::remove(p, ec);
        }
        res.sourceArchivesDeleted = true;
    }

    res.ok = true;
    return res;
}

} // namespace opennexus
