/*
 * TMNT2 LiveMod Template - Hot-reloadable C++ gameplay prototype DLL.
 *
 * Build & hot-reload while TMNT2_Dev.exe is running:
 *   powershell -ExecutionPolicy Bypass -File tools\LiveMod\build_livemod.ps1 -Reload
 */

#include "PCDevModAPI.hpp"

#include <cstdio>
#include <cstdlib>

struct LiveModState
{
    const TMNT2DevHostAPI* host;
    float elapsed;
    int lastStage;
    int ticks;
};

extern "C" __declspec(dllexport) bool __cdecl TMNT2DevMod_OnLoad(const TMNT2DevHostAPI* pHost, void** ppUserState)
{
    if (!pHost || pHost->apiVersion != TMNT2_DEVMOD_API_VERSION)
        return false;

    LiveModState* state = static_cast<LiveModState*>(std::calloc(1, sizeof(LiveModState)));
    if (!state)
        return false;

    state->host = pHost;
    state->lastStage = pHost->GetCurrentStageId();
    *ppUserState = state;

    char buf[160];
    std::snprintf(buf, sizeof(buf), "LiveModTemplate loaded (stage=%d, players=%d)",
                  state->lastStage, pHost->GetPlayerCount());
    pHost->Log(buf);
    return true;
}

extern "C" __declspec(dllexport) void __cdecl TMNT2DevMod_OnFrame(float dt, void* pUserState)
{
    LiveModState* state = static_cast<LiveModState*>(pUserState);
    if (!state || !state->host)
        return;

    state->elapsed += dt;
    ++state->ticks;

    int stage = state->host->GetCurrentStageId();
    if (stage != state->lastStage)
    {
        state->lastStage = stage;
        char buf[128];
        std::snprintf(buf, sizeof(buf), "LiveModTemplate observed stage change -> %d", stage);
        state->host->Log(buf);
    }
}

extern "C" __declspec(dllexport) void __cdecl TMNT2DevMod_OnRender(void* pUserState)
{
    (void)pUserState;
}

extern "C" __declspec(dllexport) void __cdecl TMNT2DevMod_OnUnload(void* pUserState)
{
    LiveModState* state = static_cast<LiveModState*>(pUserState);
    if (state)
    {
        if (state->host)
        {
            char buf[128];
            std::snprintf(buf, sizeof(buf), "LiveModTemplate unloading after %d frames (%.2fs)",
                          state->ticks, state->elapsed);
            state->host->Log(buf);
        }
        std::free(state);
    }
}
