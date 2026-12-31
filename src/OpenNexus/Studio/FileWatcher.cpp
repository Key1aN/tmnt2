#include "Studio/FileWatcher.hpp"

#include <algorithm>
#include <cctype>

namespace opennexus {

FileWatcher::FileWatcher(std::filesystem::path rootDir)
    : m_rootDir(std::move(rootDir)) {
    Baseline();
}

bool FileWatcher::IsWatchedExtension(const std::string& ext) {
    static const char* kExts[] = {
        ".luau", ".lua", ".json", ".glsl", ".vert", ".frag", ".png", ".glb", ".wav", ".ogg"
    };
    for (const char* e : kExts) {
        if (ext == e) return true;
    }
    return false;
}

void FileWatcher::Baseline() {
    m_timestamps.clear();
    std::error_code ec;
    if (!std::filesystem::exists(m_rootDir, ec)) return;
    for (std::filesystem::recursive_directory_iterator it(m_rootDir, ec), end; it != end; it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file(ec)) continue;
        std::string ext = it->path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (!IsWatchedExtension(ext)) continue;
        m_timestamps[it->path().string()] = std::filesystem::last_write_time(it->path(), ec);
    }
}

std::vector<FileChangeEvent> FileWatcher::PollChanges() {
    std::vector<FileChangeEvent> events;
    std::error_code ec;
    if (!std::filesystem::exists(m_rootDir, ec)) return events;
    for (std::filesystem::recursive_directory_iterator it(m_rootDir, ec), end; it != end; it.increment(ec)) {
        if (ec) break;
        if (!it->is_regular_file(ec)) continue;
        std::string ext = it->path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (!IsWatchedExtension(ext)) continue;

        const std::string key = it->path().string();
        auto wt = std::filesystem::last_write_time(it->path(), ec);
        auto found = m_timestamps.find(key);
        if (found == m_timestamps.end() || found->second != wt) {
            m_timestamps[key] = wt;
            events.push_back({it->path(), ext});
        }
    }
    return events;
}

} // namespace opennexus
