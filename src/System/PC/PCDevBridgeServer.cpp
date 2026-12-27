#if defined(TMNT2_DEBUG_TOOLS)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "PCDevBridgeServer.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace
{
    volatile LONG s_bRunning = 0;
    SOCKET s_listenSock = INVALID_SOCKET;
    HANDLE s_hThread = nullptr;
    unsigned short s_port = 0;
    PFN_DevBridgeRequestHandler s_handler = nullptr;
    bool s_bWsaStarted = false;

    const size_t MAX_HEADER_BYTES = 16384;
    const size_t MAX_BODY_BYTES = 65536;

    const char* StatusText(int code)
    {
        switch (code)
        {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 503: return "Service Unavailable";
        case 504: return "Gateway Timeout";
        default:  return "Internal Server Error";
        }
    }

    int ParseContentLength(const std::string& headers)
    {
        const char* p = headers.c_str();
        while (*p)
        {
            const char* lineEnd = std::strstr(p, "\r\n");
            size_t len = lineEnd ? static_cast<size_t>(lineEnd - p) : std::strlen(p);
            if (len >= 15 && _strnicmp(p, "Content-Length:", 15) == 0)
            {
                const char* val = p + 15;
                while (*val == ' ' || *val == '\t')
                    ++val;
                int n = std::atoi(val);
                if (n < 0) return 0;
                if (static_cast<size_t>(n) > MAX_BODY_BYTES) return static_cast<int>(MAX_BODY_BYTES);
                return n;
            }
            if (!lineEnd)
                break;
            p = lineEnd + 2;
        }
        return 0;
    }

    void SendHttpResponse(SOCKET client, int statusCode, const std::string& body)
    {
        char header[256];
        int hlen = std::snprintf(header, sizeof(header),
                                 "HTTP/1.1 %d %s\r\n"
                                 "Content-Type: application/json; charset=utf-8\r\n"
                                 "Content-Length: %u\r\n"
                                 "Connection: close\r\n\r\n",
                                 statusCode, StatusText(statusCode),
                                 static_cast<unsigned int>(body.size()));
        if (hlen > 0)
            send(client, header, hlen, 0);
        if (!body.empty())
            send(client, body.data(), static_cast<int>(body.size()), 0);
    }

    void HandleClient(SOCKET client)
    {
        DWORD timeoutMs = 4000;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
        setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));

        std::string raw;
        raw.reserve(1024);
        char buf[1024];
        size_t headerEnd = std::string::npos;

        while (raw.size() < MAX_HEADER_BYTES)
        {
            int n = recv(client, buf, sizeof(buf), 0);
            if (n <= 0)
                return;
            raw.append(buf, static_cast<size_t>(n));
            headerEnd = raw.find("\r\n\r\n");
            if (headerEnd != std::string::npos)
                break;
        }

        if (headerEnd == std::string::npos)
        {
            SendHttpResponse(client, 400, "{\"ok\":false,\"error\":\"malformed headers\"}");
            return;
        }

        std::string headerPart = raw.substr(0, headerEnd);
        size_t bodyStart = headerEnd + 4;
        int contentLen = ParseContentLength(headerPart);
        while (contentLen > 0 && raw.size() < bodyStart + static_cast<size_t>(contentLen))
        {
            int n = recv(client, buf, sizeof(buf), 0);
            if (n <= 0)
                break;
            raw.append(buf, static_cast<size_t>(n));
        }

        size_t reqLineEnd = headerPart.find("\r\n");
        std::string reqLine = (reqLineEnd != std::string::npos) ? headerPart.substr(0, reqLineEnd) : headerPart;

        size_t sp1 = reqLine.find(' ');
        if (sp1 == std::string::npos)
        {
            SendHttpResponse(client, 400, "{\"ok\":false,\"error\":\"bad request line\"}");
            return;
        }
        size_t sp2 = reqLine.find(' ', sp1 + 1);
        std::string target = (sp2 != std::string::npos) ? reqLine.substr(sp1 + 1, sp2 - sp1 - 1) : reqLine.substr(sp1 + 1);

        DEVBRIDGE_HTTP_REQUEST req;
        req.method = reqLine.substr(0, sp1);
        size_t qpos = target.find('?');
        if (qpos != std::string::npos)
        {
            req.path = target.substr(0, qpos);
            req.query = target.substr(qpos + 1);
        }
        else
        {
            req.path = target;
        }
        if (raw.size() > bodyStart)
            req.body = raw.substr(bodyStart, static_cast<size_t>(contentLen > 0 ? contentLen : (raw.size() - bodyStart)));

        if (!s_handler)
        {
            SendHttpResponse(client, 503, "{\"ok\":false,\"error\":\"no handler\"}");
            return;
        }

        DEVBRIDGE_HTTP_RESPONSE resp = s_handler(req);
        SendHttpResponse(client, resp.statusCode, resp.body);
    }

    DWORD WINAPI ServerThreadProc(LPVOID)
    {
        while (InterlockedCompareExchange(&s_bRunning, 1, 1) == 1)
        {
            SOCKET listenSock = s_listenSock;
            if (listenSock == INVALID_SOCKET)
                break;

            fd_set readSet;
            FD_ZERO(&readSet);
            FD_SET(listenSock, &readSet);

            timeval tv;
            tv.tv_sec = 0;
            tv.tv_usec = 200000;

            int sel = select(0, &readSet, nullptr, nullptr, &tv);
            if (sel <= 0)
                continue;

            SOCKET client = accept(listenSock, nullptr, nullptr);
            if (client == INVALID_SOCKET)
                continue;

            HandleClient(client);
            closesocket(client);
        }
        return 0;
    }
}

bool CPCDevBridgeServer::Start(unsigned short port, PFN_DevBridgeRequestHandler handler)
{
    if (InterlockedCompareExchange(&s_bRunning, 1, 1) == 1)
        return true;

    s_handler = handler;
    s_port = port;

    WSADATA wsa = {};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
        return false;
    s_bWsaStarted = true;

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET)
    {
        WSACleanup();
        s_bWsaStarted = false;
        return false;
    }

    BOOL reuse = TRUE;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);

    if (bind(sock, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
        listen(sock, 8) == SOCKET_ERROR)
    {
        closesocket(sock);
        WSACleanup();
        s_bWsaStarted = false;
        return false;
    }

    s_listenSock = sock;
    InterlockedExchange(&s_bRunning, 1);

    s_hThread = CreateThread(nullptr, 0, ServerThreadProc, nullptr, 0, nullptr);
    if (!s_hThread)
    {
        InterlockedExchange(&s_bRunning, 0);
        closesocket(s_listenSock);
        s_listenSock = INVALID_SOCKET;
        WSACleanup();
        s_bWsaStarted = false;
        return false;
    }

    return true;
}

void CPCDevBridgeServer::Stop(void)
{
    if (InterlockedExchange(&s_bRunning, 0) == 0 && s_listenSock == INVALID_SOCKET)
        return;

    if (s_listenSock != INVALID_SOCKET)
    {
        closesocket(s_listenSock);
        s_listenSock = INVALID_SOCKET;
    }

    if (s_hThread)
    {
        WaitForSingleObject(s_hThread, 2000);
        CloseHandle(s_hThread);
        s_hThread = nullptr;
    }

    if (s_bWsaStarted)
    {
        WSACleanup();
        s_bWsaStarted = false;
    }
    s_handler = nullptr;
}

bool CPCDevBridgeServer::IsRunning(void)
{
    return (InterlockedCompareExchange(&s_bRunning, 1, 1) == 1);
}

unsigned short CPCDevBridgeServer::GetPort(void)
{
    return s_port;
}

#endif /* defined(TMNT2_DEBUG_TOOLS) */
