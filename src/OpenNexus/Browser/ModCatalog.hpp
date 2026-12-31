#pragma once

#include "Browser/HttpClient.hpp"
#include "Mod/ModManifest.hpp"
#include "Mod/ModRegistry.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

struct CatalogModEntry {
    std::string id;
    std::string name;
    std::string version;
    std::string author;
    bool verified = false;
    bool unverifiedCommunity = false;
    std::string sourceFeed;
    std::string summary;
    std::string description;
    std::string category = "other";
    std::vector<std::string> tags;
    std::string iconUrl;
    std::string bannerUrl;
    std::vector<std::string> screenshotUrls;
    std::string changelog;
    std::string engineApi = "1.x";
    std::string downloadUrl;
    std::string sha256;
    uint64_t sizeBytes = 0;
    std::vector<ModDependency> dependencies;
    bool aiAssisted = false;
    std::string aiDisclosure;
};

struct CatalogInstallResult {
    bool ok = false;
    bool largeDownloadWarning = false;
    std::filesystem::path installedPath;
    std::string error;
};

class ModCatalog {
public:
    std::string catalogName;
    bool verifiedFeed = false;
    std::vector<CatalogModEntry> entries;

    static constexpr uint64_t kMobileLargeDownloadBytes = 50ull * 1024ull * 1024ull;

    static bool ParseCuratedCatalogJson(const std::string& jsonText, ModCatalog& out, std::string& outError);
    static bool ParseGameBananaJson(const std::string& jsonText, ModCatalog& out, std::string& outError);

    std::vector<std::size_t> FilterIndices(
        AiFilterMode aiFilter,
        const std::string& searchQuery = "",
        const std::string& category = "") const;

    // Ordered dependency install plan (dependencies first, target mod last).
    std::vector<std::string> ResolveInstallPlan(
        const std::string& modId,
        const std::vector<std::string>& alreadyInstalledIds) const;

    static bool SaveCatalogCache(const std::filesystem::path& cacheDir, const std::string& feedSlug, const std::string& rawJson);
    static bool LoadCatalogCache(const std::filesystem::path& cacheDir, const std::string& feedSlug, std::string& outRawJson);

    static CatalogInstallResult InstallEntry(
        const CatalogModEntry& entry,
        const std::filesystem::path& modsDir,
        const std::filesystem::path& modkitDir,
        bool isMobileMeteredConnection = false,
        bool allowLargeDownload = false,
        const HttpTransportFn& mockOverride = {});
};

} // namespace opennexus
