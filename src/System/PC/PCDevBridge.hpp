#pragma once

#if defined(TMNT2_DEBUG_TOOLS)

/*
 * TMNT2 Live Dev Bridge (Debug Tools builds only, 100% dormant unless opted in via CLI):
 *   -devbridge[=port]     Start localhost-only HTTP/JSON API (default 127.0.0.1:20042)
 *   -devoverride[=dir]    Check loose files in dir before TMNT.DAT (defaults to <exe_dir>\dev_override)
 *   -devdll=<path>        Load hot-reloadable LiveMod DLL at startup
 *   -devstage=<name|id>   Boot directly into the requested stage after save check
 *   -devchar=<name>       Optional player character for -devstage (leo|rap|mic|don|sla|cas|kar|spl)
 *
 * Normal launches via T2 Mod Manager pass none of these flags, so zero sockets,
 * zero loose-file checks, zero DLL loads, and zero stage-boot changes occur.
 */
class CPCDevBridge
{
public:
    static void Initialize(void);
    static void Terminate(void);

    /* Called once per frame on the main thread before CFramework::Move(). */
    static void FrameTick(void);

    /* Called once per frame on the main thread after CGraphicsDevice::RenderEnd(). */
    static void PostRenderTick(void);

    /* True when the localhost Dev Bridge server is active (-devbridge). */
    static bool IsActive(void);

    /* True when a live stage warp/reload is queued and waiting to exit the active stage. */
    static bool HasPendingWarp(void);

    /* Services queued HTTP commands and screenshot requests while the window is unfocused. */
    static void ServiceUnfocused(void);

    /* Loose-file override hook called by CAdxFileAccess::Open(). */
    static bool TryReadOverrideFile(const char* pszLogicalPath, uint8** ppOutBuff, uint32* pOutSize);

    /* Direct stage boot / live warp hooks called by CGameMainSequence. */
    static bool ConsumeStageLaunchRequest(void);
    static bool ConsumeWarpRequest(bool* pbToCombatLab);
};

#endif /* defined(TMNT2_DEBUG_TOOLS) */
