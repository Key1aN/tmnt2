#include "HudLayout.hpp"

#include "System/Common/Screen.hpp"
#include "rt2d.h"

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

    struct RT2D_METRIC
    {
        float m_x, m_y, m_w, m_h;
    };

    struct ANCHOR_PIVOT
    {
        const char* m_pszName;
        const char* m_pszSlug;
        float       m_vx;
        float       m_vy;
        float       m_sx;   // fraction of screenW (0, 0.5, 1)
        float       m_sy;   // fraction of screenH (0, 0.5, 1)
    };

    static const ANCHOR_PIVOT s_aAnchors[CHudLayout::ANCHOR_NUM] =
    {
        { "Top-Left",      "top-left",      -320.0f, -240.0f, 0.0f, 0.0f },
        { "Top-Center",    "top-center",       0.0f, -240.0f, 0.5f, 0.0f },
        { "Top-Right",     "top-right",      320.0f, -240.0f, 1.0f, 0.0f },
        { "Center-Left",   "center-left",   -320.0f,    0.0f, 0.0f, 0.5f },
        { "Center",        "center",           0.0f,    0.0f, 0.5f, 0.5f },
        { "Center-Right",  "center-right",   320.0f,    0.0f, 1.0f, 0.5f },
        { "Bottom-Left",   "bottom-left",   -320.0f,  240.0f, 0.0f, 1.0f },
        { "Bottom-Center", "bottom-center",    0.0f,  240.0f, 0.5f, 1.0f },
        { "Bottom-Right",  "bottom-right",   320.0f,  240.0f, 1.0f, 1.0f },
    };

    static const char* s_apszElemName[CHudLayout::ELEM_NUM] =
    {
        "Player HP",
        "Shuriken / Status",
        "Boss HP",
        "Posture Bar",
        "Posture Text",
        "Combo Break Bar",
        "Combo Break Text",
        "Parry Debug",
        "Title Menu",
        "Options Panel",
        "Options Title",
        "Options Footer",
    };

    static const char* s_apszElemSlug[CHudLayout::ELEM_NUM] =
    {
        "player_hp",
        "shuriken_status",
        "boss_hp",
        "posture_bar",
        "posture_text",
        "combo_break_bar",
        "combo_break_text",
        "parry_debug",
        "title_menu",
        "options_panel",
        "options_title",
        "options_footer",
    };

    // Pure POD static state (zero non-trivial constructors).
    static bool                s_bInitialized = false;
    static bool                s_bEnabled = true;
    static bool                s_bWidescreenOptionsPanel = true;
    static bool                s_bEditorOpen = false;
    static bool                s_bEditorPause = true;
    static CHudLayout::ELEMENT s_selected = CHudLayout::ELEM_PLAYER_HP;
    static CHudLayout::ELEMENT s_scopeStack[8];
    static int32               s_scopeDepth = 0;
    static RT2D_METRIC         s_fontMetricStack[8];
    static int32               s_fontDepth = 0;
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
        case CHudLayout::ELEM_POSTURE_BAR:
        case CHudLayout::ELEM_POSTURE_TEXT:
        case CHudLayout::ELEM_COMBO_BREAK_BAR:
        case CHudLayout::ELEM_COMBO_BREAK_TEXT:
            c.m_anchor = CHudLayout::ANCHOR_BOTTOM_LEFT;
            break;
        case CHudLayout::ELEM_PARRY_DEBUG:
            c.m_anchor = CHudLayout::ANCHOR_TOP_RIGHT;
            break;
        case CHudLayout::ELEM_TITLE_MENU:
            c.m_anchor = CHudLayout::ANCHOR_CENTER;
            break;
        case CHudLayout::ELEM_OPTIONS_PANEL:
            c.m_anchor = CHudLayout::ANCHOR_CENTER;
            break;
        case CHudLayout::ELEM_OPTIONS_TITLE:
            c.m_anchor = CHudLayout::ANCHOR_TOP_LEFT;
            break;
        case CHudLayout::ELEM_OPTIONS_FOOTER:
            c.m_anchor = CHudLayout::ANCHOR_BOTTOM_CENTER;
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
    s_fontDepth = 0;
    s_bEnabled = true;
    s_bWidescreenOptionsPanel = true;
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

/*static*/ bool CHudLayout::IsWidescreenOptionsPanelEnabled(void)
{
    return s_bWidescreenOptionsPanel;
}

/*static*/ void CHudLayout::SetWidescreenOptionsPanelEnabled(bool bEnable)
{
    s_bWidescreenOptionsPanel = bEnable;
}

/*static*/ void CHudLayout::BeginFrame(void)
{
    s_scopeDepth = 0;
    s_fontDepth = 0;
    for (int32 i = 0; i < ELEM_NUM; ++i)
        s_aBounds[i].m_bValid = false;
}

/*static*/ bool CHudLayout::PushScope(ELEMENT elem)
{
    if (!IsValidElem(elem))
        return true;

    if (IsEnabled() && !s_aConfig[elem].m_bVisible)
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

/*static*/ bool CHudLayout::PushFontScope(ELEMENT elem)
{
    if (!IsValidElem(elem))
        return true;

    if (IsEnabled() && !s_aConfig[elem].m_bVisible)
        return false;

    if (s_fontDepth < static_cast<int32>(COUNT_OF(s_fontMetricStack)))
    {
        RT2D_METRIC& m = s_fontMetricStack[s_fontDepth++];
        Rt2dDeviceGetMetric(&m.m_x, &m.m_y, &m.m_w, &m.m_h);
    }

    if (IsEnabled())
    {
        const float sw = static_cast<float>(CScreen::Width());
        const float sh = static_cast<float>(CScreen::Height());
        if (sw > 0.0f && sh > 0.0f)
        {
            const CONFIG& cfg = s_aConfig[elem];
            const int32 ai = static_cast<int32>(ClampFloat(static_cast<float>(cfg.m_anchor), 0.0f, static_cast<float>(ANCHOR_NUM - 1)));
            const ANCHOR_PIVOT& ap = s_aAnchors[ai];

            const float baseScaleX = sw / 640.0f;
            const float baseScaleY = sh / 480.0f;
            const float sx = (cfg.m_bUnstretch ? baseScaleY : baseScaleX) * cfg.m_fScale;
            const float sy = baseScaleY * cfg.m_fScale;

            if (sx > 0.001f && sy > 0.001f)
            {
                const float mw = sw / sx;
                const float mh = sh / sy;
                const float mx = ap.m_vx - ((ap.m_sx * sw) + (cfg.m_fOffsetX * baseScaleY)) / sx;
                const float my = ap.m_vy - ((ap.m_sy * sh) + (cfg.m_fOffsetY * baseScaleY)) / sy;
                Rt2dDeviceSetMetric(mx, my, mw, mh);
            }
        }
    }

    return true;
}

/*static*/ void CHudLayout::PopFontScope(void)
{
    if (s_fontDepth > 0)
    {
        const RT2D_METRIC& m = s_fontMetricStack[--s_fontDepth];
        Rt2dDeviceSetMetric(m.m_x, m.m_y, m.m_w, m.m_h);
    }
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

/*static*/ void CHudLayout::RecordVirtualRect(ELEMENT elem, float vx0, float vy0, float vx1, float vy1)
{
    if (!IsValidElem(elem))
        return;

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

    RecordScreenRect(elem, x0, y0, x1, y1);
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
    case ELEM_POSTURE_BAR:
        vx0 = -298.0f; vy0 = 98.0f; vx1 = -188.0f; vy1 = 106.0f;
        break;
    case ELEM_POSTURE_TEXT:
        vx0 = -182.0f; vy0 = 94.0f; vx1 = -108.0f; vy1 = 108.0f;
        break;
    case ELEM_COMBO_BREAK_BAR:
        vx0 = -298.0f; vy0 = 110.0f; vx1 = -188.0f; vy1 = 118.0f;
        break;
    case ELEM_COMBO_BREAK_TEXT:
        vx0 = -182.0f; vy0 = 106.0f; vx1 = -92.0f; vy1 = 120.0f;
        break;
    case ELEM_PARRY_DEBUG:
        vx0 = 90.0f; vy0 = -138.0f; vx1 = 304.0f; vy1 = -124.0f;
        break;
    case ELEM_TITLE_MENU:
        vx0 = -95.0f; vy0 = 76.0f; vx1 = 95.0f; vy1 = 200.0f;
        break;
    case ELEM_OPTIONS_PANEL:
        vx0 = -304.0f; vy0 = -156.0f; vx1 = 360.0f; vy1 = 162.0f;
        break;
    case ELEM_OPTIONS_TITLE:
        vx0 = -275.0f; vy0 = -205.0f; vx1 = -120.0f; vy1 = -165.0f;
        break;
    case ELEM_OPTIONS_FOOTER:
        vx0 = -270.0f; vy0 = 184.0f; vx1 = 150.0f; vy1 = 214.0f;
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

/*static*/ const char* CHudLayout::GetAnchorSlug(ANCHOR anchor)
{
    int32 idx = static_cast<int32>(anchor);
    if (idx < 0 || idx >= ANCHOR_NUM)
        return "top-left";
    return s_aAnchors[idx].m_pszSlug;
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
    if (EqualsIgnoreCase(pszName, "posture_bar") || EqualsIgnoreCase(pszName, "posture") || EqualsIgnoreCase(pszName, "3"))
        return ELEM_POSTURE_BAR;
    if (EqualsIgnoreCase(pszName, "posture_text") || EqualsIgnoreCase(pszName, "4"))
        return ELEM_POSTURE_TEXT;
    if (EqualsIgnoreCase(pszName, "combo_break_bar") || EqualsIgnoreCase(pszName, "combo_break") || EqualsIgnoreCase(pszName, "combobreak") || EqualsIgnoreCase(pszName, "break") || EqualsIgnoreCase(pszName, "5"))
        return ELEM_COMBO_BREAK_BAR;
    if (EqualsIgnoreCase(pszName, "combo_break_text") || EqualsIgnoreCase(pszName, "break_text") || EqualsIgnoreCase(pszName, "6"))
        return ELEM_COMBO_BREAK_TEXT;
    if (EqualsIgnoreCase(pszName, "parry_debug") || EqualsIgnoreCase(pszName, "parry") || EqualsIgnoreCase(pszName, "7"))
        return ELEM_PARRY_DEBUG;
    if (EqualsIgnoreCase(pszName, "title_menu") || EqualsIgnoreCase(pszName, "title") || EqualsIgnoreCase(pszName, "8"))
        return ELEM_TITLE_MENU;
    if (EqualsIgnoreCase(pszName, "options_panel") || EqualsIgnoreCase(pszName, "options") || EqualsIgnoreCase(pszName, "9"))
        return ELEM_OPTIONS_PANEL;
    if (EqualsIgnoreCase(pszName, "options_title") || EqualsIgnoreCase(pszName, "10"))
        return ELEM_OPTIONS_TITLE;
    if (EqualsIgnoreCase(pszName, "options_footer") || EqualsIgnoreCase(pszName, "11"))
        return ELEM_OPTIONS_FOOTER;
    return ELEM_NONE;
}

/*static*/ CHudLayout::ANCHOR CHudLayout::ParseAnchor(const char* pszName, ANCHOR fallback)
{
    if (!pszName || !pszName[0])
        return fallback;
    if (EqualsIgnoreCase(pszName, "top-left") || EqualsIgnoreCase(pszName, "tl") || EqualsIgnoreCase(pszName, "0")) return ANCHOR_TOP_LEFT;
    if (EqualsIgnoreCase(pszName, "top-center") || EqualsIgnoreCase(pszName, "tc") || EqualsIgnoreCase(pszName, "1")) return ANCHOR_TOP_CENTER;
    if (EqualsIgnoreCase(pszName, "top-right") || EqualsIgnoreCase(pszName, "tr") || EqualsIgnoreCase(pszName, "2")) return ANCHOR_TOP_RIGHT;
    if (EqualsIgnoreCase(pszName, "center-left") || EqualsIgnoreCase(pszName, "cl") || EqualsIgnoreCase(pszName, "3")) return ANCHOR_CENTER_LEFT;
    if (EqualsIgnoreCase(pszName, "center") || EqualsIgnoreCase(pszName, "c") || EqualsIgnoreCase(pszName, "4")) return ANCHOR_CENTER;
    if (EqualsIgnoreCase(pszName, "center-right") || EqualsIgnoreCase(pszName, "cr") || EqualsIgnoreCase(pszName, "5")) return ANCHOR_CENTER_RIGHT;
    if (EqualsIgnoreCase(pszName, "bottom-left") || EqualsIgnoreCase(pszName, "bl") || EqualsIgnoreCase(pszName, "6")) return ANCHOR_BOTTOM_LEFT;
    if (EqualsIgnoreCase(pszName, "bottom-center") || EqualsIgnoreCase(pszName, "bc") || EqualsIgnoreCase(pszName, "7")) return ANCHOR_BOTTOM_CENTER;
    if (EqualsIgnoreCase(pszName, "bottom-right") || EqualsIgnoreCase(pszName, "br") || EqualsIgnoreCase(pszName, "8")) return ANCHOR_BOTTOM_RIGHT;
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
    s_bWidescreenOptionsPanel = true;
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

    std::fprintf(fp, "# TMNT2 HUD Layout settings (edited via F10 HUD Editor)\n");
    std::fprintf(fp, "enabled=%d\n", s_bEnabled ? 1 : 0);
    std::fprintf(fp, "widescreen_options_panel=%d\n\n", s_bWidescreenOptionsPanel ? 1 : 0);

    for (int32 i = 0; i < ELEM_NUM; ++i)
    {
        const CONFIG& c = s_aConfig[i];
        std::fprintf(fp, "[%s]\n", s_apszElemSlug[i]);
        std::fprintf(fp, "anchor=%s\n", GetAnchorSlug(c.m_anchor));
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
            else if (EqualsIgnoreCase(k, "widescreen_options_panel"))
                s_bWidescreenOptionsPanel = (std::atoi(v) != 0);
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
