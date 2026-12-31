#include "Mod/ModPackager.hpp"

#include "Core/SemVer.hpp"
#include "Modkit/ModValidator.hpp"

#include <miniz.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>
#include <vector>

namespace opennexus {

bool ModPackager::PackageFolderToOnx(
    const std::filesystem::path& modFolder,
    const std::filesystem::path& outOnxPath,
    std::string& outError) {
    std::error_code ec;
    if (!std::filesystem::exists(modFolder / "mod.json", ec)) {
        outError = "Mod folder does not contain root mod.json: " + modFolder.string();
        return false;
    }
    std::filesystem::create_directories(outOnxPath.parent_path(), ec);

    mz_zip_archive zip{};
    const std::string outStr = outOnxPath.string();
    if (!mz_zip_writer_init_file(&zip, outStr.c_str(), 0)) {
        outError = "Failed to create .onx archive: " + outStr;
        return false;
    }

    for (std::filesystem::recursive_directory_iterator it(modFolder, ec), end; it != end; it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file(ec)) continue;
        const auto rel = std::filesystem::relative(it->path(), modFolder, ec);
        std::string relStr = rel.generic_string();
        if (relStr.empty() || relStr[0] == '.' || relStr.find("/.") != std::string::npos) continue;

        std::ifstream ifs(it->path(), std::ios::binary | std::ios::ate);
        if (!ifs.is_open()) continue;
        const auto sz = ifs.tellg();
        std::vector<char> buf(sz > 0 ? static_cast<std::size_t>(sz) : 0);
        ifs.seekg(0, std::ios::beg);
        if (!buf.empty()) ifs.read(buf.data(), static_cast<std::streamsize>(buf.size()));

        if (!mz_zip_writer_add_mem(&zip, relStr.c_str(), buf.data(), buf.size(), MZ_DEFAULT_LEVEL)) {
            mz_zip_writer_end(&zip);
            outError = "Failed adding entry to .onx: " + relStr;
            return false;
        }
    }

    bool ok = mz_zip_writer_finalize_archive(&zip);
    mz_zip_writer_end(&zip);
    if (!ok) {
        outError = "Failed finalizing .onx archive.";
        return false;
    }
    return true;
}

bool ModPackager::InstallPackageFile(
    const std::filesystem::path& archivePath,
    const std::filesystem::path& modsDir,
    const std::filesystem::path& modkitDir,
    std::filesystem::path& outInstalledPath,
    std::string& outError) {
    auto report = ModValidator::Validate(archivePath, modkitDir, true);
    if (!report.ok) {
        outError = "Validation failed (" + std::to_string(report.errors.size()) + " errors): " +
                   (report.errors.empty() ? "unknown" : report.errors[0].message);
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(modsDir, ec);
    const std::string ext = archivePath.extension().string();
    std::string destName = report.modId.empty() ? archivePath.filename().string() : (report.modId + (ext.empty() ? ".onx" : ext));
    outInstalledPath = modsDir / destName;
    std::filesystem::copy_file(archivePath, outInstalledPath, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        outError = "Failed copying mod into mods/: " + ec.message();
        return false;
    }
    return true;
}

bool ModPackager::ParseUpdateInfo(
    const std::string& jsonText,
    const std::string& currentVersion,
    ModUpdateInfo& outInfo,
    std::string& outError) {
    outInfo = {};
    try {
        auto j = nlohmann::json::parse(jsonText);
        if (!j.is_object()) {
            outError = "Update response must be a JSON object.";
            return false;
        }
        std::string tag = j.value("tag_name", j.value("version", ""));
        if (!tag.empty() && (tag[0] == 'v' || tag[0] == 'V')) tag.erase(tag.begin());
        outInfo.latestVersion = tag;
        outInfo.releaseUrl = j.value("html_url", "");
        outInfo.changelog = j.value("body", j.value("changelog", ""));
        outInfo.downloadUrl = j.value("download_url", "");
        if (outInfo.downloadUrl.empty() && j.contains("assets") && j["assets"].is_array()) {
            for (const auto& a : j["assets"]) {
                if (!a.is_object()) continue;
                std::string url = a.value("browser_download_url", "");
                if (url.find(".onx") != std::string::npos || url.find(".zip") != std::string::npos) {
                    outInfo.downloadUrl = url;
                    break;
                }
            }
        }
        SemVer cur{}, latest{};
        if (SemVer::Parse(currentVersion, cur) && SemVer::Parse(tag, latest)) {
            outInfo.updateAvailable = SemVer::Compare(latest, cur) > 0;
        }
        return true;
    } catch (const std::exception& e) {
        outError = std::string("Invalid update JSON: ") + e.what();
        return false;
    }
}

} // namespace opennexus
