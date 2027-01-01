#include "OnxFileManager.hpp"
#include "Compat/RwCompat/rwcore.h"
#include "System/Common/File/Filename.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <unordered_map>
#include <vector>

namespace {
opennexus::VirtualFileSystem* g_vfs = nullptr;
std::filesystem::path g_baseDir;
std::unordered_map<std::string, std::filesystem::path> g_lowerIndex;
std::unordered_map<std::string, std::filesystem::path> g_prefix15Index;
std::vector<std::filesystem::path> g_commonIdTable;
std::vector<std::filesystem::path> g_langIdTable;

std::string NormalizeRel(std::string s) {
    std::replace(s.begin(), s.end(), '\\', '/');
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

void LoadManifestIdTables() {
    g_commonIdTable.clear();
    g_langIdTable.clear();
    const auto manifestPath = g_baseDir / "manifest.json";
    std::ifstream ifs(manifestPath);
    if (!ifs.is_open()) return;
    const auto j = nlohmann::json::parse(ifs, nullptr, false);
    if (!j.is_object() || !j.contains("files") || !j["files"].is_array()) return;

    for (const auto& item : j["files"]) {
        if (!item.is_object() || !item.contains("path") || !item["path"].is_string()) continue;
        std::string p = item["path"].get<std::string>();
        std::string lower = NormalizeRel(p);
        const auto full = g_baseDir / p;
        if (lower.rfind("afs/common/", 0) == 0) {
            g_commonIdTable.push_back(full);
        } else if (lower.rfind("afs/en/", 0) == 0) {
            g_langIdTable.push_back(full);
        }
    }
}
} // namespace

COnxFileManager::COnxFileManager(const std::filesystem::path& rootDir, bool safeMode)
    : m_rootDir(rootDir), m_safeMode(safeMode) {}

COnxFileManager::~COnxFileManager(void) {
    Stop();
}

bool COnxFileManager::Start(void) {
    g_baseDir = m_rootDir / "base";
    g_vfs = new opennexus::VirtualFileSystem();
    if (std::filesystem::exists(g_baseDir)) {
        std::string vfsErr;
        g_vfs->MountLooseFolder("base", g_baseDir, vfsErr);
        std::error_code ec;
        g_lowerIndex.clear();
        g_prefix15Index.clear();
        for (auto it = std::filesystem::recursive_directory_iterator(g_baseDir, ec);
             it != std::filesystem::recursive_directory_iterator(); ++it) {
            if (!it->is_regular_file()) continue;
            const std::string fn = NormalizeRel(it->path().filename().string());
            g_lowerIndex.emplace(fn, it->path());
            if (fn.size() >= 10) {
                g_prefix15Index.emplace(fn.substr(0, std::min<std::size_t>(fn.size(), 15)), it->path());
            }
        }
        LoadManifestIdTables();
    }
    OnxRwCompat_SetVfs(g_vfs);
    return CFileManager::Start();
}

void COnxFileManager::Stop(void) {
    CFileManager::Stop();
    OnxRwCompat_SetVfs(nullptr);
    delete g_vfs;
    g_vfs = nullptr;
    g_lowerIndex.clear();
    g_prefix15Index.clear();
    g_commonIdTable.clear();
    g_langIdTable.clear();
}

void COnxFileManager::Sync(void) {
    CFileManager::Sync();
}

void COnxFileManager::ResetData(void) {}

void COnxFileManager::Error(const char* pszDescription) {
    std::cerr << "[OpenNexus FileManager] " << (pszDescription ? pszDescription : "error") << "\n";
}

opennexus::VirtualFileSystem* COnxFileManager::Vfs(void) {
    return g_vfs;
}

std::filesystem::path COnxFileManager::BaseDir(void) {
    return g_baseDir;
}

std::filesystem::path COnxFileManager::ResolveById(int32 id) {
    if (id >= FILEID::COMMON_BEGIN && id < FILEID::COMMON_END) {
        const std::size_t idx = static_cast<std::size_t>(id - FILEID::COMMON_BEGIN);
        if (idx < g_commonIdTable.size() && std::filesystem::exists(g_commonIdTable[idx])) {
            return g_commonIdTable[idx];
        }
    } else if (id >= FILEID::LANGUAGE_BEGIN && id < FILEID::LANGUAGE_END) {
        const std::size_t idx = static_cast<std::size_t>(id - FILEID::LANGUAGE_BEGIN);
        if (idx < g_langIdTable.size() && std::filesystem::exists(g_langIdTable[idx])) {
            return g_langIdTable[idx];
        }
    }
    return {};
}

std::filesystem::path COnxFileManager::ResolvePath(const char* gamePath) {
    if (!gamePath || !gamePath[0]) return {};
    std::string rel = gamePath;
    std::replace(rel.begin(), rel.end(), '\\', '/');
    const auto exact = g_baseDir / rel;
    if (std::filesystem::exists(exact)) return exact;
    const auto afsExact = g_baseDir / "afs" / rel;
    if (std::filesystem::exists(afsExact)) return afsExact;
    const std::string fn = NormalizeRel(std::filesystem::path(rel).filename().string());
    if (auto it = g_lowerIndex.find(fn); it != g_lowerIndex.end()) {
        return it->second;
    }
    if (fn.size() >= 10) {
        const std::string p15 = fn.substr(0, std::min<std::size_t>(fn.size(), 15));
        if (auto it = g_prefix15Index.find(p15); it != g_prefix15Index.end()) {
            return it->second;
        }
    }
    // Try stem-only match (handles AFS files without extension such as "charselect")
    const std::string stem = NormalizeRel(std::filesystem::path(rel).stem().string());
    if (!stem.empty()) {
        if (auto it = g_lowerIndex.find(stem); it != g_lowerIndex.end()) {
            return it->second;
        }
    }
    return exact;
}
