#include "CoolLighting.hpp"

#if defined(TARGET_PC)

#include "Game/System/Model/Model.hpp"
#include "Game/System/Model/ModelToon.hpp"
#include "Game/System/Model/ModelManager.hpp"
#include "Game/System/Map/WorldMap.hpp"
#include "Game/System/Misc/RenderStateStack.hpp"
#include "Game/Component/Effect/EffectManager.hpp"
#include "System/PC/PCEnhancedGraphics.hpp"
#include "System/PC/PCModFeatures.hpp"
#include "System/PC/PCSpecific.hpp"

#include <rptoon.h>
#if defined(TMNT2_RWDRV_D3D9)
#include <d3d9.h>
#endif /* defined(TMNT2_RWDRV_D3D9) */

#include <windows.h>
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <dinput.h>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>


namespace
{
    /*=====================================================================
     *  settings
     *===================================================================*/

    struct KEYDEF
    {
        const char* m_pszName;
        bool        m_bBool;
        float       m_fMin;
        float       m_fMax;
        float       m_fDefault;
    };

    const KEYDEF s_aKey[CCoolLighting::KEY_NUM] =
    {
        { "EffectLights",    true,  0.0f, 1.0f, 1.0f  },
        { "EffectIntensity", false, 0.0f, 2.0f, 1.0f  },
        { "FloorGlow",       false, 0.0f, 2.0f, 0.6f  },
        { "RimLight",        true,  0.0f, 1.0f, 1.0f  },
        { "RimIntensity",    false, 0.0f, 1.5f, 0.80f },
        { "RimWidth",        false, 0.1f, 0.9f, 0.35f },
        { "GodRays",         true,  0.0f, 1.0f, 1.0f  },
        { "GodRayIntensity", false, 0.0f, 1.5f, 0.60f },
        { "GodRayLength",    false, 0.2f, 1.0f, 0.7f  },
        { "Tonemap",         true,  0.0f, 1.0f, 1.0f  },
        { "ToneStrength",    false, 0.0f, 1.0f, 0.7f  },
        { "Exposure",        false, 0.6f, 1.6f, 1.0f  },
        { "EyeAdaptation",   true,  0.0f, 1.0f, 1.0f  },
        { "AdaptStrength",   false, 0.0f, 1.0f, 0.45f },
        { "StageMood",       true,  0.0f, 1.0f, 1.0f  },
        { "MoodStrength",    false, 0.0f, 1.5f, 1.0f  },
    };


    /*=====================================================================
     *  effect lights
     *===================================================================*/

    struct EFFECTRULE
    {
        const char* m_pszMatch;     /* substring of the effect name (lower case) */
        float       m_afColor[3];
        float       m_fIntensity;
        float       m_fRadius;      /* world units */
        float       m_fLife;        /* seconds, one-shot lights */
        bool        m_bFollow;      /* lives while the effect lives, follows it */
        float       m_fFlicker;
    };

    /* first match wins: specific names before generic ones */
    const EFFECTRULE s_aRule[] =
    {
        { "fire_torch",   { 1.00f, 0.55f, 0.22f }, 0.90f, 6.0f, 0.00f, true,  0.25f },
        { "flame_map",    { 1.00f, 0.50f, 0.20f }, 0.90f, 6.0f, 0.00f, true,  0.25f },
        { "fire_arrow",   { 1.00f, 0.55f, 0.20f }, 0.80f, 4.0f, 0.00f, true,  0.20f },
        { "ko_expl",      { 1.00f, 0.60f, 0.25f }, 1.80f, 7.0f, 0.55f, false, 0.10f },
        { "ko_flash",     { 1.00f, 0.95f, 0.85f }, 1.40f, 6.0f, 0.25f, false, 0.00f },
        { "expl",         { 1.00f, 0.60f, 0.25f }, 1.60f, 6.5f, 0.50f, false, 0.10f },
        { "gunball_fire", { 1.00f, 0.60f, 0.30f }, 1.00f, 4.0f, 0.20f, false, 0.00f },
        { "don_laser",    { 0.75f, 0.45f, 1.00f }, 1.00f, 4.5f, 0.25f, false, 0.00f },
        { "laser_beam",   { 1.00f, 0.35f, 0.35f }, 0.70f, 4.0f, 0.00f, true,  0.15f },
        { "laser_fire",   { 1.00f, 0.35f, 0.35f }, 1.00f, 4.0f, 0.18f, false, 0.00f },
        { "laser_hit",    { 1.00f, 0.40f, 0.40f }, 1.10f, 4.5f, 0.22f, false, 0.00f },
        { "shrd_el",      { 0.55f, 0.75f, 1.00f }, 1.20f, 5.0f, 0.00f, true,  0.35f },
        { "thunder",      { 0.65f, 0.80f, 1.00f }, 1.80f, 8.0f, 0.40f, false, 0.50f },
        { "biribiri",     { 0.55f, 0.75f, 1.00f }, 0.80f, 3.5f, 0.40f, false, 0.50f },
        { "rod_beam",     { 0.80f, 0.50f, 1.00f }, 1.10f, 5.0f, 0.00f, true,  0.15f },
        { "rod_flash",    { 0.85f, 0.60f, 1.00f }, 1.40f, 6.0f, 0.30f, false, 0.00f },
        { "drk",          { 0.70f, 0.40f, 1.00f }, 1.00f, 5.0f, 0.00f, true,  0.15f },
        { "hpsteal",      { 0.60f, 1.00f, 0.50f }, 0.80f, 4.0f, 0.00f, true,  0.15f },
        { "slaball",      { 0.75f, 0.40f, 1.00f }, 1.00f, 5.0f, 0.00f, true,  0.15f },
        { "sla_",         { 0.75f, 0.40f, 1.00f }, 1.00f, 5.0f, 0.40f, false, 0.00f },
        { "warp",         { 0.60f, 0.80f, 1.00f }, 1.00f, 5.0f, 0.40f, false, 0.00f },
        { "leo_sp",       { 0.35f, 0.60f, 1.00f }, 1.40f, 6.0f, 0.60f, false, 0.00f },
        { "rap_sp",       { 1.00f, 0.30f, 0.25f }, 1.40f, 6.0f, 0.60f, false, 0.00f },
        { "mic_sp",       { 1.00f, 0.60f, 0.20f }, 1.40f, 6.0f, 0.00f, true,  0.10f },
        { "don_",         { 0.75f, 0.45f, 1.00f }, 1.20f, 5.0f, 0.40f, false, 0.00f },
        { "kar_sp",       { 1.00f, 0.35f, 0.30f }, 1.40f, 6.0f, 0.60f, false, 0.00f },
        { "cas_sp",       { 0.40f, 0.90f, 0.50f }, 1.20f, 6.0f, 0.00f, true,  0.10f },
        { "hit_b",        { 1.00f, 0.88f, 0.65f }, 1.20f, 3.2f, 0.20f, false, 0.00f },
        { "hit_s",        { 1.00f, 0.90f, 0.70f }, 0.85f, 2.6f, 0.14f, false, 0.00f },
        { "piyohit",      { 1.00f, 0.95f, 0.60f }, 0.90f, 3.5f, 0.15f, false, 0.00f },
        { "guardbreak",   { 1.00f, 0.80f, 0.40f }, 1.30f, 4.5f, 0.25f, false, 0.00f },
        { "guard",        { 0.60f, 0.85f, 1.00f }, 0.80f, 3.5f, 0.14f, false, 0.00f },
        { "count",        { 1.00f, 0.90f, 0.40f }, 1.00f, 4.0f, 0.20f, false, 0.00f },
        { "tame_flash",   { 1.00f, 1.00f, 1.00f }, 1.40f, 5.0f, 0.25f, false, 0.00f },
        { "tame",         { 0.60f, 0.80f, 1.00f }, 0.60f, 3.0f, 0.00f, true,  0.20f },
        { "cryshine_r",   { 1.00f, 0.30f, 0.30f }, 0.70f, 3.0f, 0.00f, true,  0.15f },
        { "cryshine_g",   { 0.30f, 1.00f, 0.40f }, 0.70f, 3.0f, 0.00f, true,  0.15f },
        { "cryshine_o",   { 1.00f, 0.60f, 0.20f }, 0.70f, 3.0f, 0.00f, true,  0.15f },
        { "cryshine_w",   { 1.00f, 1.00f, 1.00f }, 0.70f, 3.0f, 0.00f, true,  0.15f },
        { "i_recover",    { 0.40f, 1.00f, 0.50f }, 0.90f, 4.0f, 0.60f, false, 0.00f },
        { "enginespark",  { 1.00f, 0.75f, 0.35f }, 0.90f, 4.0f, 0.30f, false, 0.50f },
        { "sparks",       { 1.00f, 0.75f, 0.35f }, 1.00f, 4.0f, 0.30f, false, 0.50f },
        { "spark",        { 1.00f, 0.80f, 0.40f }, 0.80f, 3.5f, 0.30f, false, 0.40f },
        { "blade_flas",   { 0.80f, 0.90f, 1.00f }, 1.00f, 4.0f, 0.20f, false, 0.00f },
        { "tengsword",    { 0.60f, 0.80f, 1.00f }, 0.80f, 4.0f, 0.00f, true,  0.15f },
    };

    const int LIGHT_MAX = 24;

    struct LIGHT
    {
        bool        m_bUsed;
        const EFFECTRULE* m_pRule;
        RwV3d       m_vPos;
        uint32      m_hEffect;
        float       m_fAge;
        float       m_fFade;        /* fade-out after a followed effect ended */
        float       m_fPhase;
        float       m_fNow;         /* current intensity (rule * setting * envelope) */
        bool        m_bPending;     /* traced effect: wait until it has placed itself */
    };


    /*=====================================================================
     *  ramps: 16x1 gradients for the extra toon passes
     *===================================================================*/

    const int RAMP_MAX = 16;

    struct RAMP
    {
        RwTexture*  m_pTexture;
        uint32      m_uKey;
        uint32      m_uLastUse;
    };


    /*=====================================================================
     *  state
     *===================================================================*/

    struct MOOD
    {
        char  m_szName[32];
        float m_afRim[3];
        float m_afRay[3];
        float m_afTint[3];
        float m_fRayScale;
    };

    struct STATE
    {
        bool        m_bAvailable;
        bool        m_bOn;
        float       m_afValue[CCoolLighting::KEY_NUM];
        bool        m_abEdited[CCoolLighting::KEY_NUM];

        LIGHT       m_aLight[LIGHT_MAX];
        int         m_nLightsSeen;
        float       m_fTime;

        RAMP        m_aRamp[RAMP_MAX];
        uint32      m_uFrame;
        RwTexture*  m_pGlowTexture;

        RpWorld*    m_pWorld;
        RpLight*    m_pDirLight;
        MOOD        m_mood;
        bool        m_bStage;
    };

    STATE s_cl;


    float Clamp01(float f) { return (f < 0.0f) ? 0.0f : ((f > 1.0f) ? 1.0f : f); };
    float SmoothStep(float a, float b, float x) { float t = Clamp01((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); };
    float Val(int key) { return s_cl.m_afValue[key]; };
    bool  On(int key)  { return (s_cl.m_afValue[key] != 0.0f); };


    bool BuildPath(wchar_t* pwszOut, size_t capacity, const wchar_t* pwszFile)
    {
        wchar_t wszExe[MAX_PATH] = {};
        DWORD n = GetModuleFileNameW(nullptr, wszExe, MAX_PATH);
        if ((n == 0) || (n >= MAX_PATH))
            return false;

        wchar_t* pSlash = std::wcsrchr(wszExe, L'\\');
        if (pSlash)
            pSlash[1] = L'\0';

        return (_snwprintf_s(pwszOut, capacity, _TRUNCATE, L"%s%s", wszExe, pwszFile) > 0);
    };


    void Defaults(void)
    {
        for (int i = 0; i < CCoolLighting::KEY_NUM; ++i)
        {
            s_cl.m_afValue[i] = s_aKey[i].m_fDefault;
            s_cl.m_abEdited[i] = false;
        };
    };


    void LoadIni(void)
    {
        Defaults();
        s_cl.m_bOn = true;

        wchar_t wszPath[MAX_PATH];
        if (!BuildPath(wszPath, MAX_PATH, L"TMNT2_lighting.ini"))
            return;

        FILE* pFile = nullptr;
        if ((_wfopen_s(&pFile, wszPath, L"rb") != 0) || !pFile)
        {
            CEnhancedGraphics::Log("LIGHTING TMNT2_lighting.ini not found: defaults (it is written by Save in the LIGHTING tab)");
            return;
        };

        char szLine[256];
        while (std::fgets(szLine, sizeof(szLine), pFile))
        {
            char* p = szLine;
            while (*p == ' ' || *p == '\t')
                ++p;
            if ((*p == ';') || (*p == '#') || (*p == '[') || (*p == '\0'))
                continue;

            char* pEq = std::strchr(p, '=');
            if (!pEq)
                continue;
            *pEq = '\0';
            char* pName = p;
            char* pValue = pEq + 1;
            for (char* e = pName + std::strlen(pName); (e > pName) && ((e[-1] == ' ') || (e[-1] == '\t')); --e)
                e[-1] = '\0';

            float f = static_cast<float>(std::atof(pValue));
            if (_stricmp(pName, "StartOn") == 0)
            {
                s_cl.m_bOn = (f != 0.0f);
                continue;
            };

            for (int i = 0; i < CCoolLighting::KEY_NUM; ++i)
            {
                if (_stricmp(pName, s_aKey[i].m_pszName) == 0)
                {
                    f = s_aKey[i].m_bBool ? ((f != 0.0f) ? 1.0f : 0.0f)
                                          : ((f < s_aKey[i].m_fMin) ? s_aKey[i].m_fMin : ((f > s_aKey[i].m_fMax) ? s_aKey[i].m_fMax : f));
                    s_cl.m_afValue[i] = f;
                    s_cl.m_abEdited[i] = (std::fabs(f - s_aKey[i].m_fDefault) > 1e-4f);
                };
            };
        };

        std::fclose(pFile);
        CEnhancedGraphics::Log("LIGHTING TMNT2_lighting.ini loaded (start %s)", (s_cl.m_bOn ? "ON" : "OFF"));
    };


    /*=====================================================================
     *  textures
     *===================================================================*/

    RwTexture* CreateTexture(int w, int h, const char* pszName, RwTextureAddressMode address)
    {
        RwRaster* pRaster = RwRasterCreate(w, h, 0, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
        RwTexture* pTexture = (pRaster ? RwTextureCreate(pRaster) : nullptr);
        if (!pTexture)
        {
            if (pRaster)
                RwRasterDestroy(pRaster);
            return nullptr;
        };

        RwTextureSetName(pTexture, pszName);
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
        RwTextureSetAddressing(pTexture, address);
        return pTexture;
    };


    bool UploadRGBA(RwTexture* pTexture, const uint8* pRGBA, int w, int h)
    {
        RwImage* pImage = RwImageCreate(w, h, 32);
        if (!pImage)
            return false;

        bool bOK = false;
        if (RwImageAllocatePixels(pImage))
        {
            uint8* pPixels = RwImageGetPixels(pImage);
            int32 stride = RwImageGetStride(pImage);
            for (int y = 0; y < h; ++y)
                std::memcpy(pPixels + (y * stride), pRGBA + (y * w * 4), static_cast<size_t>(w) * 4);
            bOK = (RwRasterSetFromImage(RwTextureGetRaster(pTexture), pImage) != nullptr);
        };

        RwImageDestroy(pImage);
        return bOK;
    };


    void CreateGlowTexture(void)
    {
        if (s_cl.m_pGlowTexture)
            return;

        const int N = 64;
        static uint8 s_aPixel[N * N * 4];
        for (int y = 0; y < N; ++y)
        {
            for (int x = 0; x < N; ++x)
            {
                float dx = ((static_cast<float>(x) + 0.5f) / N) * 2.0f - 1.0f;
                float dy = ((static_cast<float>(y) + 0.5f) / N) * 2.0f - 1.0f;
                float r2 = Clamp01((dx * dx) + (dy * dy));
                float v = (1.0f - r2) * (1.0f - r2);
                v = v * (0.65f + 0.35f * v);            /* brighter core, long soft tail */
                uint8 u = static_cast<uint8>(v * 255.0f + 0.5f);
                uint8* p = &s_aPixel[(y * N + x) * 4];
                p[0] = p[1] = p[2] = u;
                p[3] = 255;
            };
        };

        s_cl.m_pGlowTexture = CreateTexture(N, N, "cl_glow", rwTEXTUREADDRESSCLAMP);
        if (s_cl.m_pGlowTexture && !UploadRGBA(s_cl.m_pGlowTexture, s_aPixel, N, N))
        {
            RwTextureDestroy(s_cl.m_pGlowTexture);
            s_cl.m_pGlowTexture = nullptr;
        };
        CEnhancedGraphics::Log("LIGHTING floor glow texture %s", (s_cl.m_pGlowTexture ? "ready" : "FAILED"));
    };


    enum RAMPSHAPE
    {
        RAMP_RIM = 0,
        RAMP_LIGHT,
    };


    /* ramps follow TMNT2's toon gradients: u = 0 is the shadow side, u = 1 the lit side */
    RwTexture* GetRamp(RAMPSHAPE shape, const float afColor[3], float fWidth)
    {
        uint32 r = static_cast<uint32>(Clamp01(afColor[0]) * 31.0f + 0.5f);
        uint32 g = static_cast<uint32>(Clamp01(afColor[1]) * 31.0f + 0.5f);
        uint32 b = static_cast<uint32>(Clamp01(afColor[2]) * 31.0f + 0.5f);
        uint32 w = static_cast<uint32>(Clamp01(fWidth) * 63.0f + 0.5f);
        uint32 key = (static_cast<uint32>(shape) << 24) | (w << 15) | (r << 10) | (g << 5) | b;

        int iFree = -1, iOld = 0;
        for (int i = 0; i < RAMP_MAX; ++i)
        {
            RAMP& ramp = s_cl.m_aRamp[i];
            if (ramp.m_pTexture && (ramp.m_uKey == key))
            {
                ramp.m_uLastUse = s_cl.m_uFrame;
                return ramp.m_pTexture;
            };
            if (!ramp.m_pTexture && (iFree < 0))
                iFree = i;
            if (s_cl.m_aRamp[i].m_uLastUse < s_cl.m_aRamp[iOld].m_uLastUse)
                iOld = i;
        };

        int slot = (iFree >= 0) ? iFree : iOld;
        RAMP& ramp = s_cl.m_aRamp[slot];
        if (!ramp.m_pTexture)
        {
            char szName[32];
            std::snprintf(szName, sizeof(szName), "cl_ramp%02d", slot);
            ramp.m_pTexture = CreateTexture(16, 1, szName, rwTEXTUREADDRESSCLAMP);
            if (!ramp.m_pTexture)
                return nullptr;
        };

        uint8 aPixel[16 * 4];
        for (int i = 0; i < 16; ++i)
        {
            float u = (static_cast<float>(i) + 0.5f) / 16.0f;
            float k = (shape == RAMP_RIM)
                    ? SmoothStep(1.0f - fWidth, 1.0f - fWidth * 0.35f, u)
                    : (SmoothStep(0.42f, 0.60f, u) * 0.85f + u * 0.15f);    /* cel step plus a little fill */
            for (int c = 0; c < 3; ++c)
                aPixel[i * 4 + c] = static_cast<uint8>(Clamp01(afColor[c] * k) * 255.0f + 0.5f);
            aPixel[i * 4 + 3] = 255;
        };

        ramp.m_uKey = key;
        ramp.m_uLastUse = s_cl.m_uFrame;
        UploadRGBA(ramp.m_pTexture, aPixel, 16, 1);
        return ramp.m_pTexture;
    };


    void DestroyTextures(void)
    {
        for (int i = 0; i < RAMP_MAX; ++i)
        {
            if (s_cl.m_aRamp[i].m_pTexture)
                RwTextureDestroy(s_cl.m_aRamp[i].m_pTexture);
            s_cl.m_aRamp[i].m_pTexture = nullptr;
        };

        if (s_cl.m_pGlowTexture)
            RwTextureDestroy(s_cl.m_pGlowTexture);
        s_cl.m_pGlowTexture = nullptr;
    };


    /*=====================================================================
     *  stage mood
     *===================================================================*/

    struct PRELITSUM
    {
        double m_ad[3];
        double m_dCount;
    };


    RpWorldSector* PrelitCallback(RpWorldSector* pSector, void* pData)
    {
        PRELITSUM& sum = *static_cast<PRELITSUM*>(pData);
        if (!pSector->preLitLum || (pSector->numVertices <= 0))
            return pSector;

        int step = (pSector->numVertices > 4096) ? (pSector->numVertices / 4096) : 1;
        for (int i = 0; i < pSector->numVertices; i += step)
        {
            const RwRGBA& c = pSector->preLitLum[i];
            sum.m_ad[0] += c.red;
            sum.m_ad[1] += c.green;
            sum.m_ad[2] += c.blue;
            sum.m_dCount += 1.0;
        };
        return pSector;
    };


    void SetMood(const char* pszName, const float afRim[3], const float afRay[3], const float afTint[3], float fRayScale)
    {
        std::snprintf(s_cl.m_mood.m_szName, sizeof(s_cl.m_mood.m_szName), "%s", pszName);
        for (int c = 0; c < 3; ++c)
        {
            s_cl.m_mood.m_afRim[c] = afRim[c];
            s_cl.m_mood.m_afRay[c] = afRay[c];
            s_cl.m_mood.m_afTint[c] = afTint[c];
        };
        s_cl.m_mood.m_fRayScale = fRayScale;
    };


    void BuildMood(const char* pszStage)
    {
        /* auto: the hue of the stage's own baked (prelit) lighting */
        PRELITSUM sum = {};
        if (s_cl.m_pWorld)
            RpWorldForAllWorldSectors(s_cl.m_pWorld, PrelitCallback, &sum);

        float avg[3] = { 0.6f, 0.6f, 0.6f };
        if (sum.m_dCount > 0.0)
        {
            for (int c = 0; c < 3; ++c)
                avg[c] = static_cast<float>(sum.m_ad[c] / sum.m_dCount / 255.0);
        };

        float mx = avg[0];
        mx = (avg[1] > mx) ? avg[1] : mx;
        mx = (avg[2] > mx) ? avg[2] : mx;
        mx = (mx > 0.01f) ? mx : 0.01f;
        float hue[3] = { avg[0] / mx, avg[1] / mx, avg[2] / mx };
        float luma = 0.299f * hue[0] + 0.587f * hue[1] + 0.114f * hue[2];

        float rim[3], ray[3], tint[3];
        for (int c = 0; c < 3; ++c)
        {
            float boosted = 1.0f + (hue[c] - 1.0f) * 2.2f;          /* exaggerate the stage hue for the rim */
            rim[c]  = Clamp01(0.25f + 0.75f * boosted);
            ray[c]  = Clamp01(1.0f + (hue[c] - 1.0f) * 1.2f);
            tint[c] = hue[c] / ((luma > 0.05f) ? luma : 0.05f);
        };

        const char* pszTone = ((hue[0] - hue[2]) > 0.08f) ? "warm" : (((hue[2] - hue[0]) > 0.08f) ? "cool" : "neutral");
        char szName[32];
        std::snprintf(szName, sizeof(szName), "Auto (%s)", pszTone);
        SetMood(szName, rim, ray, tint, 1.0f);

        /* hand-tuned stages */
        const char* s = (pszStage ? pszStage : "");
        if (std::strncmp(s, "m60x", 4) == 0)
        {
            const float aRim[3]  = { 0.55f, 0.85f, 1.00f };
            const float aRay[3]  = { 1.00f, 0.93f, 0.80f };
            const float aTint[3] = { 0.97f, 1.00f, 1.04f };
            SetMood("Battle Nexus (cool day)", aRim, aRay, aTint, 1.2f);
        }
        else if ((std::strncmp(s, "m41n", 4) == 0) || (std::strncmp(s, "m42n", 4) == 0))
        {
            const float aRim[3]  = { 1.00f, 0.62f, 0.30f };
            const float aRay[3]  = { 1.00f, 0.75f, 0.45f };
            const float aTint[3] = { 1.05f, 0.98f, 0.90f };
            SetMood("Sewer (sodium)", aRim, aRay, aTint, 0.6f);
        };

        CEnhancedGraphics::Log("LIGHTING stage=%s prelit_avg=(%.2f %.2f %.2f) mood=\"%s\" rim=(%.2f %.2f %.2f) rays=(%.2f %.2f %.2f)x%.1f tint=(%.2f %.2f %.2f)",
                               s, avg[0], avg[1], avg[2], s_cl.m_mood.m_szName,
                               s_cl.m_mood.m_afRim[0], s_cl.m_mood.m_afRim[1], s_cl.m_mood.m_afRim[2],
                               s_cl.m_mood.m_afRay[0], s_cl.m_mood.m_afRay[1], s_cl.m_mood.m_afRay[2], s_cl.m_mood.m_fRayScale,
                               s_cl.m_mood.m_afTint[0], s_cl.m_mood.m_afTint[1], s_cl.m_mood.m_afTint[2]);
    };


    /*=====================================================================
     *  lights
     *===================================================================*/

    const EFFECTRULE* FindRule(const char* pszName)
    {
        char szLower[64];
        size_t i = 0;
        for (; pszName[i] && (i < sizeof(szLower) - 1); ++i)
            szLower[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(pszName[i])));
        szLower[i] = '\0';

        for (size_t r = 0; r < COUNT_OF(s_aRule); ++r)
        {
            if (std::strstr(szLower, s_aRule[r].m_pszMatch))
                return &s_aRule[r];
        };
        return nullptr;
    };


    float Envelope(const LIGHT& l)
    {
        const EFFECTRULE& r = *l.m_pRule;
        float e;
        if (r.m_bFollow)
        {
            e = Clamp01(l.m_fAge / 0.15f) * l.m_fFade;
        }
        else
        {
            float t = Clamp01(l.m_fAge / r.m_fLife);
            float attack = Clamp01(l.m_fAge / 0.03f);
            e = attack * (1.0f - t) * (1.0f - t);
        };

        if (r.m_fFlicker > 0.0f)
        {
            float p = l.m_fPhase + s_cl.m_fTime;
            float n = 0.5f * std::sin(p * 17.0f) + 0.3f * std::sin(p * 31.0f + 1.3f) + 0.2f * std::sin(p * 7.0f + 2.1f);
            e *= 1.0f + r.m_fFlicker * 0.5f * n;
        };
        return (e > 0.0f) ? e : 0.0f;
    };


    void SetLightTravel(RwFrame* pFrame, const RwV3d& vTravel)
    {
        RwMatrix* pMatrix = RwFrameGetMatrix(pFrame);
        RwV3d at = vTravel;
        RwV3dNormalize(&at, &at);
        RwV3d upHint = { 0.0f, 1.0f, 0.0f };
        if (std::fabs(at.y) > 0.95f)
            upHint = { 1.0f, 0.0f, 0.0f };

        RwV3d right, up;
        RwV3dCrossProduct(&right, &upHint, &at);
        RwV3dNormalize(&right, &right);
        RwV3dCrossProduct(&up, &at, &right);

        pMatrix->right = right;
        pMatrix->up = up;
        pMatrix->at = at;
        RwMatrixUpdate(pMatrix);
        RwFrameUpdateObjects(pFrame);
        RwFrameGetLTM(pFrame);
    };
};


/*=========================================================================
 *  public
 *=======================================================================*/

/*static*/ void CCoolLighting::Initialize(void)
{
    std::memset(&s_cl, 0, sizeof(s_cl));
    Defaults();
    s_cl.m_bAvailable = CPCModFeatures::IsCoolLightingEnabled();
    if (!s_cl.m_bAvailable)
        return;

    CEnhancedGraphics::Log("TMNT2 Cool Lighting v1.0.0 (feature cool-lighting): F11 = ON/OFF, Ctrl+F11 = reload TMNT2_lighting.ini");
    LoadIni();
};


/*static*/ void CCoolLighting::Terminate(void)
{
    DestroyTextures();
};


/*static*/ bool CCoolLighting::IsAvailable(void)
{
    return s_cl.m_bAvailable;
};


/*static*/ bool CCoolLighting::IsOn(void)
{
    return s_cl.m_bAvailable && s_cl.m_bOn;
};


/*static*/ void CCoolLighting::SetOn(bool bOn)
{
    if (!s_cl.m_bAvailable || (s_cl.m_bOn == bOn))
        return;

    s_cl.m_bOn = bOn;
    CEnhancedGraphics::Log("LIGHTING %s", (bOn ? "ON" : "OFF"));
};


/*static*/ void CCoolLighting::FrameBegin(float dt)
{
    if (!s_cl.m_bAvailable)
        return;

    ++s_cl.m_uFrame;
    dt = (dt < 0.0f) ? 0.0f : ((dt > 0.1f) ? 0.1f : dt);
    s_cl.m_fTime += dt;

    if (CPCSpecific::IsKeyTrigger(DIK_F11))
    {
        bool bCtrl = CPCSpecific::IsKeyDown(DIK_LCONTROL) || CPCSpecific::IsKeyDown(DIK_RCONTROL);
        if (bCtrl)
        {
            bool bOn = s_cl.m_bOn;
            LoadIni();
            s_cl.m_bOn = bOn;
            CEnhancedGraphics::Log("LIGHTING reload");
        }
        else
        {
            SetOn(!s_cl.m_bOn);
        };
    };

    static float s_fNextReport = 10.0f;
    if (s_cl.m_fTime >= s_fNextReport)
    {
        s_fNextReport = s_cl.m_fTime + 10.0f;
        if (s_cl.m_bStage)
            CEnhancedGraphics::Log("LIGHTING %s effect_lights now=%d seen=%d mood=\"%s\"",
                                   (s_cl.m_bOn ? "ON" : "OFF"), CCoolLighting::GetActiveLightCount(), s_cl.m_nLightsSeen, s_cl.m_mood.m_szName);
    };

    for (int i = 0; i < LIGHT_MAX; ++i)
    {
        LIGHT& l = s_cl.m_aLight[i];
        if (!l.m_bUsed)
            continue;

        if (l.m_bPending)
        {
            /* a traced effect: dark until it has run a few frames and moved
               itself to its tracer, then lit from there */
            l.m_fAge += dt;
            l.m_fNow = 0.0f;
            if (l.m_fAge < 0.05f)
                continue;
            RwV3d vPos = l.m_vPos;
            if (!CEffectManager::GetEffectPosition(l.m_hEffect, &vPos) || CEffectManager::IsEnd(l.m_hEffect))
            {
                l.m_bUsed = false;
                continue;
            };
            l.m_vPos = vPos;
            l.m_bPending = false;
            l.m_fAge = 0.0f;
        };

        l.m_fAge += dt;
        if (l.m_pRule->m_bFollow)
        {
            RwV3d vPos = l.m_vPos;
            bool bAlive = (l.m_fFade >= 1.0f) && (l.m_fAge <= 600.0f) &&
                          CEffectManager::GetEffectPosition(l.m_hEffect, &vPos) && !CEffectManager::IsEnd(l.m_hEffect);
            if (bAlive)
                l.m_vPos = vPos;
            else
                l.m_fFade -= dt / 0.15f;
            if (l.m_fFade <= 0.0f)
            {
                l.m_bUsed = false;
                continue;
            };
        }
        else if (l.m_fAge >= l.m_pRule->m_fLife)
        {
            l.m_bUsed = false;
            continue;
        };

        l.m_fNow = l.m_pRule->m_fIntensity * Val(KEY_EFFECTINTENSITY) * Envelope(l);
    };
};


/*static*/ void CCoolLighting::OnStageLoaded(void* pRpWorld, void* pDirectionalLight, const char* pszStageName)
{
    if (!s_cl.m_bAvailable)
        return;

    s_cl.m_pWorld = static_cast<RpWorld*>(pRpWorld);
    s_cl.m_pDirLight = static_cast<RpLight*>(pDirectionalLight);
    s_cl.m_bStage = true;
    std::memset(s_cl.m_aLight, 0, sizeof(s_cl.m_aLight));
    BuildMood(pszStageName);
    CreateGlowTexture();
};


/*static*/ void CCoolLighting::OnStageUnloaded(void)
{
    s_cl.m_pWorld = nullptr;
    s_cl.m_pDirLight = nullptr;
    s_cl.m_bStage = false;
    std::memset(s_cl.m_aLight, 0, sizeof(s_cl.m_aLight));
};


/*static*/ void CCoolLighting::OnEffectPlay(const char* pszName, const void* pvPosition, unsigned int hEffect, bool bTrace)
{
    if (!s_cl.m_bAvailable || !s_cl.m_bStage || !pszName || !pvPosition || (hEffect == 0))
        return;

    const EFFECTRULE* pRule = FindRule(pszName);
    if (!pRule)
        return;

    /* free slot, else replace the weakest light */
    int slot = -1;
    float fWeakest = 1e30f;
    for (int i = 0; i < LIGHT_MAX; ++i)
    {
        const LIGHT& l = s_cl.m_aLight[i];
        if (!l.m_bUsed)
        {
            slot = i;
            break;
        };
        if (l.m_fNow < fWeakest)
        {
            fWeakest = l.m_fNow;
            slot = i;
        };
    };

    LIGHT& l = s_cl.m_aLight[slot];
    std::memset(&l, 0, sizeof(l));
    l.m_bUsed = true;
    l.m_pRule = pRule;
    l.m_vPos = *static_cast<const RwV3d*>(pvPosition);
    l.m_hEffect = hEffect;
    l.m_fFade = 1.0f;
    l.m_fPhase = static_cast<float>(hEffect % 97u) * 0.37f;
    l.m_fNow = 0.0f;
    l.m_bPending = bTrace;
    ++s_cl.m_nLightsSeen;
};


/*static*/ void CCoolLighting::DrawCharacterLight(CModel* pModel)
{
    if (!IsOn() || !s_cl.m_pDirLight || !pModel || (pModel->GetType() != CModelManager::MODELTYPE_TOON))
        return;

    RpClump* pClump = pModel->GetClump();
    CModelToon* pToon = static_cast<CModelToon*>(pModel);
    RpToonPaint* pPaint = pToon->GetToonPaint();
    RwFrame* pLightFrame = RpLightGetFrame(s_cl.m_pDirLight);
    RwCamera* pCamera = RwCameraGetCurrentCamera();
    if (!pClump || !pPaint || !pLightFrame || !pCamera)
        return;

    RwV3d vCenter;
    pModel->GetPosition(&vCenter);
    vCenter.y += 1.0f;

    /* ---- choose passes: rim + up to two effect lights ---- */
    struct PASS
    {
        RAMPSHAPE   m_shape;
        float       m_afColor[3];
        float       m_fAmount;
        RwV3d       m_vTravel;
    };
    PASS aPass[3];
    int nPass = 0;

    if (On(KEY_RIMLIGHT) && (Val(KEY_RIMINTENSITY) > 0.01f))
    {
        const RwV3d* pCam = &RwFrameGetLTM(RwCameraGetFrame(pCamera))->pos;
        RwV3d toCam = { pCam->x - vCenter.x, 0.0f, pCam->z - vCenter.z };
        float len = std::sqrt(toCam.x * toCam.x + toCam.z * toCam.z);
        if (len > 0.01f)
        {
            PASS& p = aPass[nPass++];
            p.m_shape = RAMP_RIM;
            float moodK = On(KEY_STAGEMOOD) ? 1.0f : 0.0f;
            for (int c = 0; c < 3; ++c)
                p.m_afColor[c] = 0.85f + (s_cl.m_mood.m_afRim[c] - 0.85f) * moodK;
            p.m_fAmount = Val(KEY_RIMINTENSITY);
            /* back light: behind and above the character, shining toward the camera */
            p.m_vTravel = { (toCam.x / len) * 0.8f, -0.6f, (toCam.z / len) * 0.8f };
        };
    };

    if (On(KEY_EFFECTLIGHTS))
    {
        int aiPicked[2] = { -1, -1 };
        for (int pick = 0; pick < 2; ++pick)
        {
            int best = -1;
            float bestAmount = 0.03f;
            for (int i = 0; i < LIGHT_MAX; ++i)
            {
                const LIGHT& l = s_cl.m_aLight[i];
                if (!l.m_bUsed || (l.m_fNow <= 0.0f) || (i == aiPicked[0]))
                    continue;

                RwV3d d = { l.m_vPos.x - vCenter.x, l.m_vPos.y - vCenter.y, l.m_vPos.z - vCenter.z };
                float dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
                float a = 1.0f - Clamp01(dist / l.m_pRule->m_fRadius);
                float amount = l.m_fNow * a * a;
                if (amount > bestAmount)
                {
                    best = i;
                    bestAmount = amount;
                };
            };

            if (best < 0)
                break;

            aiPicked[pick] = best;
            const LIGHT& l = s_cl.m_aLight[best];
            PASS& p = aPass[nPass++];
            p.m_shape = RAMP_LIGHT;
            for (int c = 0; c < 3; ++c)
                p.m_afColor[c] = l.m_pRule->m_afColor[c];
            p.m_fAmount = bestAmount;
            p.m_vTravel = { vCenter.x - l.m_vPos.x, vCenter.y - l.m_vPos.y, vCenter.z - l.m_vPos.z };
            if ((p.m_vTravel.x * p.m_vTravel.x + p.m_vTravel.y * p.m_vTravel.y + p.m_vTravel.z * p.m_vTravel.z) < 1e-4f)
                p.m_vTravel = { 0.0f, -1.0f, 0.0f };
        };
    };

    if (nPass == 0)
        return;

    /* ---- draw ---- */
    RwMatrix matSaved = *RwFrameGetMatrix(pLightFrame);
    RwTexture* pGradientSaved = RpToonPaintGetGradientTexture(pPaint);
    RpToonInk* pInk = pToon->GetToonInk();
    float fInkSaved = (pInk ? RpToonInkGetOverallThickness(pInk) : 0.0f);
    if (pInk)
        RpToonInkSetOverallThickness(pInk, 0.0f);

    {
        CRenderStateStack rs;
        rs.Set(rwRENDERSTATEZTESTENABLE, true);
        rs.Set(rwRENDERSTATEZWRITEENABLE, false);
        rs.Set(rwRENDERSTATEFOGENABLE, false);
        rs.Set(rwRENDERSTATEVERTEXALPHAENABLE, true);
        rs.Set(rwRENDERSTATESRCBLEND, rwBLENDONE);
        rs.Set(rwRENDERSTATEDESTBLEND, rwBLENDONE);
        rs.Set(rwRENDERSTATECULLMODE, rwCULLMODECULLNONE);

#if defined(TMNT2_RWDRV_D3D9)
        /* The extra pass reaches a slightly different depth than the main one (measured: with a
         * plain LESSEQUAL test it was rejected almost everywhere), so pull it forward a hair. */
        RwUInt32 uPrevBias = 0, uPrevSlope = 0;
        RwD3D9GetRenderState(D3DRS_DEPTHBIAS, &uPrevBias);
        RwD3D9GetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, &uPrevSlope);
        uPrevBias = (uPrevBias == 0xFFFFFFFFu) ? 0u : uPrevBias;      /* "never set" in RW's cache = D3D default 0 */
        uPrevSlope = (uPrevSlope == 0xFFFFFFFFu) ? 0u : uPrevSlope;
        float fBias = -0.0003f, fSlope = -1.0f;
        RwUInt32 uBias, uSlope;
        std::memcpy(&uBias, &fBias, 4);
        std::memcpy(&uSlope, &fSlope, 4);
        RwD3D9SetRenderState(D3DRS_DEPTHBIAS, uBias);
        RwD3D9SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, uSlope);
#endif /* defined(TMNT2_RWDRV_D3D9) */

        for (int i = 0; i < nPass; ++i)
        {
            const PASS& p = aPass[i];
            RwTexture* pRamp = GetRamp(p.m_shape, p.m_afColor, Val(KEY_RIMWIDTH));
            if (!pRamp)
                continue;

            RpToonPaintSetGradientTexture(pPaint, pRamp);
            SetLightTravel(pLightFrame, p.m_vTravel);

            /* material alpha below 255 keeps RenderWare from switching blending off for opaque meshes */
            float amount = Clamp01(p.m_fAmount);
            uint8 v = static_cast<uint8>(amount * 255.0f + 0.5f);
            RwRGBA color = { v, v, v, 0xFE };
            pModel->ReplaceMaterialColor(color);
            RpClumpRender(pClump);
        };

#if defined(TMNT2_RWDRV_D3D9)
        RwD3D9SetRenderState(D3DRS_DEPTHBIAS, uPrevBias);
        RwD3D9SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, uPrevSlope);
#endif /* defined(TMNT2_RWDRV_D3D9) */
    };

    pModel->ReplaceMaterialColor(pModel->GetColor());
    RpToonPaintSetGradientTexture(pPaint, pGradientSaved);
    if (pInk)
        RpToonInkSetOverallThickness(pInk, fInkSaved);
    *RwFrameGetMatrix(pLightFrame) = matSaved;
    RwFrameUpdateObjects(pLightFrame);
    RwFrameGetLTM(pLightFrame);
};


/*static*/ void CCoolLighting::DrawFloorGlow(void)
{
    if (!IsOn() || !On(KEY_EFFECTLIGHTS) || (Val(KEY_FLOORGLOW) <= 0.01f) || !s_cl.m_pGlowTexture)
        return;

    RwIm3DVertex aVertex[LIGHT_MAX * 4];
    RwImVertexIndex aIndex[LIGHT_MAX * 6];
    int nQuad = 0;

    for (int i = 0; i < LIGHT_MAX; ++i)
    {
        const LIGHT& l = s_cl.m_aLight[i];
        if (!l.m_bUsed || (l.m_fNow <= 0.02f))
            continue;

        float fGround = CWorldMap::GetMapHeight(&l.m_vPos);
        float fAbove = l.m_vPos.y - fGround;
        float r = l.m_pRule->m_fRadius;
        if ((fAbove < -1.0f) || (fAbove > r))
            continue;

        float k = l.m_fNow * Val(KEY_FLOORGLOW) * (1.0f - Clamp01(fAbove / r)) * 0.40f;
        if (k <= 0.01f)
            continue;

        float size = r * 0.7f;
        float y = fGround + 0.06f;
        RwRGBA col;
        col.red   = static_cast<RwUInt8>(Clamp01(l.m_pRule->m_afColor[0] * k) * 255.0f);
        col.green = static_cast<RwUInt8>(Clamp01(l.m_pRule->m_afColor[1] * k) * 255.0f);
        col.blue  = static_cast<RwUInt8>(Clamp01(l.m_pRule->m_afColor[2] * k) * 255.0f);
        col.alpha = 255;

        const float aU[4] = { 0.0f, 1.0f, 0.0f, 1.0f };
        const float aV[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
        const float aX[4] = { -size, size, -size, size };
        const float aZ[4] = { -size, -size, size, size };
        for (int v = 0; v < 4; ++v)
        {
            RwIm3DVertex& vtx = aVertex[nQuad * 4 + v];
            RwIm3DVertexSetPos(&vtx, l.m_vPos.x + aX[v], y, l.m_vPos.z + aZ[v]);
            RwIm3DVertexSetNormal(&vtx, 0.0f, 1.0f, 0.0f);
            RwIm3DVertexSetU(&vtx, aU[v]);
            RwIm3DVertexSetV(&vtx, aV[v]);
            RwIm3DVertexSetRGBA(&vtx, col.red, col.green, col.blue, col.alpha);
        };

        RwImVertexIndex base = static_cast<RwImVertexIndex>(nQuad * 4);
        RwImVertexIndex* pIdx = &aIndex[nQuad * 6];
        pIdx[0] = base; pIdx[1] = base + 1; pIdx[2] = base + 2;
        pIdx[3] = base + 1; pIdx[4] = base + 3; pIdx[5] = base + 2;
        ++nQuad;
    };

    if (nQuad == 0)
        return;

    CRenderStateStack rs;
    rs.Set(rwRENDERSTATEZTESTENABLE, true);
    rs.Set(rwRENDERSTATEZWRITEENABLE, false);
    rs.Set(rwRENDERSTATEFOGENABLE, false);
    rs.Set(rwRENDERSTATEVERTEXALPHAENABLE, true);
    rs.Set(rwRENDERSTATESRCBLEND, rwBLENDONE);
    rs.Set(rwRENDERSTATEDESTBLEND, rwBLENDONE);
    rs.Set(rwRENDERSTATECULLMODE, rwCULLMODECULLNONE);
    rs.Set(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(s_cl.m_pGlowTexture));
    rs.Set(rwRENDERSTATETEXTUREFILTER, rwFILTERLINEAR);
    rs.Set(rwRENDERSTATETEXTUREADDRESS, rwTEXTUREADDRESSCLAMP);

    if (RwIm3DTransform(aVertex, static_cast<RwUInt32>(nQuad * 4), nullptr, rwIM3D_VERTEXUV | rwIM3D_VERTEXRGBA))
    {
        RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, aIndex, nQuad * 6);
        RwIm3DEnd();
    };
};


/*static*/ bool CCoolLighting::GetPostParams(POSTPARAMS* pParams)
{
    std::memset(pParams, 0, sizeof(*pParams));
    if (!IsOn() || !s_cl.m_bStage)
        return false;

    float moodK = On(KEY_STAGEMOOD) ? Val(KEY_MOODSTRENGTH) : 0.0f;

    pParams->m_bRays = On(KEY_GODRAYS) && (Val(KEY_GODRAYINTENSITY) > 0.01f) && s_cl.m_pDirLight;
    if (pParams->m_bRays)
    {
        const RwV3d* pAt = RwMatrixGetAt(RwFrameGetLTM(RpLightGetFrame(s_cl.m_pDirLight)));
        pParams->m_afToSun[0] = -pAt->x;
        pParams->m_afToSun[1] = -pAt->y;
        pParams->m_afToSun[2] = -pAt->z;
        pParams->m_fRayIntensity = Val(KEY_GODRAYINTENSITY) * (1.0f + (s_cl.m_mood.m_fRayScale - 1.0f) * Clamp01(moodK));
        pParams->m_fRayLength = Val(KEY_GODRAYLENGTH);
        for (int c = 0; c < 3; ++c)
            pParams->m_afRayColor[c] = 1.0f + (s_cl.m_mood.m_afRay[c] - 1.0f) * Clamp01(moodK);
    };

    pParams->m_bTone = On(KEY_TONEMAP);
    pParams->m_fToneStrength = Val(KEY_TONESTRENGTH);
    pParams->m_fExposure = Val(KEY_EXPOSURE);
    pParams->m_bAdapt = On(KEY_EYEADAPTATION);
    pParams->m_fAdaptStrength = Val(KEY_ADAPTSTRENGTH);
    for (int c = 0; c < 3; ++c)
        pParams->m_afMoodTint[c] = s_cl.m_mood.m_afTint[c];
    pParams->m_fMoodStrength = 0.10f * moodK;

    return pParams->m_bRays || pParams->m_bTone || (pParams->m_fMoodStrength > 0.0f);
};


/*static*/ const char* CCoolLighting::GetKeyName(int key) { return ((key >= 0) && (key < KEY_NUM)) ? s_aKey[key].m_pszName : ""; };
/*static*/ bool  CCoolLighting::IsKeyBool(int key)       { return ((key >= 0) && (key < KEY_NUM)) && s_aKey[key].m_bBool; };
/*static*/ float CCoolLighting::GetKeyMin(int key)       { return ((key >= 0) && (key < KEY_NUM)) ? s_aKey[key].m_fMin : 0.0f; };
/*static*/ float CCoolLighting::GetKeyMax(int key)       { return ((key >= 0) && (key < KEY_NUM)) ? s_aKey[key].m_fMax : 1.0f; };
/*static*/ float CCoolLighting::GetKeyDefault(int key)   { return ((key >= 0) && (key < KEY_NUM)) ? s_aKey[key].m_fDefault : 0.0f; };
/*static*/ float CCoolLighting::GetKeyValue(int key)     { return ((key >= 0) && (key < KEY_NUM)) ? s_cl.m_afValue[key] : 0.0f; };
/*static*/ bool  CCoolLighting::IsKeyEdited(int key)     { return ((key >= 0) && (key < KEY_NUM)) && s_cl.m_abEdited[key]; };


/*static*/ void CCoolLighting::SetKeyValue(int key, float fValue)
{
    if ((key < 0) || (key >= KEY_NUM))
        return;

    const KEYDEF& k = s_aKey[key];
    fValue = k.m_bBool ? ((fValue != 0.0f) ? 1.0f : 0.0f)
                       : ((fValue < k.m_fMin) ? k.m_fMin : ((fValue > k.m_fMax) ? k.m_fMax : fValue));
    s_cl.m_afValue[key] = fValue;
    s_cl.m_abEdited[key] = (std::fabs(fValue - k.m_fDefault) > 1e-4f);
};


/*static*/ void CCoolLighting::ResetKey(int key)
{
    if ((key >= 0) && (key < KEY_NUM))
        SetKeyValue(key, s_aKey[key].m_fDefault);
};


/*static*/ void CCoolLighting::ResetAll(void)
{
    Defaults();
};


/*static*/ bool CCoolLighting::SaveIni(void)
{
    wchar_t wszPath[MAX_PATH];
    if (!BuildPath(wszPath, MAX_PATH, L"TMNT2_lighting.ini"))
        return false;

    FILE* pFile = nullptr;
    if ((_wfopen_s(&pFile, wszPath, L"wb") != 0) || !pFile)
    {
        CEnhancedGraphics::Log("LIGHTING save FAILED: TMNT2_lighting.ini could not be written");
        return false;
    };

    std::fprintf(pFile, "; TMNT2 Cool Lighting v1.0 settings (saved from Debug Tools > LIGHTING)\r\n");
    std::fprintf(pFile, "; F11 = ON / OFF, Ctrl+F11 = reload this file\r\n\r\n[Lighting]\r\n");
    std::fprintf(pFile, "StartOn=%d\r\n", (s_cl.m_bOn ? 1 : 0));
    for (int i = 0; i < KEY_NUM; ++i)
    {
        if (s_aKey[i].m_bBool)
            std::fprintf(pFile, "%s=%d\r\n", s_aKey[i].m_pszName, (s_cl.m_afValue[i] != 0.0f) ? 1 : 0);
        else
            std::fprintf(pFile, "%s=%.2f\r\n", s_aKey[i].m_pszName, s_cl.m_afValue[i]);
    };

    bool bOK = (std::fclose(pFile) == 0);
    CEnhancedGraphics::Log("LIGHTING saved TMNT2_lighting.ini");
    return bOK;
};


/*static*/ void CCoolLighting::ReloadIni(void)
{
    bool bOn = s_cl.m_bOn;
    LoadIni();
    s_cl.m_bOn = bOn;
};


/*static*/ int CCoolLighting::GetActiveLightCount(void)
{
    int n = 0;
    for (int i = 0; i < LIGHT_MAX; ++i)
        n += (s_cl.m_aLight[i].m_bUsed && (s_cl.m_aLight[i].m_fNow > 0.02f)) ? 1 : 0;
    return n;
};


/*static*/ int CCoolLighting::GetLightsSeen(void)
{
    return s_cl.m_nLightsSeen;
};


/*static*/ const char* CCoolLighting::GetMoodName(void)
{
    return s_cl.m_bStage ? s_cl.m_mood.m_szName : "(no stage)";
};


/*static*/ void CCoolLighting::GetMoodColor(float afRim[3])
{
    for (int c = 0; c < 3; ++c)
        afRim[c] = s_cl.m_mood.m_afRim[c];
};


#else /* defined(TARGET_PC) */

/*static*/ void CCoolLighting::Initialize(void) {};
/*static*/ void CCoolLighting::Terminate(void) {};
/*static*/ bool CCoolLighting::IsAvailable(void) { return false; };
/*static*/ bool CCoolLighting::IsOn(void) { return false; };
/*static*/ void CCoolLighting::SetOn(bool) {};
/*static*/ void CCoolLighting::FrameBegin(float) {};
/*static*/ void CCoolLighting::OnStageLoaded(void*, void*, const char*) {};
/*static*/ void CCoolLighting::OnStageUnloaded(void) {};
/*static*/ void CCoolLighting::OnEffectPlay(const char*, const void*, unsigned int, bool) {};
/*static*/ void CCoolLighting::DrawCharacterLight(CModel*) {};
/*static*/ void CCoolLighting::DrawFloorGlow(void) {};
/*static*/ bool CCoolLighting::GetPostParams(POSTPARAMS*) { return false; };
/*static*/ const char* CCoolLighting::GetKeyName(int) { return ""; };
/*static*/ bool  CCoolLighting::IsKeyBool(int) { return false; };
/*static*/ float CCoolLighting::GetKeyMin(int) { return 0.0f; };
/*static*/ float CCoolLighting::GetKeyMax(int) { return 1.0f; };
/*static*/ float CCoolLighting::GetKeyDefault(int) { return 0.0f; };
/*static*/ float CCoolLighting::GetKeyValue(int) { return 0.0f; };
/*static*/ void  CCoolLighting::SetKeyValue(int, float) {};
/*static*/ bool  CCoolLighting::IsKeyEdited(int) { return false; };
/*static*/ void  CCoolLighting::ResetKey(int) {};
/*static*/ void  CCoolLighting::ResetAll(void) {};
/*static*/ bool  CCoolLighting::SaveIni(void) { return false; };
/*static*/ void  CCoolLighting::ReloadIni(void) {};
/*static*/ int   CCoolLighting::GetActiveLightCount(void) { return 0; };
/*static*/ int   CCoolLighting::GetLightsSeen(void) { return 0; };
/*static*/ const char* CCoolLighting::GetMoodName(void) { return ""; };
/*static*/ void  CCoolLighting::GetMoodColor(float afRim[3]) { afRim[0] = afRim[1] = afRim[2] = 1.0f; };

#endif /* defined(TARGET_PC) */
