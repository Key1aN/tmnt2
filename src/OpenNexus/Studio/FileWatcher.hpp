#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace opennexus {

struct FileChangeEvent {
    std::filesystem::path path;
    std::string extension;
};

class FileWatcher {
public:
    explicit FileWatcher(std::filesystem::path rootDir);

    void Baseline();
    std::vector<FileChangeEvent> PollChanges();

private:
    static bool IsWatchedExtension(const std::string& ext);

    std::filesystem::path m_rootDir;
    std::unordered_map<std::string, std::filesystem::file_time_type> m_timestamps;
};

} // namespace opennexus
