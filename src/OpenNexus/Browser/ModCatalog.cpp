#include "Browser/ModCatalog.hpp"

#include "Core/Sha256.hpp"
#include "Modkit/ModValidator.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>

namespace opennexus {

namespace {

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

} // namespace

bool ModCatalog::ParseCuratedCatalogJson(const std::string& jsonText, ModCatalog& out, std::string& outError) {
    out = {};
    try {
        auto j = nlohmann::json::parse(jsonText);
        if (!j.is_object() || !j.contains("mods") || !j["mods"].is_array()) {
            outError = "Catalog JSON missing 'mods' array.";
            return false;
        }
        out.catalogName = j.value("catalog_name", "OpenNexus Catalog");
        out.verifiedFeed = j.value("verified_feed", false);
        for (const auto& m : j["mods"]) {
            if (!m.is_object() || !m.contains("id") || !m.contains("download_url")) continue;
            CatalogModEntry e;
            e.id = m["id"].get<std::string>();
            e.name = m.value("name", e.id);
            e.version = m.value("version", "1.0.0");
            e.author = m.value("author", "Unknown");
            e.verified = m.value("verified", out.verifiedFeed);
            e.unverifiedCommunity = !e.verified;
            e.sourceFeed = out.catalogName;
            e.summary = m.value("summary", "");
            e.description = m.value("description", "");
            e.category = m.value("category", "other");
            if (m.contains("tags") && m["tags"].is_array()) {
                for (const auto& t : m["tags"]) if (t.is_string()) e.tags.push_back(t.get<std::string>());
            }
            e.iconUrl = m.value("icon", "");
            e.bannerUrl = m.value("banner", "");
            if (m.contains("screenshots") && m["screenshots"].is_array()) {
                for (const auto& s : m["screenshots"]) if (s.is_string()) e.screenshotUrls.push_back(s.get<std::string>());
            }
            e.changelog = m.value("changelog", "");
            e.engineApi = m.value("engine_api", "1.x");
            e.downloadUrl = m["download_url"].get<std::string>();
            e.sha256 = ToLower(m.value("sha256", ""));
            e.sizeBytes = m.value("size_bytes", uint64_t{0});
            if (m.contains("dependencies") && m["dependencies"].is_array()) {
                for (const auto& d : m["dependencies"]) {
                    if (d.is_object() && d.contains("id")) {
                        e.dependencies.push_back({d["id"].get<std::string>(), d.value("version", "*"), d.value("optional", false)});
                    }
                }
            }
            e.aiAssisted = m.value("ai_assisted", false);
            e.aiDisclosure = m.value("ai_disclosure", "");
            out.entries.push_back(std::move(e));
        }
        return true;
    } catch (const std::exception& e) {
        outError = std::string("Invalid catalog JSON: ") + e.what();
        return false;
    }
}

bool ModCatalog::ParseGameBananaJson(const std::string& jsonText, ModCatalog& out, std::string& outError) {
    out = {};
    out.catalogName = "GameBanana (Unverified Community)";
    out.verifiedFeed = false;
    try {
        auto j = nlohmann::json::parse(jsonText);
        const nlohmann::json* records = nullptr;
        if (j.is_object() && j.contains("_aRecords") && j["_aRecords"].is_array()) {
            records = &j["_aRecords"];
        } else if (j.is_array()) {
            records = &j;
        }
        if (!records) {
            outError = "Unrecognized GameBanana API response.";
            return false;
        }
        for (const auto& r : *records) {
            if (!r.is_object()) continue;
            CatalogModEntry e;
            e.id = "gb." + std::to_string(r.value("_idRow", 0));
            e.name = r.value("_sName", e.id);
            e.version = r.value("_sVersion", "1.0.0");
            if (r.contains("_aSubmitter") && r["_aSubmitter"].is_object()) {
                e.author = r["_aSubmitter"].value("_sName", "Community");
            } else {
                e.author = "Community";
            }
            e.verified = false;
            e.unverifiedCommunity = true;
            e.sourceFeed = out.catalogName;
            e.summary = r.value("_sText", "");
            e.downloadUrl = r.value("_sProfileUrl", "");
            out.entries.push_back(std::move(e));
        }
        return true;
    } catch (const std::exception& e) {
        outError = std::string("Invalid GameBanana JSON: ") + e.what();
        return false;
    }
}

std::vector<std::size_t> ModCatalog::FilterIndices(
    AiFilterMode aiFilter,
    const std::string& searchQuery,
    const std::string& category) const {
    const std::string q = ToLower(searchQuery);
    const std::string cat = ToLower(category);
    std::vector<std::size_t> out;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        if (aiFilter == AiFilterMode::HideAiAssisted && e.aiAssisted) continue;
        if (aiFilter == AiFilterMode::AiAssistedOnly && !e.aiAssisted) continue;
        if (!cat.empty() && cat != "all" && ToLower(e.category) != cat) continue;
        if (!q.empty()) {
            const std::string hay = ToLower(e.id + " " + e.name + " " + e.author + " " + e.summary);
            if (hay.find(q) == std::string::npos) continue;
        }
        out.push_back(i);
    }
    return out;
}

std::vector<std::string> ModCatalog::ResolveInstallPlan(
    const std::string& modId,
    const std::vector<std::string>& alreadyInstalledIds) const {
    std::set<std::string> installed(alreadyInstalledIds.begin(), alreadyInstalledIds.end());
    std::set<std::string> visited;
    std::vector<std::string> plan;

    std::function<void(const std::string&)> dfs = [&](const std::string& id) {
        if (installed.count(id) || visited.count(id)) return;
        visited.insert(id);
        for (const auto& e : entries) {
            if (e.id == id) {
                for (const auto& d : e.dependencies) {
                    if (!d.optional) dfs(d.id);
                }
                plan.push_back(id);
                return;
            }
        }
    };
    dfs(modId);
    return plan;
}

bool ModCatalog::SaveCatalogCache(const std::filesystem::path& cacheDir, const std::string& feedSlug, const std::string& rawJson) {
    std::error_code ec;
    std::filesystem::create_directories(cacheDir, ec);
    std::ofstream ofs(cacheDir / (feedSlug + ".json"), std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << rawJson;
    return true;
}

bool ModCatalog::LoadCatalogCache(const std::filesystem::path& cacheDir, const std::string& feedSlug, std::string& outRawJson) {
    std::ifstream ifs(cacheDir / (feedSlug + ".json"), std::ios::binary);
    if (!ifs.is_open()) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    outRawJson = oss.str();
    return true;
}

CatalogInstallResult ModCatalog::InstallEntry(
    const CatalogModEntry& entry,
    const std::filesystem::path& modsDir,
    const std::filesystem::path& modkitDir,
    bool isMobileMeteredConnection,
    bool allowLargeDownload,
    const HttpTransportFn& mockOverride) {
    CatalogInstallResult res;
    if (isMobileMeteredConnection && !allowLargeDownload && entry.sizeBytes > kMobileLargeDownloadBytes) {
        res.largeDownloadWarning = true;
        res.error = "Download exceeds 50 MB on mobile connection; confirmation required.";
        return res;
    }

    std::error_code ec;
    std::filesystem::create_directories(modsDir, ec);
    const auto tempPath = modsDir / (entry.id + ".download.tmp");
    if (!HttpClient::DownloadToFile(entry.downloadUrl, tempPath, res.error, mockOverride)) {
        return res;
    }

    // 1. Verify SHA-256 for curated/pinned downloads.
    if (!entry.sha256.empty()) {
        std::ifstream ifs(tempPath, std::ios::binary | std::ios::ate);
        auto sz = ifs.tellg();
        std::vector<uint8_t> bytes(sz > 0 ? static_cast<std::size_t>(sz) : 0);
        ifs.seekg(0, std::ios::beg);
        if (!bytes.empty()) ifs.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        ifs.close();
        const std::string actual = ToLower(Sha256::HashBuffer(bytes.data(), bytes.size()));
        if (actual != ToLower(entry.sha256)) {
            std::filesystem::remove(tempPath, ec);
            res.error = "SHA-256 mismatch (expected " + entry.sha256 + ", got " + actual + ").";
            return res;
        }
    }

    // 2. Run local opennexus-check validation BEFORE enabling in mods/.
    auto report = ModValidator::Validate(tempPath, modkitDir, true);
    if (!report.ok) {
        std::filesystem::remove(tempPath, ec);
        res.error = "opennexus-check rejected download: " +
                    (report.errors.empty() ? "validation error" : report.errors[0].message);
        return res;
    }

    const auto finalPath = modsDir / (entry.id + ".onx");
    std::filesystem::rename(tempPath, finalPath, ec);
    if (ec) {
        std::filesystem::copy_file(tempPath, finalPath, std::filesystem::copy_options::overwrite_existing, ec);
        std::filesystem::remove(tempPath, ec);
    }
    res.installedPath = finalPath;
    res.ok = true;
    return res;
}

} // namespace opennexus
