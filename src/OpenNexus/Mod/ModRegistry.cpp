#include "Mod/ModRegistry.hpp"

#include "Core/SemVer.hpp"

#include <miniz.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>
#include <unordered_map>

namespace opennexus {

namespace {

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool ReadTextFromDisk(const std::filesystem::path& p, std::string& out) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs.is_open()) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
}

bool ReadManifestFromZip(const std::filesystem::path& archivePath, std::string& outJson, std::string& outError) {
    mz_zip_archive zip{};
    const std::string p = archivePath.string();
    if (!mz_zip_reader_init_file(&zip, p.c_str(), 0)) {
        outError = "Failed to open archive: " + p;
        return false;
    }

    int idx = mz_zip_reader_locate_file(&zip, "mod.json", nullptr, 0);
    if (idx < 0) {
        // Case-insensitive fallback at archive root
        const mz_uint count = mz_zip_reader_get_num_files(&zip);
        for (mz_uint i = 0; i < count; ++i) {
            mz_zip_archive_file_stat st{};
            if (!mz_zip_reader_file_stat(&zip, i, &st)) continue;
            std::string norm = VirtualFileSystem::NormalizePath(st.m_filename);
            if (norm == "mod.json") {
                idx = static_cast<int>(i);
                break;
            }
        }
    }

    if (idx < 0) {
        mz_zip_reader_end(&zip);
        outError = "No root mod.json found in archive: " + p;
        return false;
    }

    std::size_t outSize = 0;
    void* buf = mz_zip_reader_extract_to_heap(&zip, static_cast<mz_uint>(idx), &outSize, 0);
    mz_zip_reader_end(&zip);
    if (!buf) {
        outError = "Failed to extract mod.json from archive: " + p;
        return false;
    }
    outJson.assign(static_cast<const char*>(buf), outSize);
    mz_free(buf);
    return true;
}

void ScanDir(
    const std::filesystem::path& dir,
    bool isCoreModules,
    std::vector<ModEntry>& outEntries,
    std::vector<std::string>& outErrors) {
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) {
        return;
    }

    for (const auto& item : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) {
            outErrors.push_back("Failed scanning '" + dir.string() + "': " + ec.message());
            break;
        }
        std::string jsonText;
        ModSourceKind kind = ModSourceKind::LooseFolder;

        if (item.is_directory(ec)) {
            const auto manifestPath = item.path() / "mod.json";
            if (!std::filesystem::exists(manifestPath, ec)) continue;
            if (!ReadTextFromDisk(manifestPath, jsonText)) {
                outErrors.push_back("Failed reading: " + manifestPath.string());
                continue;
            }
            kind = isCoreModules ? ModSourceKind::CoreModule : ModSourceKind::LooseFolder;
        } else if (item.is_regular_file(ec) && !isCoreModules) {
            const std::string ext = ToLower(item.path().extension().string());
            if (ext != ".onx" && ext != ".zip") continue;
            std::string zipErr;
            if (!ReadManifestFromZip(item.path(), jsonText, zipErr)) {
                outErrors.push_back(zipErr);
                continue;
            }
            kind = (ext == ".onx") ? ModSourceKind::OnxBundle : ModSourceKind::ZipBundle;
        } else {
            continue;
        }

        ModManifest manifest;
        std::vector<std::string> parseErrors;
        if (!ModManifest::Parse(jsonText, manifest, parseErrors)) {
            for (const auto& pe : parseErrors) {
                outErrors.push_back(item.path().filename().string() + ": " + pe);
            }
            continue;
        }

        ModEntry entry;
        entry.manifest = std::move(manifest);
        entry.sourceKind = kind;
        entry.sourcePath = item.path();
        entry.enabled = true;
        outEntries.push_back(std::move(entry));
    }
}

} // namespace

bool ModRegistry::LoadConfig(const std::filesystem::path& configPath) {
    std::string text;
    if (!ReadTextFromDisk(configPath, text)) return false;
    try {
        auto j = nlohmann::json::parse(text);
        m_savedOrder.clear();
        m_disabledIds.clear();
        if (j.contains("order") && j["order"].is_array()) {
            for (const auto& v : j["order"]) {
                if (v.is_string()) m_savedOrder.push_back(v.get<std::string>());
            }
        }
        if (j.contains("disabled") && j["disabled"].is_array()) {
            for (const auto& v : j["disabled"]) {
                if (v.is_string()) m_disabledIds.push_back(v.get<std::string>());
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool ModRegistry::SaveConfig(const std::filesystem::path& configPath) const {
    std::error_code ec;
    std::filesystem::create_directories(configPath.parent_path(), ec);
    nlohmann::ordered_json j;
    nlohmann::ordered_json order = nlohmann::ordered_json::array();
    nlohmann::ordered_json disabled = nlohmann::ordered_json::array();
    for (const auto& e : m_entries) {
        order.push_back(e.manifest.id);
        if (!e.enabled) disabled.push_back(e.manifest.id);
    }
    j["schema_version"] = 1;
    j["order"] = order;
    j["disabled"] = disabled;

    std::ofstream ofs(configPath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << j.dump(2) << "\n";
    return true;
}

bool ModRegistry::Scan(
    const std::filesystem::path& modsDir,
    const std::filesystem::path& coreModulesDir,
    const std::string& engineApiVersion,
    const std::string& engineVersion) {
    m_entries.clear();
    m_coreModules.clear();
    m_scanErrors.clear();

    ScanDir(coreModulesDir, true, m_coreModules, m_scanErrors);
    ScanDir(modsDir, false, m_entries, m_scanErrors);

    // Apply saved ordering & disabled state
    std::unordered_map<std::string, int> orderMap;
    for (std::size_t i = 0; i < m_savedOrder.size(); ++i) {
        orderMap[m_savedOrder[i]] = static_cast<int>(i);
    }
    std::set<std::string> disabledSet(m_disabledIds.begin(), m_disabledIds.end());

    std::stable_sort(m_entries.begin(), m_entries.end(), [&](const ModEntry& a, const ModEntry& b) {
        auto ia = orderMap.find(a.manifest.id);
        auto ib = orderMap.find(b.manifest.id);
        if (ia != orderMap.end() && ib != orderMap.end()) return ia->second < ib->second;
        if (ia != orderMap.end()) return true;
        if (ib != orderMap.end()) return false;
        return a.manifest.id < b.manifest.id;
    });

    for (std::size_t i = 0; i < m_entries.size(); ++i) {
        m_entries[i].priority = static_cast<int>(i);
        if (disabledSet.count(m_entries[i].manifest.id)) {
            m_entries[i].enabled = false;
        }
    }

    RecomputeDiagnostics(engineApiVersion, engineVersion);
    return m_scanErrors.empty();
}

void ModRegistry::RecomputeDiagnostics(const std::string& engineApiVersion, const std::string& engineVersion) {
    const std::string apiStr = engineApiVersion.empty() ? kEngineApiVersion : engineApiVersion;
    const std::string engStr = engineVersion.empty() ? kEngineVersion : engineVersion;

    SemVer apiVer{};
    SemVer engVer{};
    SemVer::Parse(apiStr, apiVer);
    SemVer::Parse(engStr, engVer);

    std::set<std::string> supersededIds;
    for (const auto& cm : m_coreModules) {
        for (const auto& s : cm.manifest.supersedes) {
            supersededIds.insert(s);
        }
    }

    std::unordered_map<std::string, const ModEntry*> byId;
    for (const auto& e : m_entries) {
        byId[e.manifest.id] = &e;
    }

    for (auto& e : m_entries) {
        e.status = ModStatus::Ok;
        e.diagnostics.clear();

        // Check core_modules graduation / superseded_by auto-disable
        if (supersededIds.count(e.manifest.id) > 0) {
            e.status = ModStatus::SupersededByEngine;
            e.enabled = false;
            e.diagnostics.push_back("Superseded by built-in engine core module.");
            continue;
        }
        if (e.manifest.supersededBy.isSet) {
            bool matchesEngine = e.manifest.supersededBy.engineVersion.empty() ||
                                 SemVer::SatisfiesRange(engVer, e.manifest.supersededBy.engineVersion);
            if (matchesEngine) {
                e.status = ModStatus::SupersededByEngine;
                e.enabled = false;
                std::string note = "Superseded by engine";
                if (!e.manifest.supersededBy.coreModule.empty()) {
                    note += " (" + e.manifest.supersededBy.coreModule + ")";
                }
                e.diagnostics.push_back(note + ".");
                continue;
            }
        }

        if (!SemVer::SatisfiesRange(apiVer, e.manifest.engineApi)) {
            e.status = ModStatus::ApiIncompatible;
            e.diagnostics.push_back("Requires engine_api '" + e.manifest.engineApi + "' (current: " + apiStr + ").");
        }

        for (const auto& dep : e.manifest.dependencies) {
            auto it = byId.find(dep.id);
            if (it == byId.end()) {
                if (!dep.optional) {
                    if (e.status == ModStatus::Ok) e.status = ModStatus::MissingDependency;
                    e.diagnostics.push_back("Missing dependency: " + dep.id + " (" + dep.versionRange + ").");
                }
                continue;
            }
            SemVer depVer{};
            if (!SemVer::Parse(it->second->manifest.version, depVer) ||
                !SemVer::SatisfiesRange(depVer, dep.versionRange)) {
                if (!dep.optional) {
                    if (e.status == ModStatus::Ok) e.status = ModStatus::IncompatibleDependency;
                    e.diagnostics.push_back(
                        "Dependency '" + dep.id + "' version " + it->second->manifest.version +
                        " does not satisfy '" + dep.versionRange + "'.");
                }
            }
        }

        for (const auto& c : e.manifest.conflicts) {
            auto it = byId.find(c);
            if (it != byId.end() && it->second->enabled && e.enabled) {
                if (e.status == ModStatus::Ok) e.status = ModStatus::Conflict;
                e.diagnostics.push_back("Conflicts with enabled mod: " + c);
            }
        }
    }
}

bool ModRegistry::BuildVfs(
    const std::filesystem::path& baseDir,
    VirtualFileSystem& outVfs,
    std::vector<VfsConflict>& outConflicts,
    std::string& outError) const {
    outVfs.Clear();
    if (!outVfs.MountLooseFolder("base", baseDir, outError)) {
        return false;
    }

    for (const auto& e : m_entries) {
        if (!e.enabled || e.status == ModStatus::SupersededByEngine) continue;
        if (e.sourceKind == ModSourceKind::LooseFolder) {
            if (!outVfs.MountLooseFolder(e.manifest.id, e.sourcePath, outError)) {
                return false;
            }
        } else if (e.sourceKind == ModSourceKind::OnxBundle || e.sourceKind == ModSourceKind::ZipBundle) {
            if (!outVfs.MountZipBundle(e.manifest.id, e.sourcePath, outError)) {
                return false;
            }
        }
    }

    outConflicts = outVfs.FindOverriddenPaths(true);
    return true;
}

std::vector<std::size_t> ModRegistry::FilterIndices(AiFilterMode aiFilter, const std::string& searchQuery) const {
    const std::string q = ToLower(searchQuery);
    std::vector<std::size_t> out;
    for (std::size_t i = 0; i < m_entries.size(); ++i) {
        const auto& e = m_entries[i];
        if (aiFilter == AiFilterMode::HideAiAssisted && e.manifest.aiAssisted) continue;
        if (aiFilter == AiFilterMode::AiAssistedOnly && !e.manifest.aiAssisted) continue;

        if (!q.empty()) {
            const std::string hay = ToLower(e.manifest.id + " " + e.manifest.name + " " +
                                            e.manifest.author + " " + e.manifest.summary);
            if (hay.find(q) == std::string::npos) continue;
        }
        out.push_back(i);
    }
    return out;
}

bool ModRegistry::MovePriorityUp(std::size_t index) {
    if (index == 0 || index >= m_entries.size()) return false;
    std::swap(m_entries[index], m_entries[index - 1]);
    for (std::size_t i = 0; i < m_entries.size(); ++i) m_entries[i].priority = static_cast<int>(i);
    return true;
}

bool ModRegistry::MovePriorityDown(std::size_t index) {
    if (index + 1 >= m_entries.size()) return false;
    std::swap(m_entries[index], m_entries[index + 1]);
    for (std::size_t i = 0; i < m_entries.size(); ++i) m_entries[i].priority = static_cast<int>(i);
    return true;
}

} // namespace opennexus
