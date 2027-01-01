#include "OnxFileManager.hpp"
#include "Compat/RwCompat/rwcore.h"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <unordered_map>

namespace {
opennexus::VirtualFileSystem* g_vfs = nullptr;
std::filesystem::path g_baseDir;
std::unordered_map<std::string, std::filesystem::path> g_lowerIndex;

std::string NormalizeRel(std::string s) {
    std::replace(s.begin(), s.end(), '\\', '/');
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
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
        for (auto it = std::filesystem::recursive_directory_iterator(g_baseDir, ec);
             it != std::filesystem::recursive_directory_iterator(); ++it) {
            if (!it->is_regular_file()) continue;
            const std::string fn = NormalizeRel(it->path().filename().string());
            g_lowerIndex.emplace(fn, it->path());
        }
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
    return exact;
}
