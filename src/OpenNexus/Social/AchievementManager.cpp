#include "Social/AchievementManager.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <fstream>

namespace opennexus {

namespace {

int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

} // namespace

AchievementManager::AchievementManager() {
    Register("ach:first_boot", "Cowabunga!", "Launch OpenNexus for the first time.");
    Register("ach:stage_clear", "Back in the Sewers", "Clear any stage on Vanilla rules.");
    Register("ach:custom_mod", "Donatello's Lab", "Enable a verified OpenNexus mod.");
}

bool AchievementManager::Register(const std::string& id, const std::string& title, const std::string& description) {
    if (id.empty()) return false;
    auto& e = m_entries[id];
    e.id = id;
    e.title = title;
    e.description = description;
    return true;
}

bool AchievementManager::Unlock(const std::string& id) {
    auto it = m_entries.find(id);
    if (it == m_entries.end()) return false;
    if (it->second.unlocked) return false;
    it->second.unlocked = true;
    it->second.unlockedAtMs = NowMs();
    m_toasts.push_back(it->second);
    return true;
}

bool AchievementManager::IsUnlocked(const std::string& id) const {
    auto it = m_entries.find(id);
    return it != m_entries.end() && it->second.unlocked;
}

std::vector<AchievementEntry> AchievementManager::PopToastQueue() {
    auto out = std::move(m_toasts);
    m_toasts.clear();
    return out;
}

bool AchievementManager::SaveProfileState(const std::filesystem::path& profileDir) const {
    std::error_code ec;
    std::filesystem::create_directories(profileDir, ec);
    nlohmann::ordered_json arr = nlohmann::ordered_json::array();
    for (const auto& [id, e] : m_entries) {
        if (!e.unlocked) continue;
        arr.push_back({{"id", e.id}, {"unlocked_at_ms", e.unlockedAtMs}});
    }
    std::ofstream ofs(profileDir / "achievements.json", std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << nlohmann::ordered_json{{"schema_version", 1}, {"unlocked", arr}}.dump(2) << "\n";
    return true;
}

bool AchievementManager::LoadProfileState(const std::filesystem::path& profileDir) {
    std::ifstream ifs(profileDir / "achievements.json", std::ios::binary);
    if (!ifs.is_open()) return false;
    try {
        nlohmann::json j;
        ifs >> j;
        if (j.contains("unlocked") && j["unlocked"].is_array()) {
            for (const auto& u : j["unlocked"]) {
                std::string id = u.value("id", "");
                auto it = m_entries.find(id);
                if (it != m_entries.end()) {
                    it->second.unlocked = true;
                    it->second.unlockedAtMs = u.value("unlocked_at_ms", int64_t{0});
                }
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace opennexus
