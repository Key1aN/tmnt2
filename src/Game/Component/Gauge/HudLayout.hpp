#pragma once

/*
 * TMNT2 Per-Element Widescreen HUD Layout Engine & Editor State.
 *
 * Keeps selected gameplay HUD and menu elements unstretched (4:3 aspect ratio
 * using height scale H/480) and pinned to their chosen 9-point anchor in 16:9,
 * with live mouse drag-and-drop offsets persisted to TMNT2_hud.ini.
 *
 * Runtime-gated: active only when feature=hud-layout or feature=debug-tools-f4.
 * Pure POD static state (zero static constructors).
 */
class CHudLayout
{
public:
    enum ELEMENT
    {
        ELEM_NONE = -1,
        ELEM_PLAYER_HP = 0,
        ELEM_SHURIKEN_STATUS = 1,
        ELEM_BOSS_HP = 2,
        ELEM_POSTURE_BAR = 3,
        ELEM_POSTURE_TEXT = 4,
        ELEM_COMBO_BREAK_BAR = 5,
        ELEM_COMBO_BREAK_TEXT = 6,
        ELEM_PARRY_DEBUG = 7,
        ELEM_TITLE_MENU = 8,
        ELEM_OPTIONS_PANEL = 9,
        ELEM_OPTIONS_TITLE = 10,
        ELEM_OPTIONS_FOOTER = 11,

        ELEM_NUM = 12,
    };

    enum ANCHOR
    {
        ANCHOR_TOP_LEFT = 0,
        ANCHOR_TOP_CENTER,
        ANCHOR_TOP_RIGHT,
        ANCHOR_CENTER_LEFT,
        ANCHOR_CENTER,
        ANCHOR_CENTER_RIGHT,
        ANCHOR_BOTTOM_LEFT,
        ANCHOR_BOTTOM_CENTER,
        ANCHOR_BOTTOM_RIGHT,

        ANCHOR_NUM,
    };

    struct CONFIG
    {
        ANCHOR m_anchor;
        bool   m_bUnstretch;
        bool   m_bVisible;
        float  m_fOffsetX;   // virtual 480p units, scaled by (screenH / 480.0f)
        float  m_fOffsetY;   // virtual 480p units, scaled by (screenH / 480.0f)
        float  m_fScale;     // uniform multiplier (0.4 .. 2.5)
    };

    static void Initialize(void);
    static bool IsAvailable(void);
    static bool IsEnabled(void);
    static void SetEnabled(bool bEnable);
    static bool IsWidescreenOptionsPanelEnabled(void);
    static void SetWidescreenOptionsPanelEnabled(bool bEnable);

    static void BeginFrame(void);
    static bool PushScope(ELEMENT elem);
    static void PopScope(void);
    static ELEMENT GetActiveScope(void);

    // Temporarily adjusts Rt2d device metric so CGameFont::Show/GetStringWidth
    // render unstretched and anchored to `elem` using normal 640x480 virtual coords.
    static bool PushFontScope(ELEMENT elem);
    static void PopFontScope(void);

    static void TransformVirtualPos(float vx, float vy, float* pOutScreenX, float* pOutScreenY);
    static void TransformVirtualSize(float vw, float vh, float* pOutScreenW, float* pOutScreenH);

    // Helper for anchored custom pixel HUD elements (Posture / Combo Break / Parry Debug).
    static void ComputeCustomElementPos(ELEMENT elem,
                                        float baseRel4x3X, float baseRel4x3Y,
                                        float elemW, float elemH,
                                        float* pOutScreenX, float* pOutScreenY,
                                        float* pOutScale);

    static void RecordScreenRect(ELEMENT elem, float x0, float y0, float x1, float y1);
    static void RecordVirtualRect(ELEMENT elem, float vx0, float vy0, float vx1, float vy1);
    static void RecordActiveScreenPoint(float x, float y);
    static bool GetMeasuredBounds(ELEMENT elem, float* px0, float* py0, float* px1, float* py1);
    static void GetFallbackPreviewRect(ELEMENT elem, float* px0, float* py0, float* px1, float* py1);

    static CONFIG& Config(ELEMENT elem);
    static const char* GetElementName(ELEMENT elem);
    static const char* GetElementSlug(ELEMENT elem);
    static const char* GetAnchorName(ANCHOR anchor);
    static const char* GetAnchorSlug(ANCHOR anchor);
    static ELEMENT ParseElement(const char* pszName);
    static ANCHOR ParseAnchor(const char* pszName, ANCHOR fallback);

    static void ResetElement(ELEMENT elem);
    static void ResetAll(void);
    static bool SaveIni(void);
    static bool LoadIni(void);

    static bool IsEditorOpen(void);
    static void SetEditorOpen(bool bOpen);
    static bool IsEditorPauseEnabled(void);
    static void SetEditorPauseEnabled(bool bPause);
    static ELEMENT GetSelectedElement(void);
    static void SetSelectedElement(ELEMENT elem);
};
