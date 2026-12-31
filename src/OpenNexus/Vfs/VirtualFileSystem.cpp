#include "Vfs/VirtualFileSystem.hpp"

#include <miniz.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <unordered_map>

namespace opennexus {

struct VirtualFileSystem::Layer {
    std::string name;
    VfsLayerKind kind = VfsLayerKind::LooseFolder;
    std::filesystem::path rootPath;

    // For LooseFolder: normalized virtual path -> physical path
    std::unordered_map<std::string, std::filesystem::path> looseFiles;

    // For ZipBundle (.onx / .zip): normalized virtual path -> zip entry index
    mz_zip_archive zip{};
    bool zipOpen = false;
    std::unordered_map<std::string, mz_uint> zipEntries;

    ~Layer() {
        if (zipOpen) {
            mz_zip_reader_end(&zip);
            zipOpen = false;
        }
    }

    bool Contains(const std::string& normPath) const {
        if (kind == VfsLayerKind::LooseFolder) {
            return looseFiles.find(normPath) != looseFiles.end();
        }
        return zipEntries.find(normPath) != zipEntries.end();
    }

    bool Read(const std::string& normPath, std::vector<uint8_t>& outBytes, std::string& outError) const {
        if (kind == VfsLayerKind::LooseFolder) {
            auto it = looseFiles.find(normPath);
            if (it == looseFiles.end()) {
                outError = "Virtual file not found in layer '" + name + "': " + normPath;
                return false;
            }
            std::ifstream ifs(it->second, std::ios::binary | std::ios::ate);
            if (!ifs.is_open()) {
                outError = "Failed to open file: " + it->second.string();
                return false;
            }
            std::streamsize sz = ifs.tellg();
            ifs.seekg(0, std::ios::beg);
            outBytes.resize(static_cast<std::size_t>(sz > 0 ? sz : 0));
            if (sz > 0) {
                ifs.read(reinterpret_cast<char*>(outBytes.data()), sz);
            }
            return true;
        }

        auto it = zipEntries.find(normPath);
        if (it == zipEntries.end()) {
            outError = "Virtual file not found in archive layer '" + name + "': " + normPath;
            return false;
        }
        std::size_t outSize = 0;
        // const_cast required because miniz reader API takes non-const archive pointer.
        void* buf = mz_zip_reader_extract_to_heap(const_cast<mz_zip_archive*>(&zip), it->second, &outSize, 0);
        if (!buf) {
            outError = "Failed to extract entry '" + normPath + "' from archive '" + rootPath.string() + "'";
            return false;
        }
        outBytes.assign(static_cast<const uint8_t*>(buf), static_cast<const uint8_t*>(buf) + outSize);
        mz_free(buf);
        return true;
    }

    void CollectPaths(std::set<std::string>& out) const {
        if (kind == VfsLayerKind::LooseFolder) {
            for (const auto& [k, _] : looseFiles) out.insert(k);
        } else {
            for (const auto& [k, _] : zipEntries) out.insert(k);
        }
    }
};

VirtualFileSystem::VirtualFileSystem() = default;
VirtualFileSystem::~VirtualFileSystem() = default;

void VirtualFileSystem::Clear() {
    m_layers.clear();
}

std::string VirtualFileSystem::NormalizePath(const std::string& rawPath) {
    std::string s = rawPath;
    std::replace(s.begin(), s.end(), '\\', '/');
    while (s.rfind("./", 0) == 0) {
        s.erase(0, 2);
    }
    while (!s.empty() && s.front() == '/') {
        s.erase(s.begin());
    }
    std::string collapsed;
    collapsed.reserve(s.size());
    bool prevSlash = false;
    for (char ch : s) {
        if (ch == '/') {
            if (!prevSlash) collapsed.push_back('/');
            prevSlash = true;
        } else {
            collapsed.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
            prevSlash = false;
        }
    }
    return collapsed;
}

bool VirtualFileSystem::MountLooseFolder(
    const std::string& layerName,
    const std::filesystem::path& dirPath,
    std::string& outError) {
    std::error_code ec;
    if (!std::filesystem::exists(dirPath, ec) || !std::filesystem::is_directory(dirPath, ec)) {
        outError = "Directory does not exist: " + dirPath.string();
        return false;
    }

    auto layer = std::make_unique<Layer>();
    layer->name = layerName;
    layer->kind = VfsLayerKind::LooseFolder;
    layer->rootPath = dirPath;

    for (std::filesystem::recursive_directory_iterator it(dirPath, ec), end; it != end; it.increment(ec)) {
        if (ec) {
            outError = "Error scanning directory '" + dirPath.string() + "': " + ec.message();
            return false;
        }
        if (!it->is_regular_file(ec)) continue;
        auto rel = std::filesystem::relative(it->path(), dirPath, ec);
        if (ec) continue;
        std::string norm = NormalizePath(rel.generic_string());
        layer->looseFiles[norm] = it->path();
    }

    m_layers.push_back(std::move(layer));
    return true;
}

bool VirtualFileSystem::MountZipBundle(
    const std::string& layerName,
    const std::filesystem::path& archivePath,
    std::string& outError) {
    std::error_code ec;
    if (!std::filesystem::exists(archivePath, ec) || !std::filesystem::is_regular_file(archivePath, ec)) {
        outError = "Archive does not exist: " + archivePath.string();
        return false;
    }

    auto layer = std::make_unique<Layer>();
    layer->name = layerName;
    layer->kind = VfsLayerKind::ZipBundle;
    layer->rootPath = archivePath;

    mz_zip_zero_struct(&layer->zip);
    const std::string pathStr = archivePath.string();
    if (!mz_zip_reader_init_file(&layer->zip, pathStr.c_str(), 0)) {
        outError = "Failed to open zip/.onx archive: " + pathStr;
        return false;
    }
    layer->zipOpen = true;

    const mz_uint count = mz_zip_reader_get_num_files(&layer->zip);
    for (mz_uint i = 0; i < count; ++i) {
        if (mz_zip_reader_is_file_a_directory(&layer->zip, i)) continue;
        mz_zip_archive_file_stat st{};
        if (!mz_zip_reader_file_stat(&layer->zip, i, &st)) continue;
        std::string norm = NormalizePath(st.m_filename);
        layer->zipEntries[norm] = i;
    }

    m_layers.push_back(std::move(layer));
    return true;
}

bool VirtualFileSystem::Exists(const std::string& virtualPath) const {
    const std::string norm = NormalizePath(virtualPath);
    for (auto it = m_layers.rbegin(); it != m_layers.rend(); ++it) {
        if ((*it)->Contains(norm)) return true;
    }
    return false;
}

std::optional<std::string> VirtualFileSystem::ResolveLayer(const std::string& virtualPath) const {
    const std::string norm = NormalizePath(virtualPath);
    for (auto it = m_layers.rbegin(); it != m_layers.rend(); ++it) {
        if ((*it)->Contains(norm)) return (*it)->name;
    }
    return std::nullopt;
}

bool VirtualFileSystem::ReadFile(
    const std::string& virtualPath,
    std::vector<uint8_t>& outBytes,
    std::string& outError) const {
    const std::string norm = NormalizePath(virtualPath);
    for (auto it = m_layers.rbegin(); it != m_layers.rend(); ++it) {
        if ((*it)->Contains(norm)) {
            return (*it)->Read(norm, outBytes, outError);
        }
    }
    outError = "Virtual file not found in any mounted layer: " + norm;
    return false;
}

std::optional<std::string> VirtualFileSystem::ReadTextFile(
    const std::string& virtualPath,
    std::string& outError) const {
    std::vector<uint8_t> bytes;
    if (!ReadFile(virtualPath, bytes, outError)) {
        return std::nullopt;
    }
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

std::vector<std::string> VirtualFileSystem::ListFiles(const std::string& prefix) const {
    const std::string normPrefix = NormalizePath(prefix);
    std::set<std::string> unique;
    for (const auto& layer : m_layers) {
        layer->CollectPaths(unique);
    }
    std::vector<std::string> result;
    for (const auto& p : unique) {
        if (normPrefix.empty() || p.rfind(normPrefix, 0) == 0) {
            result.push_back(p);
        }
    }
    return result;
}

std::vector<VfsConflict> VirtualFileSystem::FindOverriddenPaths(bool excludeBase) const {
    std::map<std::string, std::vector<std::string>> owners;
    for (std::size_t i = 0; i < m_layers.size(); ++i) {
        if (excludeBase && i == 0) continue;
        std::set<std::string> paths;
        m_layers[i]->CollectPaths(paths);
        for (const auto& p : paths) {
            owners[p].push_back(m_layers[i]->name);
        }
    }
    std::vector<VfsConflict> conflicts;
    for (auto& [p, list] : owners) {
        if (list.size() > 1) {
            conflicts.push_back({p, std::move(list)});
        }
    }
    return conflicts;
}

std::size_t VirtualFileSystem::LayerCount() const {
    return m_layers.size();
}

} // namespace opennexus
