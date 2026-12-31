#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace opennexus {

struct AchievementEntry {
    std::string id;
    std::string title;
    std::string description;
    bool unlocked = false;
    int64_t unlockedAtMs = 0;
};

class AchievementManager {
public:
    AchievementManager();

    bool Register(const std::string& id, const std::string& title, const std::string& description);
    bool Unlock(const std::string& id);
    bool IsUnlocked(const std::string& id) const;

    std::vector<AchievementEntry> PopToastQueue();
    const std::unordered_map<std::string, AchievementEntry>& All() const { return m_entries; }

    bool SaveProfileState(const std::filesystem::path& profileDir) const;
    bool LoadProfileState(const std::filesystem::path& profileDir);

private:
    std::unordered_map<std::string, AchievementEntry> m_entries;
    std::vector<AchievementEntry> m_toasts;
};

} // namespace opennexus
