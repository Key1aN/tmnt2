#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace opennexus {

enum class CoopNetEventKind {
    None,
    Connected,
    Disconnected,
    Packet
};

struct CoopNetEvent {
    CoopNetEventKind kind = CoopNetEventKind::None;
    uint32_t peerId = 0;
    std::vector<uint8_t> payload;
};

class EnetCoopTransport {
public:
    EnetCoopTransport();
    ~EnetCoopTransport();

    EnetCoopTransport(const EnetCoopTransport&) = delete;
    EnetCoopTransport& operator=(const EnetCoopTransport&) = delete;

    bool Host(uint16_t port, std::size_t maxClients, std::string& outError);
    bool Connect(const std::string& host, uint16_t port, std::string& outError);
    void Disconnect();

    bool SendReliable(const void* data, std::size_t size, uint32_t channel = 0);
    bool SendUnreliable(const void* data, std::size_t size, uint32_t channel = 1);
    std::vector<CoopNetEvent> Poll(uint32_t timeoutMs = 0);

    bool IsActive() const { return m_host != nullptr; }
    bool IsServer() const { return m_isServer; }

private:
    void* m_host = nullptr;
    void* m_peer = nullptr;
    bool m_isServer = false;
};

// Lightweight open-source UDP hole-punching & relay server (ONX-XXXX-XXX room codes).
class UdpRelayServer {
public:
    UdpRelayServer() = default;
    ~UdpRelayServer();

    bool Start(uint16_t port, std::string& outError);
    void Stop();
    uint16_t BoundPort() const { return m_boundPort.load(); }
    bool IsRunning() const { return m_running.load(); }

private:
    void Loop();

    std::atomic<bool> m_running{false};
    std::atomic<uint16_t> m_boundPort{0};
    intptr_t m_sock = -1;
    std::thread m_thread;
};

class UdpRelayClient {
public:
    UdpRelayClient() = default;
    ~UdpRelayClient();

    bool Open(const std::string& serverHost, uint16_t serverPort, std::string& outError);
    void Close();

    bool RegisterRoom(const std::string& roomCode);
    bool JoinRoom(const std::string& roomCode);
    bool SendRelay(const std::string& roomCode, const std::vector<uint8_t>& payload);
    bool PollPacket(std::vector<uint8_t>& outPayload, std::string& outKind);

private:
    intptr_t m_sock = -1;
    uint32_t m_serverAddr = 0;
    uint16_t m_serverPortNet = 0;
};

// Optional PC/Steam Deck lobby bridge interface (zero proprietary SDK required by default).
class ISteamLobbyBridge {
public:
    virtual ~ISteamLobbyBridge() = default;
    virtual bool IsAvailable() const = 0;
    virtual bool CreateLobby(int maxMembers, std::string& outLobbyId) = 0;
    virtual bool SendMessage(const std::string& peerId, const std::vector<uint8_t>& payload) = 0;
};

class NullSteamLobbyBridge final : public ISteamLobbyBridge {
public:
    bool IsAvailable() const override { return false; }
    bool CreateLobby(int, std::string&) override { return false; }
    bool SendMessage(const std::string&, const std::vector<uint8_t>&) override { return false; }
};

} // namespace opennexus
