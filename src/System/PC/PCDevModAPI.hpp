#pragma once

/*
 * TMNT2 Live Dev Mod Sandbox ABI (v1).
 *
 * Pure C/C++11 header with zero engine-internal dependencies so a LiveMod DLL
 * compiles standalone in ~1 second (cl /LD /I src/System/PC) and hot-reloads
 * into a running TMNT2_Dev.exe without restarting the game.
 */

#define TMNT2_DEVMOD_API_VERSION 1u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TMNT2DevHostAPI
{
    unsigned int apiVersion;

    void (*Log)(const char* pszMsg);

    int  (*GetCurrentStageId)(void);
    int  (*GetPlayerCount)(void);
    bool (*GetPlayerPos)(int playerIndex, float* px, float* py, float* pz);
    bool (*SetPlayerPos)(int playerIndex, float x, float y, float z);
    int  (*GetPlayerHP)(int playerIndex);
    void (*SetPlayerHP)(int playerIndex, int hp);

    void* (*GetD3D9Device)(void);

    bool (*SetGraphicsKey)(const char* pszKey, float fValue);
    bool (*SetLightingKey)(const char* pszKey, float fValue);

    void (*RequestStageReload)(void);
} TMNT2DevHostAPI;

typedef bool (__cdecl *PFN_TMNT2DevMod_OnLoad)(const TMNT2DevHostAPI* pHost, void** ppUserState);
typedef void (__cdecl *PFN_TMNT2DevMod_OnFrame)(float dt, void* pUserState);
typedef void (__cdecl *PFN_TMNT2DevMod_OnRender)(void* pUserState);
typedef void (__cdecl *PFN_TMNT2DevMod_OnUnload)(void* pUserState);

#ifdef __cplusplus
}
#endif
