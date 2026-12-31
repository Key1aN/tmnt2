#pragma once

#include "Mod/ModManifest.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

enum class ModSourceKind {
    LooseFolder,
    OnxBundle,
    ZipBundle,
    CoreModule
};

enum class ModStatus {
    Ok,
    ApiIncompatible,
    MissingDependency,
    IncompatibleDependency,
    Conflict,
    SupersededByEngine
};

enum class AiFilterMode {
    All,
    HideAiAssisted,
    AiAssistedOnly
};

struct ModEntry {
    ModManifest manifest;
    ModSourceKind sourceKind = ModSourceKind::LooseFolder;
    std::filesystem::path sourcePath;
    bool enabled = true;
    int priority = 0;
    ModStatus status = ModStatus::Ok;
    std::vector<std::string> diagnostics;
};

class ModRegistry {
public:
    bool Scan(
        const std::filesystem::path& modsDir,
        const std::filesystem::path& coreModulesDir,
        const std::string& engineApiVersion = "",
        const std::string& engineVersion = "");

    bool LoadConfig(const std::filesystem::path& configPath);
    bool SaveConfig(const std::filesystem::path& configPath) const;

    bool BuildVfs(
        const std::filesystem::path& baseDir,
        VirtualFileSystem& outVfs,
        std::vector<VfsConflict>& outConflicts,
        std::string& outError) const;

    std::vector<ModEntry>& Entries() { return m_entries; }
    const std::vector<ModEntry>& Entries() const { return m_entries; }
    const std::vector<std::string>& ScanErrors() const { return m_scanErrors; }

    std::vector<std::size_t> FilterIndices(AiFilterMode aiFilter, const std::string& searchQuery = "") const;

    bool MovePriorityUp(std::size_t index);
    bool MovePriorityDown(std::size_t index);
    void RecomputeDiagnostics(const std::string& engineApiVersion = "", const std::string& engineVersion = "");

private:
    std::vector<ModEntry> m_entries;
    std::vector<ModEntry> m_coreModules;
    std::vector<std::string> m_scanErrors;
    std::vector<std::string> m_savedOrder;
    std::vector<std::string> m_disabledIds;
};

} // namespace opennexus
