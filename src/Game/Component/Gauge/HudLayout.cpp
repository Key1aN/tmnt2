#include "HudLayout.hpp"

#include "System/Common/Screen.hpp"

#if defined(TARGET_PC)
#include "System/PC/PCModFeatures.hpp"
#include "System/PC/PCCrashReporter.hpp"
#include <Windows.h>
#endif /* defined(TARGET_PC) */

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
    struct BOUNDS
    {
        bool  m_bValid;
        float m_x0, m_y0, m_x1, m_y1;
    };

    struct ANCHOR_PIVOT
    {
        const char* m_pszName;
        float       m_vx;
        float       m_vy;
        float       m_sx;   // fraction of screenW (0, 0.5, 1)
        float       m_sy;   // fraction of screenH (0, 1)
    };

    static const ANCHOR_PIVOT s_aAnchors[CHudLayout::ANCHOR_NUM] =
    {
        { "Top-Left",      -320.0f, -240.0f, 0.0f, 0.0f },
        { "Top-Center",       0.0f, -240.0f, 0.5f, 0.0f },
        { "Top-Right",      320.0f, -240.0f, 1.0f, 0.0f },
        { "Bottom-Left",   -320.0f,  240.0f, 0.0f, 1.0f },
        { "Bottom-Center",    0.0f,  240.0f, 0.5f, 1.0f },
        { "Bottom-Right",   320.0f,  240.0f, 1.0f, 1.0f },
    };

    static const char* s_apszElemName[CHudLayout::ELEM_NUM] =
    {
        "Player HP",
        "Shuriken / Status",
        "Boss HP",
        "Posture Bar",
        "Combo Break Bar",
    };

    static const char* s_apszElemSlug[CHudLayout::ELEM_NUM] =
    {
        "player_hp",
        "shuriken_status",
        "boss_hp",
        "posture",
        "combo_break",
    };

    // Pure POD static state (zero non-trivial constructors).
    static bool                s_bInitialized = false;
    static bool                s_bEnabled = true;
    static bool                s_bEditorOpen = false;
    static bool                s_bEditorPause = true;
    static CHudLayout::ELEMENT s_selected = CHudLayout::ELEM_PLAYER_HP;
    static CHudLayout::ELEMENT s_scopeStack[8];
    static int32               s_scopeDepth = 0;
    static CHudLayout::CONFIG  s_aConfig[CHudLayout::ELEM_NUM];
    static BOUNDS              s_aBounds[CHudLayout::ELEM_NUM];

    static float ClampFloat(float v, float lo, float hi)
    {
        if (v < lo) return lo;
        if (v > hi) return hi;
        return v;
    }

    static bool IsValidElem(CHudLayout::ELEMENT e)
    {
        return (e >= 0) && (e < CHudLayout::ELEM_NUM);
    }

    static void SetDefaultElement(CHudLayout::ELEMENT e)
    {
        CHudLayout::CONFIG& c = s_aConfig[e];
        c.m_bUnstretch = true;
        c.m_bVisible = true;
        c.m_fOffsetX = 0.0f;
        c.m_fOffsetY = 0.0f;
        c.m_fScale = 1.0f;

        switch (e)
        {
        case CHudLayout::ELEM_PLAYER_HP:
            c.m_anchor = CHudLayout::ANCHOR_TOP_LEFT;
            break;
        case CHudLayout::ELEM_SHURIKEN_STATUS:
            c.m_anchor = CHudLayout::ANCHOR_TOP_RIGHT;
            break;
        case CHudLayout::ELEM_BOSS_HP:
            c.m_anchor = CHudLayout::ANCHOR_BOTTOM_CENTER;
            break;
        case CHudLayout::ELEM_POSTURE:
            c.m_anchor = CHudLayout::ANCHOR_BOTTOM_LEFT;
            break;
        case CHudLayout::ELEM_COMBO_BREAK:
            c.m_anchor = CHudLayout::ANCHOR_BOTTOM_LEFT;
            break;
        default:
            c.m_anchor = CHudLayout::ANCHOR_TOP_LEFT;
            break;
        }
    }

    static void GetIniPath(char* outPath, size_t cap)
    {
        if (!outPath || cap == 0)
            return;
#if defined(TARGET_PC)
        DWORD len = GetModuleFileNameA(nullptr, outPath, static_cast<DWORD>(cap));
        if (len > 0 && len < cap)
        {
            char* slash = std::strrchr(outPath, '\\');
            if (slash)
            {
                slash[1] = '\0';
                size_t used = std::strlen(outPath);
                std::snprintf(outPath + used, cap - used, "TMNT2_hud.ini");
                return;
            }
        }
#endif
        std::snprintf(outPath, cap, "TMNT2_hud.ini");
    }

    static bool EqualsIgnoreCase(const char* a, const char* b)
    {
        if (!a || !b)
            return false;
        while (*a && *b)
        {
            if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b)))
                return false;
            ++a;
            ++b;
        }
        return (*a == '\0') && (*b == '\0');
    }
}

/*static*/ void CHudLayout::Initialize(void)
{
    if (s_bInitialized)
        return;

    s_bInitialized = true;
    s_scopeDepth = 0;
    s_bEnabled = true;
    s_bEditorOpen = false;
    s_bEditorPause = true;
    s_selected = ELEM_PLAYER_HP;

    for (int32 i = 0; i < ELEM_NUM; ++i)
    {
        SetDefaultElement(static_cast<ELEMENT>(i));
        s_aBounds[i] = {};
    }

    LoadIni();
}

/*static*/ bool CHudLayout::IsAvailable(void)
{
#if defined(TARGET_PC)
    return CPCModFeatures::IsHudLayoutEnabled() || CPCModFeatures::IsDebugToolsEnabled();
#else
    return false;
#endif
}

/*static*/ bool CHudLayout::IsEnabled(void)
{
    return IsAvailable() && s_bEnabled;
}

/*static*/ void CHudLayout::SetEnabled(bool bEnable)
{
    s_bEnabled = bEnable;
}

/*static*/ void CHudLayout::BeginFrame(void)
{
    s_scopeDepth = 0;
    for (int32 i = 0; i < ELEM_NUM; ++i)
        s_aBounds[i].m_bValid = false;
}

/*static*/ bool CHudLayout::PushScope(ELEMENT elem)
{
    if (!IsValidElem(elem))
        return true;

    if (IsEnabled() && !s_aConfig[elem].m_bVisible && !s_bEditorOpen)
        return false;

    if (s_scopeDepth < static_cast<int32>(COUNT_OF(s_scopeStack)))
        s_scopeStack[s_scopeDepth++] = elem;
    return true;
}

/*static*/ void CHudLayout::PopScope(void)
{
    if (s_scopeDepth > 0)
        --s_scopeDepth;
}

/*static*/ CHudLayout::ELEMENT CHudLayout::GetActiveScope(void)
{
    if (!IsEnabled() || s_scopeDepth <= 0)
        return ELEM_NONE;
    return s_scopeStack[s_scopeDepth - 1];
}

/*static*/ void CHudLayout::TransformVirtualPos(float vx, float vy, float* pOutScreenX, float* pOutScreenY)
{
    const float sw = static_cast<float>(CScreen::Width());
    const float sh = static_cast<float>(CScreen::Height());
    const ELEMENT active = GetActiveScope();

    if (!IsValidElem(active))
    {
        if (pOutScreenX) *pOutScreenX = ((vx + 320.0f) / 640.0f) * sw;
        if (pOutScreenY) *pOutScreenY = ((vy + 240.0f) / 480.0f) * sh;
        return;
    }

    const CONFIG& cfg = s_aConfig[active];
    const int32 ai = static_cast<int32>(ClampFloat(static_cast<float>(cfg.m_anchor), 0.0f, static_cast<float>(ANCHOR_NUM - 1)));
    const ANCHOR_PIVOT& ap = s_aAnchors[ai];

    const float baseScaleX = sw / 640.0f;
    const float baseScaleY = sh / 480.0f;
    const float sx = (cfg.m_bUnstretch ? baseScaleY : baseScaleX) * cfg.m_fScale;
    const float sy = baseScaleY * cfg.m_fScale;

    const float outX = (ap.m_sx * sw) + ((vx - ap.m_vx) * sx) + (cfg.m_fOffsetX * baseScaleY);
    const float outY = (ap.m_sy * sh) + ((vy - ap.m_vy) * sy) + (cfg.m_fOffsetY * baseScaleY);

    if (pOutScreenX) *pOutScreenX = outX;
    if (pOutScreenY) *pOutScreenY = outY;
}

/*static*/ void CHudLayout::TransformVirtualSize(float vw, float vh, float* pOutScreenW, float* pOutScreenH)
{
    const float sw = static_cast<float>(CScreen::Width());
    const float sh = static_cast<float>(CScreen::Height());
    const ELEMENT active = GetActiveScope();

    if (!IsValidElem(active))
    {
        if (pOutScreenW) *pOutScreenW = vw * (sw / 640.0f);
        if (pOutScreenH) *pOutScreenH = vh * (sh / 480.0f);
        return;
    }

    const CONFIG& cfg = s_aConfig[active];
    const float baseScaleX = sw / 640.0f;
    const float baseScaleY = sh / 480.0f;
    const float sx = (cfg.m_bUnstretch ? baseScaleY : baseScaleX) * cfg.m_fScale;
    const float sy = baseScaleY * cfg.m_fScale;

    if (pOutScreenW) *pOutScreenW = vw * sx;
    if (pOutScreenH) *pOutScreenH = vh * sy;
}

/*static*/ void CHudLayout::ComputeCustomElementPos(ELEMENT elem,
                                                    float baseRel4x3X, float baseRel4x3Y,
                                                    float elemW, float elemH,
                                                    float* pOutScreenX, float* pOutScreenY,
                                                    float* pOutScale)
{
    const float sw = static_cast<float>(CScreen::Width());
    const float sh = static_cast<float>(CScreen::Height());
    const float baseScaleY = sh / 480.0f;
    const float baseScaleX = sw / 640.0f;

    if (!IsValidElem(elem) || !IsEnabled())
    {
        if (pOutScreenX) *pOutScreenX = baseRel4x3X * baseScaleY;
        if (pOutScreenY) *pOutScreenY = baseRel4x3Y * baseScaleY;
        if (pOutScale)   *pOutScale = baseScaleY;
        return;
    }

    const CONFIG& cfg = s_aConfig[elem];
    const float sx = (cfg.m_bUnstretch ? baseScaleY : baseScaleX) * cfg.m_fScale;
    const float sy = baseScaleY * cfg.m_fScale;
    const float vx = baseRel4x3X - 320.0f;
    const float vy = baseRel4x3Y - 240.0f;

    (void)elemW;
    (void)elemH;

    const int32 ai = static_cast<int32>(ClampFloat(static_cast<float>(cfg.m_anchor), 0.0f, static_cast<float>(ANCHOR_NUM - 1)));
    const ANCHOR_PIVOT& ap = s_aAnchors[ai];

    if (pOutScreenX) *pOutScreenX = (ap.m_sx * sw) + ((vx - ap.m_vx) * sx) + (cfg.m_fOffsetX * baseScaleY);
    if (pOutScreenY) *pOutScreenY = (ap.m_sy * sh) + ((vy - ap.m_vy) * sy) + (cfg.m_fOffsetY * baseScaleY);
    if (pOutScale)   *pOutScale = sy;
}

/*static*/ void CHudLayout::RecordScreenRect(ELEMENT elem, float x0, float y0, float x1, float y1)
{
    if (!IsValidElem(elem))
        return;

    float minX = (x0 < x1) ? x0 : x1;
    float maxX = (x0 < x1) ? x1 : x0;
    float minY = (y0 < y1) ? y0 : y1;
    float maxY = (y0 < y1) ? y1 : y0;

    BOUNDS& b = s_aBounds[elem];
    if (!b.m_bValid)
    {
        b.m_bValid = true;
        b.m_x0 = minX;
        b.m_y0 = minY;
        b.m_x1 = maxX;
        b.m_y1 = maxY;
    }
    else
    {
        if (minX < b.m_x0) b.m_x0 = minX;
        if (minY < b.m_y0) b.m_y0 = minY;
        if (maxX > b.m_x1) b.m_x1 = maxX;
        if (maxY > b.m_y1) b.m_y1 = maxY;
    }
}

/*static*/ void CHudLayout::RecordActiveScreenPoint(float x, float y)
{
    const ELEMENT active = GetActiveScope();
    if (IsValidElem(active))
        RecordScreenRect(active, x, y, x, y);
}

/*static*/ bool CHudLayout::GetMeasuredBounds(ELEMENT elem, float* px0, float* py0, float* px1, float* py1)
{
    if (!IsValidElem(elem) || !s_aBounds[elem].m_bValid)
        return false;
    if (px0) *px0 = s_aBounds[elem].m_x0;
    if (py0) *py0 = s_aBounds[elem].m_y0;
    if (px1) *px1 = s_aBounds[elem].m_x1;
    if (py1) *py1 = s_aBounds[elem].m_y1;
    return true;
}

/*static*/ void CHudLayout::GetFallbackPreviewRect(ELEMENT elem, float* px0, float* py0, float* px1, float* py1)
{
    float vx0 = -300.0f, vy0 = -220.0f, vx1 = -160.0f, vy1 = -100.0f;
    switch (elem)
    {
    case ELEM_PLAYER_HP:
        vx0 = -295.0f; vy0 = -220.0f; vx1 = -155.0f; vy1 = -90.0f;
        break;
    case ELEM_SHURIKEN_STATUS:
        vx0 = 195.0f; vy0 = -220.0f; vx1 = 305.0f; vy1 = -140.0f;
        break;
    case ELEM_BOSS_HP:
        vx0 = -270.0f; vy0 = 165.0f; vx1 = 270.0f; vy1 = 210.0f;
        break;
    case ELEM_POSTURE:
        vx0 = -298.0f; vy0 = 96.0f; vx1 = -110.0f; vy1 = 112.0f;
        break;
    case ELEM_COMBO_BREAK:
        vx0 = -298.0f; vy0 = 114.0f; vx1 = -110.0f; vy1 = 130.0f;
        break;
    default:
        break;
    }

    ELEMENT saved[8];
    int32 savedDepth = s_scopeDepth;
    for (int32 i = 0; i < savedDepth; ++i)
        saved[i] = s_scopeStack[i];

    s_scopeStack[0] = elem;
    s_scopeDepth = 1;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    TransformVirtualPos(vx0, vy0, &x0, &y0);
    TransformVirtualPos(vx1, vy1, &x1, &y1);

    s_scopeDepth = savedDepth;
    for (int32 i = 0; i < savedDepth; ++i)
        s_scopeStack[i] = saved[i];

    if (px0) *px0 = (x0 < x1) ? x0 : x1;
    if (py0) *py0 = (y0 < y1) ? y0 : y1;
    if (px1) *px1 = (x0 < x1) ? x1 : x0;
    if (py1) *py1 = (y0 < y1) ? y1 : y0;
}

/*static*/ CHudLayout::CONFIG& CHudLayout::Config(ELEMENT elem)
{
    if (!IsValidElem(elem))
        return s_aConfig[0];
    return s_aConfig[elem];
}

/*static*/ const char* CHudLayout::GetElementName(ELEMENT elem)
{
    return IsValidElem(elem) ? s_apszElemName[elem] : "Unknown";
}

/*static*/ const char* CHudLayout::GetElementSlug(ELEMENT elem)
{
    return IsValidElem(elem) ? s_apszElemSlug[elem] : "unknown";
}

/*static*/ const char* CHudLayout::GetAnchorName(ANCHOR anchor)
{
    int32 idx = static_cast<int32>(anchor);
    if (idx < 0 || idx >= ANCHOR_NUM)
        return "Top-Left";
    return s_aAnchors[idx].m_pszName;
}

/*static*/ CHudLayout::ELEMENT CHudLayout::ParseElement(const char* pszName)
{
    if (!pszName || !pszName[0])
        return ELEM_NONE;
    if (EqualsIgnoreCase(pszName, "hp") || EqualsIgnoreCase(pszName, "player_hp") || EqualsIgnoreCase(pszName, "0"))
        return ELEM_PLAYER_HP;
    if (EqualsIgnoreCase(pszName, "status") || EqualsIgnoreCase(pszName, "shuriken") || EqualsIgnoreCase(pszName, "shuriken_status") || EqualsIgnoreCase(pszName, "1"))
        return ELEM_SHURIKEN_STATUS;
    if (EqualsIgnoreCase(pszName, "boss") || EqualsIgnoreCase(pszName, "boss_hp") || EqualsIgnoreCase(pszName, "2"))
        return ELEM_BOSS_HP;
    if (EqualsIgnoreCase(pszName, "posture") || EqualsIgnoreCase(pszName, "3"))
        return ELEM_POSTURE;
    if (EqualsIgnoreCase(pszName, "break") || EqualsIgnoreCase(pszName, "combo_break") || EqualsIgnoreCase(pszName, "combobreak") || EqualsIgnoreCase(pszName, "4"))
        return ELEM_COMBO_BREAK;
    return ELEM_NONE;
}

/*static*/ CHudLayout::ANCHOR CHudLayout::ParseAnchor(const char* pszName, ANCHOR fallback)
{
    if (!pszName || !pszName[0])
        return fallback;
    if (EqualsIgnoreCase(pszName, "top-left") || EqualsIgnoreCase(pszName, "tl") || EqualsIgnoreCase(pszName, "0")) return ANCHOR_TOP_LEFT;
    if (EqualsIgnoreCase(pszName, "top-center") || EqualsIgnoreCase(pszName, "tc") || EqualsIgnoreCase(pszName, "1")) return ANCHOR_TOP_CENTER;
    if (EqualsIgnoreCase(pszName, "top-right") || EqualsIgnoreCase(pszName, "tr") || EqualsIgnoreCase(pszName, "2")) return ANCHOR_TOP_RIGHT;
    if (EqualsIgnoreCase(pszName, "bottom-left") || EqualsIgnoreCase(pszName, "bl") || EqualsIgnoreCase(pszName, "3")) return ANCHOR_BOTTOM_LEFT;
    if (EqualsIgnoreCase(pszName, "bottom-center") || EqualsIgnoreCase(pszName, "bc") || EqualsIgnoreCase(pszName, "4")) return ANCHOR_BOTTOM_CENTER;
    if (EqualsIgnoreCase(pszName, "bottom-right") || EqualsIgnoreCase(pszName, "br") || EqualsIgnoreCase(pszName, "5")) return ANCHOR_BOTTOM_RIGHT;
    return fallback;
}

/*static*/ void CHudLayout::ResetElement(ELEMENT elem)
{
    if (IsValidElem(elem))
        SetDefaultElement(elem);
}

/*static*/ void CHudLayout::ResetAll(void)
{
    s_bEnabled = true;
    for (int32 i = 0; i < ELEM_NUM; ++i)
        SetDefaultElement(static_cast<ELEMENT>(i));
}

/*static*/ bool CHudLayout::SaveIni(void)
{
    char path[520];
    GetIniPath(path, sizeof(path));

    FILE* fp = std::fopen(path, "wb");
    if (!fp)
        return false;

    std::fprintf(fp, "# TMNT2 HUD Layout settings (edited via F9 HUD Editor)\n");
    std::fprintf(fp, "enabled=%d\n\n", s_bEnabled ? 1 : 0);

    for (int32 i = 0; i < ELEM_NUM; ++i)
    {
        const CONFIG& c = s_aConfig[i];
        std::fprintf(fp, "[%s]\n", s_apszElemSlug[i]);
        std::fprintf(fp, "anchor=%d\n", static_cast<int>(c.m_anchor));
        std::fprintf(fp, "unstretch=%d\n", c.m_bUnstretch ? 1 : 0);
        std::fprintf(fp, "visible=%d\n", c.m_bVisible ? 1 : 0);
        std::fprintf(fp, "offset_x=%.2f\n", c.m_fOffsetX);
        std::fprintf(fp, "offset_y=%.2f\n", c.m_fOffsetY);
        std::fprintf(fp, "scale=%.3f\n\n", c.m_fScale);
    }

    std::fclose(fp);
#if defined(TARGET_PC)
    CPCCrashReporter::Breadcrumb("HUDLAYOUT saved path=%s", path);
#endif
    return true;
}

/*static*/ bool CHudLayout::LoadIni(void)
{
    char path[520];
    GetIniPath(path, sizeof(path));

    FILE* fp = std::fopen(path, "rb");
    if (!fp)
        return false;

    ELEMENT current = ELEM_NONE;
    char line[256];
    while (std::fgets(line, sizeof(line), fp))
    {
        size_t len = std::strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n' || line[len - 1] == ' ' || line[len - 1] == '\t'))
            line[--len] = '\0';
        if (len == 0 || line[0] == '#' || line[0] == ';')
            continue;
        if (line[0] == '[' && line[len - 1] == ']')
        {
            line[len - 1] = '\0';
            current = ParseElement(line + 1);
            continue;
        }
        char* eq = std::strchr(line, '=');
        if (!eq)
            continue;
        *eq = '\0';
        const char* k = line;
        const char* v = eq + 1;
        if (current == ELEM_NONE)
        {
            if (EqualsIgnoreCase(k, "enabled"))
                s_bEnabled = (std::atoi(v) != 0);
            continue;
        }
        CONFIG& c = s_aConfig[current];
        if (EqualsIgnoreCase(k, "anchor"))
            c.m_anchor = ParseAnchor(v, c.m_anchor);
        else if (EqualsIgnoreCase(k, "unstretch"))
            c.m_bUnstretch = (std::atoi(v) != 0);
        else if (EqualsIgnoreCase(k, "visible"))
            c.m_bVisible = (std::atoi(v) != 0);
        else if (EqualsIgnoreCase(k, "offset_x"))
            c.m_fOffsetX = static_cast<float>(std::atof(v));
        else if (EqualsIgnoreCase(k, "offset_y"))
            c.m_fOffsetY = static_cast<float>(std::atof(v));
        else if (EqualsIgnoreCase(k, "scale"))
            c.m_fScale = ClampFloat(static_cast<float>(std::atof(v)), 0.4f, 2.5f);
    }

    std::fclose(fp);
    return true;
}

/*static*/ bool CHudLayout::IsEditorOpen(void)
{
    return IsAvailable() && s_bEditorOpen;
}

/*static*/ void CHudLayout::SetEditorOpen(bool bOpen)
{
    s_bEditorOpen = bOpen;
}

/*static*/ bool CHudLayout::IsEditorPauseEnabled(void)
{
    return s_bEditorPause;
}

/*static*/ void CHudLayout::SetEditorPauseEnabled(bool bPause)
{
    s_bEditorPause = bPause;
}

/*static*/ CHudLayout::ELEMENT CHudLayout::GetSelectedElement(void)
{
    return s_selected;
}

/*static*/ void CHudLayout::SetSelectedElement(ELEMENT elem)
{
    if (IsValidElem(elem))
        s_selected = elem;
}
