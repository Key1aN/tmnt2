#pragma once

#include "Mcp/McpBridgeCore.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

namespace opennexus {

// Opt-in localhost-only (127.0.0.1) Streamable HTTP MCP bridge. Disabled by default.
class McpHttpServer {
public:
    explicit McpHttpServer(McpBridgeCore& core);
    ~McpHttpServer();

    McpHttpServer(const McpHttpServer&) = delete;
    McpHttpServer& operator=(const McpHttpServer&) = delete;

    // Pass port = 0 to bind an ephemeral localhost port.
    bool Start(uint16_t port, std::string& outError);
    void Stop();

    bool IsRunning() const { return m_running.load(); }
    uint16_t BoundPort() const { return m_boundPort.load(); }

private:
    void ServerLoop();

    McpBridgeCore& m_core;
    std::atomic<bool> m_running{false};
    std::atomic<uint16_t> m_boundPort{0};
    intptr_t m_listenSocket = -1;
    std::thread m_thread;
};

} // namespace opennexus
