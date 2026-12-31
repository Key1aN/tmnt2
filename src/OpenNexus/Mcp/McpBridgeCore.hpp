#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace opennexus {

struct McpBridgeCallbacks {
    std::function<bool()> onHotReload;
    std::function<std::vector<std::string>()> onReadConsole;
    std::function<std::string(const std::string& command)> onExecConsole;
};

class McpBridgeCore {
public:
    McpBridgeCore(std::filesystem::path modsDir, std::filesystem::path modkitDir);

    void SetCallbacks(McpBridgeCallbacks cb);
    std::string HandleJsonRpc(const std::string& requestJson);

    int64_t LastVerifiedPingEpochMs() const { return m_lastPingMs.load(); }
    bool IsConnectionVerified() const { return m_lastPingMs.load() > 0; }

private:
    bool IsPathInsideAllowed(const std::filesystem::path& candidate, const std::filesystem::path& root) const;

    std::filesystem::path m_modsDir;
    std::filesystem::path m_modkitDir;
    McpBridgeCallbacks m_cb;
    std::mutex m_mutex;
    std::atomic<int64_t> m_lastPingMs{0};
};

} // namespace opennexus
