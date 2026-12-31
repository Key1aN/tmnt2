#include "Net/CoopTransport.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using UdpSock = SOCKET;
static constexpr UdpSock kInvalidUdp = INVALID_SOCKET;
static void CloseUdp(UdpSock s) { closesocket(s); }
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using UdpSock = int;
static constexpr UdpSock kInvalidUdp = -1;
static void CloseUdp(UdpSock s) { close(s); }
#endif

#include <enet/enet.h>

#include <cstring>
#include <map>
#include <mutex>

namespace opennexus {

namespace {

void EnsureEnetInit() {
    static bool s_inited = false;
    if (!s_inited) {
        enet_initialize();
        s_inited = true;
    }
}

void EnsureUdpInit() {
#if defined(_WIN32)
    static bool s_inited = false;
    if (!s_inited) {
        WSADATA wsa{};
        WSAStartup(MAKEWORD(2, 2), &wsa);
        s_inited = true;
    }
#endif
}

std::string MakeEndpointKey(const sockaddr_in& addr) {
    return std::to_string(addr.sin_addr.s_addr) + ":" + std::to_string(addr.sin_port);
}

void SetNonBlocking(UdpSock s) {
#if defined(_WIN32)
    u_long mode = 1;
    ioctlsocket(s, FIONBIO, &mode);
#else
    int flags = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, flags | O_NONBLOCK);
#endif
}

} // namespace

EnetCoopTransport::EnetCoopTransport() {
    EnsureEnetInit();
}

EnetCoopTransport::~EnetCoopTransport() {
    Disconnect();
}

bool EnetCoopTransport::Host(uint16_t port, std::size_t maxClients, std::string& outError) {
    Disconnect();
    ENetAddress addr{};
    addr.host = ENET_HOST_ANY;
    addr.port = port;
    ENetHost* host = enet_host_create(&addr, maxClients, 2, 0, 0);
    if (!host) {
        outError = "Failed creating ENet host on port " + std::to_string(port);
        return false;
    }
    m_host = host;
    m_isServer = true;
    return true;
}

bool EnetCoopTransport::Connect(const std::string& hostName, uint16_t port, std::string& outError) {
    Disconnect();
    ENetHost* client = enet_host_create(nullptr, 1, 2, 0, 0);
    if (!client) {
        outError = "Failed creating ENet client.";
        return false;
    }
    ENetAddress addr{};
    if (enet_address_set_host(&addr, hostName.c_str()) != 0) {
        enet_host_destroy(client);
        outError = "Failed resolving host: " + hostName;
        return false;
    }
    addr.port = port;
    ENetPeer* peer = enet_host_connect(client, &addr, 2, 0);
    if (!peer) {
        enet_host_destroy(client);
        outError = "ENet connect failed.";
        return false;
    }
    m_host = client;
    m_peer = peer;
    m_isServer = false;
    return true;
}

void EnetCoopTransport::Disconnect() {
    if (m_peer) {
        enet_peer_disconnect_now(static_cast<ENetPeer*>(m_peer), 0);
        m_peer = nullptr;
    }
    if (m_host) {
        enet_host_destroy(static_cast<ENetHost*>(m_host));
        m_host = nullptr;
    }
    m_isServer = false;
}

bool EnetCoopTransport::SendReliable(const void* data, std::size_t size, uint32_t channel) {
    if (!m_host) return false;
    ENetPacket* pkt = enet_packet_create(data, size, ENET_PACKET_FLAG_RELIABLE);
    if (!pkt) return false;
    if (m_isServer) {
        enet_host_broadcast(static_cast<ENetHost*>(m_host), static_cast<enet_uint8>(channel), pkt);
    } else if (m_peer) {
        enet_peer_send(static_cast<ENetPeer*>(m_peer), static_cast<enet_uint8>(channel), pkt);
    } else {
        enet_packet_destroy(pkt);
        return false;
    }
    enet_host_flush(static_cast<ENetHost*>(m_host));
    return true;
}

bool EnetCoopTransport::SendUnreliable(const void* data, std::size_t size, uint32_t channel) {
    if (!m_host) return false;
    ENetPacket* pkt = enet_packet_create(data, size, ENET_PACKET_FLAG_UNSEQUENCED);
    if (!pkt) return false;
    if (m_isServer) {
        enet_host_broadcast(static_cast<ENetHost*>(m_host), static_cast<enet_uint8>(channel), pkt);
    } else if (m_peer) {
        enet_peer_send(static_cast<ENetPeer*>(m_peer), static_cast<enet_uint8>(channel), pkt);
    } else {
        enet_packet_destroy(pkt);
        return false;
    }
    enet_host_flush(static_cast<ENetHost*>(m_host));
    return true;
}

std::vector<CoopNetEvent> EnetCoopTransport::Poll(uint32_t timeoutMs) {
    std::vector<CoopNetEvent> out;
    if (!m_host) return out;
    ENetEvent ev{};
    while (enet_host_service(static_cast<ENetHost*>(m_host), &ev, timeoutMs) > 0) {
        timeoutMs = 0;
        CoopNetEvent ce;
        ce.peerId = ev.peer ? ev.peer->incomingPeerID : 0;
        if (ev.type == ENET_EVENT_TYPE_CONNECT) {
            ce.kind = CoopNetEventKind::Connected;
            out.push_back(std::move(ce));
        } else if (ev.type == ENET_EVENT_TYPE_DISCONNECT) {
            ce.kind = CoopNetEventKind::Disconnected;
            out.push_back(std::move(ce));
        } else if (ev.type == ENET_EVENT_TYPE_RECEIVE) {
            ce.kind = CoopNetEventKind::Packet;
            ce.payload.assign(ev.packet->data, ev.packet->data + ev.packet->dataLength);
            enet_packet_destroy(ev.packet);
            out.push_back(std::move(ce));
        }
    }
    return out;
}

// --- Lightweight UDP Relay Server (ONX-XXXX-XXX) ---
UdpRelayServer::~UdpRelayServer() { Stop(); }

bool UdpRelayServer::Start(uint16_t port, std::string& outError) {
    if (m_running.load()) return true;
    EnsureUdpInit();
    UdpSock s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == kInvalidUdp) { outError = "UDP socket creation failed."; return false; }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        CloseUdp(s);
        outError = "UDP relay bind failed.";
        return false;
    }
    sockaddr_in bound{};
    socklen_t blen = sizeof(bound);
    if (getsockname(s, reinterpret_cast<sockaddr*>(&bound), &blen) == 0) {
        m_boundPort = ntohs(bound.sin_port);
    }
    m_sock = static_cast<intptr_t>(s);
    m_running = true;
    m_thread = std::thread(&UdpRelayServer::Loop, this);
    return true;
}

void UdpRelayServer::Stop() {
    if (!m_running.exchange(false)) return;
    UdpSock s = static_cast<UdpSock>(m_sock);
    m_sock = static_cast<intptr_t>(kInvalidUdp);
    if (s != kInvalidUdp) {
#if defined(_WIN32)
        shutdown(s, SD_BOTH);
#else
        shutdown(s, SHUT_RDWR);
#endif
    }
    if (m_thread.joinable()) m_thread.join();
    if (s != kInvalidUdp) CloseUdp(s);
    m_boundPort = 0;
}

void UdpRelayServer::Loop() {
    UdpSock s = static_cast<UdpSock>(m_sock);
    // Wire format: [type(1B)][room(12B)][payload...]
    // type: 'R'=REGISTER, 'J'=JOIN, 'D'=RELAY_DATA
    std::map<std::string, std::vector<sockaddr_in>> rooms;
    uint8_t buf[2048];
    while (m_running.load()) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(s, &rfds);
        timeval tv{};
        tv.tv_sec = 0;
        tv.tv_usec = 50000;
        int ready = select(static_cast<int>(s) + 1, &rfds, nullptr, nullptr, &tv);
        if (ready <= 0) {
            if (!m_running.load()) break;
            continue;
        }
        sockaddr_in from{};
        socklen_t flen = sizeof(from);
        int n = static_cast<int>(recvfrom(s, reinterpret_cast<char*>(buf), sizeof(buf), 0,
                                           reinterpret_cast<sockaddr*>(&from), &flen));
        if (n < 13) {
            if (!m_running.load()) break;
            continue;
        }
        const char type = static_cast<char>(buf[0]);
        const std::string room(reinterpret_cast<const char*>(buf + 1), 12);
        const std::string fkey = MakeEndpointKey(from);

        auto& peers = rooms[room];
        bool known = false;
        for (const auto& p : peers) {
            if (MakeEndpointKey(p) == fkey) { known = true; break; }
        }
        if ((type == 'R' || type == 'J') && !known) {
            peers.push_back(from);
            const std::string ack = std::string(1, type == 'R' ? 'A' : 'P') + room;
            sendto(s, ack.data(), static_cast<int>(ack.size()), 0, reinterpret_cast<sockaddr*>(&from), sizeof(from));
        } else if (type == 'D') {
            for (const auto& p : peers) {
                if (MakeEndpointKey(p) == fkey) continue;
                sendto(s, reinterpret_cast<const char*>(buf), n, 0, reinterpret_cast<const sockaddr*>(&p), sizeof(p));
            }
        }
    }
}

// --- UdpRelayClient ---
UdpRelayClient::~UdpRelayClient() { Close(); }

bool UdpRelayClient::Open(const std::string& serverHost, uint16_t serverPort, std::string& outError) {
    Close();
    EnsureUdpInit();
    UdpSock s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == kInvalidUdp) { outError = "UDP socket creation failed."; return false; }
    in_addr ia{};
    if (inet_pton(AF_INET, serverHost.c_str(), &ia) != 1) {
        CloseUdp(s);
        outError = "Invalid relay IP: " + serverHost;
        return false;
    }
    SetNonBlocking(s);
    m_sock = static_cast<intptr_t>(s);
    m_serverAddr = ia.s_addr;
    m_serverPortNet = htons(serverPort);
    return true;
}

void UdpRelayClient::Close() {
    UdpSock s = static_cast<UdpSock>(m_sock);
    m_sock = static_cast<intptr_t>(kInvalidUdp);
    if (s != kInvalidUdp) CloseUdp(s);
}

bool UdpRelayClient::RegisterRoom(const std::string& roomCode) {
    if (roomCode.size() != 12) return false;
    UdpSock s = static_cast<UdpSock>(m_sock);
    if (s == kInvalidUdp) return false;
    std::string msg = "R" + roomCode;
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = m_serverAddr;
    to.sin_port = m_serverPortNet;
    return sendto(s, msg.data(), static_cast<int>(msg.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof(to)) > 0;
}

bool UdpRelayClient::JoinRoom(const std::string& roomCode) {
    if (roomCode.size() != 12) return false;
    UdpSock s = static_cast<UdpSock>(m_sock);
    if (s == kInvalidUdp) return false;
    std::string msg = "J" + roomCode;
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = m_serverAddr;
    to.sin_port = m_serverPortNet;
    return sendto(s, msg.data(), static_cast<int>(msg.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof(to)) > 0;
}

bool UdpRelayClient::SendRelay(const std::string& roomCode, const std::vector<uint8_t>& payload) {
    if (roomCode.size() != 12) return false;
    UdpSock s = static_cast<UdpSock>(m_sock);
    if (s == kInvalidUdp) return false;
    std::vector<uint8_t> pkt;
    pkt.reserve(13 + payload.size());
    pkt.push_back('D');
    pkt.insert(pkt.end(), roomCode.begin(), roomCode.end());
    pkt.insert(pkt.end(), payload.begin(), payload.end());
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = m_serverAddr;
    to.sin_port = m_serverPortNet;
    return sendto(s, reinterpret_cast<const char*>(pkt.data()), static_cast<int>(pkt.size()), 0,
                  reinterpret_cast<sockaddr*>(&to), sizeof(to)) > 0;
}

bool UdpRelayClient::PollPacket(std::vector<uint8_t>& outPayload, std::string& outKind) {
    UdpSock s = static_cast<UdpSock>(m_sock);
    if (s == kInvalidUdp) return false;
    uint8_t buf[2048];
    sockaddr_in from{};
    socklen_t flen = sizeof(from);
    int n = static_cast<int>(recvfrom(s, reinterpret_cast<char*>(buf), sizeof(buf), 0,
                                       reinterpret_cast<sockaddr*>(&from), &flen));
    if (n < 13) return false;
    outKind.assign(1, static_cast<char>(buf[0]));
    outPayload.assign(buf + 13, buf + n);
    return true;
}

} // namespace opennexus
