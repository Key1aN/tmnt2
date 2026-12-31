#include "Mcp/McpHttpServer.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketHandle = SOCKET;
static constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
static void CloseSock(SocketHandle s) { closesocket(s); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
using SocketHandle = int;
static constexpr SocketHandle kInvalidSocket = -1;
static void CloseSock(SocketHandle s) { close(s); }
#endif

#include <algorithm>
#include <cctype>
#include <cstring>
#include <sstream>
#include <string>

namespace opennexus {

namespace {

void EnsureSocketsInit() {
#if defined(_WIN32)
    static bool s_inited = false;
    if (!s_inited) {
        WSADATA wsa{};
        WSAStartup(MAKEWORD(2, 2), &wsa);
        s_inited = true;
    }
#endif
}

std::string ReadHttpRequest(SocketHandle client, std::string& outMethod, std::string& outPath, std::string& outBody) {
    std::string buf;
    char tmp[4096];
    std::size_t headerEnd = std::string::npos;
    std::size_t contentLength = 0;

    while (true) {
        int n = static_cast<int>(recv(client, tmp, sizeof(tmp), 0));
        if (n <= 0) break;
        buf.append(tmp, static_cast<std::size_t>(n));
        if (headerEnd == std::string::npos) {
            headerEnd = buf.find("\r\n\r\n");
            if (headerEnd != std::string::npos) {
                std::string headers = buf.substr(0, headerEnd);
                std::istringstream iss(headers);
                std::string reqLine;
                std::getline(iss, reqLine);
                std::istringstream rls(reqLine);
                rls >> outMethod >> outPath;
                std::string hline;
                while (std::getline(iss, hline)) {
                    std::string low = hline;
                    std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) {
                        return static_cast<char>(std::tolower(c));
                    });
                    if (low.rfind("content-length:", 0) == 0) {
                        try { contentLength = std::stoul(hline.substr(15)); } catch (...) {}
                    }
                }
            }
        }
        if (headerEnd != std::string::npos && buf.size() >= headerEnd + 4 + contentLength) {
            outBody = buf.substr(headerEnd + 4, contentLength);
            break;
        }
        if (buf.size() > 1024 * 1024) break;
    }
    return buf;
}

void SendHttpResponse(SocketHandle client, int status, const char* statusText, const std::string& body) {
    std::ostringstream oss;
    oss << "HTTP/1.1 " << status << " " << statusText << "\r\n"
        << "Content-Type: application/json\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Connection: close\r\n\r\n"
        << body;
    const std::string resp = oss.str();
    send(client, resp.data(), static_cast<int>(resp.size()), 0);
}

} // namespace

McpHttpServer::McpHttpServer(McpBridgeCore& core) : m_core(core) {}

McpHttpServer::~McpHttpServer() {
    Stop();
}

bool McpHttpServer::Start(uint16_t port, std::string& outError) {
    if (m_running.load()) return true;
    EnsureSocketsInit();

    SocketHandle sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == kInvalidSocket) {
        outError = "Failed creating socket.";
        return false;
    }

    int opt = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    // Strictly bind 127.0.0.1 localhost only (never 0.0.0.0).
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        CloseSock(sock);
        outError = "Failed binding 127.0.0.1:" + std::to_string(port);
        return false;
    }

    if (listen(sock, 8) != 0) {
        CloseSock(sock);
        outError = "Failed listening on localhost socket.";
        return false;
    }

    sockaddr_in bound{};
    socklen_t blen = sizeof(bound);
    if (getsockname(sock, reinterpret_cast<sockaddr*>(&bound), &blen) == 0) {
        m_boundPort = ntohs(bound.sin_port);
    } else {
        m_boundPort = port;
    }

    m_listenSocket = static_cast<intptr_t>(sock);
    m_running = true;
    m_thread = std::thread(&McpHttpServer::ServerLoop, this);
    return true;
}

void McpHttpServer::Stop() {
    if (!m_running.exchange(false)) return;
    SocketHandle sock = static_cast<SocketHandle>(m_listenSocket);
    m_listenSocket = static_cast<intptr_t>(kInvalidSocket);
    if (sock != kInvalidSocket) {
#if defined(_WIN32)
        shutdown(sock, SD_BOTH);
#else
        shutdown(sock, SHUT_RDWR);
#endif
    }
    if (m_thread.joinable()) m_thread.join();
    if (sock != kInvalidSocket) {
        CloseSock(sock);
    }
    m_boundPort = 0;
}

void McpHttpServer::ServerLoop() {
    SocketHandle listenSock = static_cast<SocketHandle>(m_listenSocket);
    while (m_running.load()) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(listenSock, &rfds);
        timeval tv{};
        tv.tv_sec = 0;
        tv.tv_usec = 50000;
        int ready = select(static_cast<int>(listenSock) + 1, &rfds, nullptr, nullptr, &tv);
        if (ready <= 0) {
            if (!m_running.load()) break;
            continue;
        }
        sockaddr_in clientAddr{};
        socklen_t clen = sizeof(clientAddr);
        SocketHandle client = accept(listenSock, reinterpret_cast<sockaddr*>(&clientAddr), &clen);
        if (client == kInvalidSocket) {
            if (!m_running.load()) break;
            continue;
        }

        std::string method, path, body;
        ReadHttpRequest(client, method, path, body);

        if (method == "GET" && path == "/health") {
            SendHttpResponse(client, 200, "OK",
                             std::string("{\"ok\":true,\"verified\":") +
                                 (m_core.IsConnectionVerified() ? "true" : "false") + "}");
        } else if (method == "POST" && path == "/mcp") {
            std::string reply = m_core.HandleJsonRpc(body);
            if (reply.empty()) {
                SendHttpResponse(client, 202, "Accepted", "{}");
            } else {
                SendHttpResponse(client, 200, "OK", reply);
            }
        } else {
            SendHttpResponse(client, 404, "Not Found", "{\"error\":\"not found\"}");
        }
        CloseSock(client);
    }
}

} // namespace opennexus
