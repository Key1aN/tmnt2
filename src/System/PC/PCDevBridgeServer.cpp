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

namespace
{
    volatile LONG s_bRunning = 0;
    SOCKET s_listenSock = INVALID_SOCKET;
    HANDLE s_hThread = nullptr;
    unsigned short s_port = 0;
    PFN_DevBridgeRequestHandler s_handler = nullptr;
    bool s_bWsaStarted = false;

    const size_t MAX_HEADER_BYTES = 16384;
    const size_t MAX_BODY_BYTES = 4095;
    const size_t RAW_BUF_CAP = MAX_HEADER_BYTES + 4096 + 1;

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

    void CopyBounded(char* dst, size_t dstCap, const char* src, size_t srcLen)
    {
        if (!dst || dstCap == 0)
            return;
        size_t n = (srcLen < dstCap - 1) ? srcLen : (dstCap - 1);
        if (src && n > 0)
            std::memcpy(dst, src, n);
        dst[n] = '\0';
    }

    int ParseContentLength(const char* headers, size_t headerLen)
    {
        const char* p = headers;
        const char* end = headers + headerLen;
        while (p < end)
        {
            const char* lineEnd = std::strstr(p, "\r\n");
            if (!lineEnd || lineEnd > end)
                lineEnd = end;
            size_t len = static_cast<size_t>(lineEnd - p);
            if (len >= 15 && _strnicmp(p, "Content-Length:", 15) == 0)
            {
                const char* val = p + 15;
                while (val < lineEnd && (*val == ' ' || *val == '\t'))
                    ++val;
                int n = std::atoi(val);
                if (n < 0) return 0;
                if (static_cast<size_t>(n) > MAX_BODY_BYTES) return static_cast<int>(MAX_BODY_BYTES);
                return n;
            }
            if (lineEnd >= end)
                break;
            p = lineEnd + 2;
        }
        return 0;
    }

    void SendHttpResponse(SOCKET client, int statusCode, const char* body)
    {
        if (!body)
            body = "";
        size_t bodyLen = std::strlen(body);
        char header[256];
        int hlen = std::snprintf(header, sizeof(header),
                                 "HTTP/1.1 %d %s\r\n"
                                 "Content-Type: application/json; charset=utf-8\r\n"
                                 "Content-Length: %u\r\n"
                                 "Connection: close\r\n\r\n",
                                 statusCode, StatusText(statusCode),
                                 static_cast<unsigned int>(bodyLen));
        if (hlen > 0)
            send(client, header, hlen, 0);
        if (bodyLen > 0)
            send(client, body, static_cast<int>(bodyLen), 0);
    }

    void HandleClient(SOCKET client)
    {
        DWORD timeoutMs = 4000;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
        setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));

        char* raw = static_cast<char*>(std::calloc(1, RAW_BUF_CAP));
        DEVBRIDGE_HTTP_REQUEST* pReq = static_cast<DEVBRIDGE_HTTP_REQUEST*>(std::calloc(1, sizeof(DEVBRIDGE_HTTP_REQUEST)));
        DEVBRIDGE_HTTP_RESPONSE* pResp = static_cast<DEVBRIDGE_HTTP_RESPONSE*>(std::calloc(1, sizeof(DEVBRIDGE_HTTP_RESPONSE)));
        if (!raw || !pReq || !pResp)
        {
            SendHttpResponse(client, 500, "{\"ok\":false,\"error\":\"oom\"}");
            std::free(raw);
            std::free(pReq);
            std::free(pResp);
            return;
        }

        size_t total = 0;
        const char* headerEnd = nullptr;
        while (total < MAX_HEADER_BYTES)
        {
            size_t avail = RAW_BUF_CAP - 1 - total;
            if (avail == 0)
                break;
            int n = recv(client, raw + total, static_cast<int>(avail), 0);
            if (n <= 0)
                break;
            total += static_cast<size_t>(n);
            raw[total] = '\0';
            headerEnd = std::strstr(raw, "\r\n\r\n");
            if (headerEnd)
                break;
        }

        if (!headerEnd)
        {
            if (total > 0)
                SendHttpResponse(client, 400, "{\"ok\":false,\"error\":\"malformed headers\"}");
            std::free(raw);
            std::free(pReq);
            std::free(pResp);
            return;
        }

        size_t headerLen = static_cast<size_t>(headerEnd - raw);
        size_t bodyStart = headerLen + 4;
        int contentLen = ParseContentLength(raw, headerLen);
        while (contentLen > 0 && total < bodyStart + static_cast<size_t>(contentLen) && total < RAW_BUF_CAP - 1)
        {
            int n = recv(client, raw + total, static_cast<int>(RAW_BUF_CAP - 1 - total), 0);
            if (n <= 0)
                break;
            total += static_cast<size_t>(n);
            raw[total] = '\0';
        }

        const char* reqLineEnd = std::strstr(raw, "\r\n");
        size_t reqLineLen = reqLineEnd ? static_cast<size_t>(reqLineEnd - raw) : headerLen;

        const char* sp1 = static_cast<const char*>(std::memchr(raw, ' ', reqLineLen));
        if (!sp1)
        {
            SendHttpResponse(client, 400, "{\"ok\":false,\"error\":\"bad request line\"}");
            std::free(raw);
            std::free(pReq);
            std::free(pResp);
            return;
        }

        CopyBounded(pReq->method, sizeof(pReq->method), raw, static_cast<size_t>(sp1 - raw));

        const char* targetStart = sp1 + 1;
        size_t remLen = static_cast<size_t>((raw + reqLineLen) - targetStart);
        const char* sp2 = static_cast<const char*>(std::memchr(targetStart, ' ', remLen));
        size_t targetLen = sp2 ? static_cast<size_t>(sp2 - targetStart) : remLen;

        const char* qpos = static_cast<const char*>(std::memchr(targetStart, '?', targetLen));
        if (qpos)
        {
            CopyBounded(pReq->path, sizeof(pReq->path), targetStart, static_cast<size_t>(qpos - targetStart));
            CopyBounded(pReq->query, sizeof(pReq->query), qpos + 1, static_cast<size_t>((targetStart + targetLen) - (qpos + 1)));
        }
        else
        {
            CopyBounded(pReq->path, sizeof(pReq->path), targetStart, targetLen);
        }

        if (total > bodyStart)
        {
            size_t availBody = total - bodyStart;
            size_t copyBody = (contentLen > 0 && static_cast<size_t>(contentLen) < availBody)
                              ? static_cast<size_t>(contentLen) : availBody;
            CopyBounded(pReq->body, sizeof(pReq->body), raw + bodyStart, copyBody);
        }

        if (!s_handler)
        {
            SendHttpResponse(client, 503, "{\"ok\":false,\"error\":\"no handler\"}");
        }
        else
        {
            pResp->statusCode = 200;
            pResp->body[0] = '\0';
            s_handler(pReq, pResp);
            SendHttpResponse(client, pResp->statusCode, pResp->body);
        }

        std::free(raw);
        std::free(pReq);
        std::free(pResp);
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
