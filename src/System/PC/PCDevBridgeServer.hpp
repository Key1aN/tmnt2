#pragma once

#if defined(TMNT2_DEBUG_TOOLS)

#include <cstddef>

struct DEVBRIDGE_HTTP_REQUEST
{
    char method[16];
    char path[128];
    char query[1024];
    char body[4096];
};

struct DEVBRIDGE_HTTP_RESPONSE
{
    int  statusCode;
    char body[16384];
};

typedef void (*PFN_DevBridgeRequestHandler)(const DEVBRIDGE_HTTP_REQUEST* pReq, DEVBRIDGE_HTTP_RESPONSE* pResp);

/*
 * Lightweight localhost-only HTTP/1.1 server (127.0.0.1:<port>).
 * Isolated from <Windows.h> / PCH so <winsock2.h> include ordering is always clean.
 * Uses only POD structs and thread-safe CRT calloc/free (never CMemory / HEAP_NO_SERIALIZE).
 */
class CPCDevBridgeServer
{
public:
    static bool Start(unsigned short port, PFN_DevBridgeRequestHandler handler);
    static void Stop(void);
    static bool IsRunning(void);
    static unsigned short GetPort(void);
};

#endif /* defined(TMNT2_DEBUG_TOOLS) */
