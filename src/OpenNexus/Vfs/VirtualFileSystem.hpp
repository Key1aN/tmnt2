#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace opennexus {

enum class VfsLayerKind {
    LooseFolder,
    ZipBundle
};

struct VfsConflict {
    std::string virtualPath;
    std::vector<std::string> layers; // ordered low -> high priority
};

class VirtualFileSystem {
public:
    VirtualFileSystem();
    ~VirtualFileSystem();

    VirtualFileSystem(const VirtualFileSystem&) = delete;
    VirtualFileSystem& operator=(const VirtualFileSystem&) = delete;

    void Clear();

    // Higher layers (mounted later) override earlier layers (base is mounted first).
    bool MountLooseFolder(const std::string& layerName, const std::filesystem::path& dirPath, std::string& outError);
    bool MountZipBundle(const std::string& layerName, const std::filesystem::path& archivePath, std::string& outError);

    static std::string NormalizePath(const std::string& rawPath);

    bool Exists(const std::string& virtualPath) const;
    std::optional<std::string> ResolveLayer(const std::string& virtualPath) const;
    bool ReadFile(const std::string& virtualPath, std::vector<uint8_t>& outBytes, std::string& outError) const;
    std::optional<std::string> ReadTextFile(const std::string& virtualPath, std::string& outError) const;

    std::vector<std::string> ListFiles(const std::string& prefix = "") const;
    std::vector<VfsConflict> FindOverriddenPaths(bool excludeBase = true) const;
    std::size_t LayerCount() const;

private:
    struct Layer;
    std::vector<std::unique_ptr<Layer>> m_layers;
};

} // namespace opennexus
