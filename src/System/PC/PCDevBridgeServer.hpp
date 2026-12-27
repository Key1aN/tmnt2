#pragma once

#if defined(TMNT2_DEBUG_TOOLS)

#include <string>

struct DEVBRIDGE_HTTP_REQUEST
{
    std::string method;
    std::string path;
    std::string query;
    std::string body;
};

struct DEVBRIDGE_HTTP_RESPONSE
{
    int statusCode;
    std::string body;
};

typedef DEVBRIDGE_HTTP_RESPONSE (*PFN_DevBridgeRequestHandler)(const DEVBRIDGE_HTTP_REQUEST& req);

/*
 * Lightweight localhost-only HTTP/1.1 server (127.0.0.1:<port>).
 * Isolated from <Windows.h> / PCH so <winsock2.h> include ordering is always clean.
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
