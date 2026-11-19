#include "CoolLightingTab.hpp"
#include "Game/System/Lighting/CoolLighting.hpp"

#include <cstdio>
#include <cstring>
#include <cmath>


#if defined(TARGET_PC)

namespace
{
    enum ROWTYPE
    {
        ROW_MASTER = 0,
        ROW_KEY,
        ROW_READ_MOOD,
        ROW_READ_LIGHTS,
        ROW_SAVE,
        ROW_RELOAD,
        ROW_RESET,
    };

    struct ROWINFO
    {
        ROWTYPE     m_type;
        const char* m_pszHeader;
        const char* m_pszLabel;
        int         m_key;
        float       m_fStep;
        const char* m_pszScope;
        const char* m_pszHelp;
    };

    static const ROWINFO s_aRow[] =
    {
        { ROW_MASTER, "BEFORE / AFTER", "Cool Lighting (F11)", -1, 0.0f, "LIVE - WHOLE GAME",
          "OFF draws nothing extra. ON adds effect lights, rim light, light shafts, the tone curve and stage moods below. F11 switches at any time, also with this menu closed; Ctrl+F11 reloads TMNT2_lighting.ini." },
        { ROW_READ_MOOD, nullptr, "Stage mood", -1, 0.0f, "LIVE READOUT",
          "The lighting mood of this stage: hand-tuned for some stages, otherwise worked out from the colour of the stage's own baked lighting (warm / cool / neutral). It colours the rim light, the light shafts and a light overall tint." },
        { ROW_READ_LIGHTS, nullptr, "Effect lights", -1, 0.0f, "LIVE READOUT",
          "Lights currently shining from effects (hits, fire, explosions, specials, torches, pickups) and the total seen since the game started." },

        { ROW_KEY, "EFFECT LIGHTS", "Effect lights",          CCoolLighting::KEY_EFFECTLIGHTS,    0.0f,  "LIVE - CHARACTERS AND FLOOR", "Hit sparks, fire, explosions, special attacks, torches and pickups give off coloured light: nearby characters get a lit side facing the light (an extra cel-shaded pass) and the floor gets a soft light pool." },
        { ROW_KEY, nullptr,         "Light intensity",        CCoolLighting::KEY_EFFECTINTENSITY, 0.05f, "LIVE", "Brightness of every effect light. 1 = default." },
        { ROW_KEY, nullptr,         "Floor glow",             CCoolLighting::KEY_FLOORGLOW,       0.05f, "LIVE", "Brightness of the light pools on the floor. 0 = characters only." },

        { ROW_KEY, "RIM LIGHT",     "Rim light",              CCoolLighting::KEY_RIMLIGHT,        0.0f,  "LIVE - CHARACTERS", "A back light from behind and above each character, coloured by the stage mood: bright edges on heads, shoulders and the far side so characters stand out from the background." },
        { ROW_KEY, nullptr,         "Rim brightness",         CCoolLighting::KEY_RIMINTENSITY,    0.05f, "LIVE", "Strength of the rim light." },
        { ROW_KEY, nullptr,         "Rim width",              CCoolLighting::KEY_RIMWIDTH,        0.05f, "LIVE", "How far the rim reaches across the character: low = thin edge, high = broad back light." },

        { ROW_KEY, "LIGHT SHAFTS",  "Light shafts",           CCoolLighting::KEY_GODRAYS,         0.0f,  "LIVE - 3D SCENE (HUD EXCLUDED)", "Screen-space light shafts: bright parts of the picture streak toward the stage light's direction. Strongest when the light is on or near the screen; fade out when it is behind the camera." },
        { ROW_KEY, nullptr,         "Shaft intensity",        CCoolLighting::KEY_GODRAYINTENSITY, 0.05f, "LIVE", "Brightness of the shafts." },
        { ROW_KEY, nullptr,         "Shaft length",           CCoolLighting::KEY_GODRAYLENGTH,    0.05f, "LIVE", "How far the shafts reach toward the light." },

        { ROW_KEY, "TONE AND EXPOSURE", "Filmic tone curve",  CCoolLighting::KEY_TONEMAP,         0.0f,  "LIVE - 3D SCENE (HUD EXCLUDED)", "Film-style curve made for an LDR game: mid grey stays where it is, shadows get a little deeper and highlights roll off softly instead of clipping." },
        { ROW_KEY, nullptr,         "Curve strength",         CCoolLighting::KEY_TONESTRENGTH,    0.05f, "LIVE", "Blend between the original picture (0) and the full curve (1)." },
        { ROW_KEY, nullptr,         "Exposure",               CCoolLighting::KEY_EXPOSURE,        0.02f, "LIVE", "Overall brightness before the curve. 1 = default." },
        { ROW_KEY, nullptr,         "Eye adaptation",         CCoolLighting::KEY_EYEADAPTATION,   0.0f,  "LIVE", "Exposure follows the picture brightness over about half a second: dark stages open up a little, bright ones settle down (limited to about 0.75x .. 1.45x). Needs the tone curve ON." },
        { ROW_KEY, nullptr,         "Adaptation strength",    CCoolLighting::KEY_ADAPTSTRENGTH,   0.05f, "LIVE", "0 = fixed exposure, 1 = full adaptation." },

        { ROW_KEY, "STAGE MOOD",    "Stage moods",            CCoolLighting::KEY_STAGEMOOD,       0.0f,  "LIVE - WHOLE GAME", "Per-stage colour for the rim light, the light shafts and a light overall tint. OFF = neutral white light everywhere." },
        { ROW_KEY, nullptr,         "Mood strength",          CCoolLighting::KEY_MOODSTRENGTH,    0.05f, "LIVE", "How strongly the mood tints the picture and the shafts." },

        { ROW_SAVE,   "SETTINGS FILE", "Save to TMNT2_lighting.ini", -1,       0.0f,  "FILE", "Writes ON/OFF and every setting so they load at the next start." },
        { ROW_RELOAD, nullptr,      "Reload TMNT2_lighting.ini", -1,           0.0f,  "FILE", "Discards unsaved changes and reads the file again (same as Ctrl+F11)." },
        { ROW_RESET,  nullptr,      "Reset to defaults",        -1,             0.0f,  "LIVE", "Puts every setting back to its default; same as Y (reset tab)." },
    };

    static const int32 ROW_NUM = static_cast<int32>(sizeof(s_aRow) / sizeof(s_aRow[0]));


    bool IsFloatRow(int32 index)
    {
        return (index >= 0) && (index < ROW_NUM) && (s_aRow[index].m_type == ROW_KEY) && !CCoolLighting::IsKeyBool(s_aRow[index].m_key);
    };


    float SnapToStep(int32 index, float fValue)
    {
        int key = s_aRow[index].m_key;
        float lo = CCoolLighting::GetKeyMin(key);
        float step = s_aRow[index].m_fStep;
        if (step > 0.0f)
        {
            float fSteps = (fValue - lo) / step;
            fSteps = static_cast<float>(static_cast<int32>(fSteps + (fSteps >= 0.0f ? 0.5f : -0.5f)));
            fValue = lo + (fSteps * step);
        };
        return Clamp(fValue, lo, CCoolLighting::GetKeyMax(key));
    };
};


/*static*/ bool CCoolLightingTab::IsVisible(void)     { return CCoolLighting::IsAvailable(); };
/*static*/ int32 CCoolLightingTab::GetItemNum(void)   { return ROW_NUM; };
/*static*/ bool CCoolLightingTab::IsNumericItem(int32 index) { return IsFloatRow(index); };


/*static*/ bool CCoolLightingTab::GetItemFraction(int32 index, float* pfFraction)
{
    if (!IsFloatRow(index))
        return false;

    int key = s_aRow[index].m_key;
    float lo = CCoolLighting::GetKeyMin(key), hi = CCoolLighting::GetKeyMax(key);
    *pfFraction = (hi > lo) ? Clamp((CCoolLighting::GetKeyValue(key) - lo) / (hi - lo), 0.0f, 1.0f) : 1.0f;
    return true;
};


/*static*/ bool CCoolLightingTab::GetItemRange(int32 index, float* pfMin, float* pfMax, float* pfValue)
{
    if (!IsFloatRow(index))
        return false;

    int key = s_aRow[index].m_key;
    *pfMin = CCoolLighting::GetKeyMin(key);
    *pfMax = CCoolLighting::GetKeyMax(key);
    *pfValue = CCoolLighting::GetKeyValue(key);
    return true;
};


/*static*/ void CCoolLightingTab::SetItemValue(int32 index, float fValue)
{
    if (IsFloatRow(index))
        CCoolLighting::SetKeyValue(s_aRow[index].m_key, SnapToStep(index, fValue));
};


/*static*/ bool CCoolLightingTab::IsReadoutItem(int32 index)
{
    return (index >= 0) && (index < ROW_NUM) &&
           ((s_aRow[index].m_type == ROW_READ_MOOD) || (s_aRow[index].m_type == ROW_READ_LIGHTS));
};


/*static*/ const char* CCoolLightingTab::GetItemHeader(int32 index)
{
    return ((index >= 0) && (index < ROW_NUM)) ? s_aRow[index].m_pszHeader : nullptr;
};


/*static*/ void CCoolLightingTab::FormatItem(int32 index, char* pszBuffer, size_t capacity)
{
    if (capacity == 0)
        return;

    pszBuffer[0] = '\0';
    if ((index < 0) || (index >= ROW_NUM))
        return;

    const ROWINFO& rRow = s_aRow[index];
    char szValue[64];
    szValue[0] = '\0';

    switch (rRow.m_type)
    {
    case ROW_MASTER:
        std::snprintf(szValue, sizeof(szValue), "%s", CCoolLighting::IsOn() ? "ON" : "OFF");
        break;

    case ROW_KEY:
        if (CCoolLighting::IsKeyBool(rRow.m_key))
            std::snprintf(szValue, sizeof(szValue), "%s", (CCoolLighting::GetKeyValue(rRow.m_key) != 0.0f) ? "ON" : "OFF");
        else
            std::snprintf(szValue, sizeof(szValue), "%.2f%s", CCoolLighting::GetKeyValue(rRow.m_key),
                          CCoolLighting::IsKeyEdited(rRow.m_key) ? " *" : "");
        break;

    case ROW_READ_MOOD:
        std::snprintf(szValue, sizeof(szValue), "%s", CCoolLighting::GetMoodName());
        break;

    case ROW_READ_LIGHTS:
        std::snprintf(szValue, sizeof(szValue), "%d now, %d seen", CCoolLighting::GetActiveLightCount(), CCoolLighting::GetLightsSeen());
        break;

    default:
        break;
    };

    if (szValue[0])
        std::snprintf(pszBuffer, capacity, "%-29s  %s", rRow.m_pszLabel, szValue);
    else
        std::snprintf(pszBuffer, capacity, "%s", rRow.m_pszLabel);
};


/*static*/ void CCoolLightingTab::GetItemHelp(int32 index, const char*& rpszScope, const char*& rpszDescription)
{
    if ((index < 0) || (index >= ROW_NUM))
        return;

    rpszScope = s_aRow[index].m_pszScope;
    rpszDescription = s_aRow[index].m_pszHelp;
};


/*static*/ void CCoolLightingTab::AdjustItem(int32 index, int32 direction, int32 multiplier)
{
    if ((index < 0) || (index >= ROW_NUM))
        return;

    const ROWINFO& rRow = s_aRow[index];
    if (rRow.m_type == ROW_MASTER)
    {
        CCoolLighting::SetOn(!CCoolLighting::IsOn());
    }
    else if (rRow.m_type == ROW_KEY)
    {
        if (CCoolLighting::IsKeyBool(rRow.m_key))
            CCoolLighting::SetKeyValue(rRow.m_key, (CCoolLighting::GetKeyValue(rRow.m_key) != 0.0f) ? 0.0f : 1.0f);
        else
            CCoolLighting::SetKeyValue(rRow.m_key, SnapToStep(index, CCoolLighting::GetKeyValue(rRow.m_key) +
                                                                     rRow.m_fStep * static_cast<float>(direction * multiplier)));
    };
};


/*static*/ void CCoolLightingTab::ActivateItem(int32 index)
{
    if ((index < 0) || (index >= ROW_NUM))
        return;

    switch (s_aRow[index].m_type)
    {
    case ROW_SAVE:   CCoolLighting::SaveIni();   break;
    case ROW_RELOAD: CCoolLighting::ReloadIni(); break;
    case ROW_RESET:  CCoolLighting::ResetAll();  break;
    case ROW_MASTER: AdjustItem(index, 1, 1);    break;
    case ROW_KEY:
        if (!IsFloatRow(index))
            AdjustItem(index, 1, 1);
        break;
    default:
        break;
    };
};


/*static*/ void CCoolLightingTab::ResetItem(int32 index)
{
    if ((index < 0) || (index >= ROW_NUM))
        return;

    if (s_aRow[index].m_type == ROW_KEY)
        CCoolLighting::ResetKey(s_aRow[index].m_key);
    else if (s_aRow[index].m_type == ROW_MASTER)
        CCoolLighting::SetOn(true);
};


/*static*/ void CCoolLightingTab::ResetAll(void)
{
    CCoolLighting::ResetAll();
};


#else /* defined(TARGET_PC) */


/*static*/ bool CCoolLightingTab::IsVisible(void) { return false; };
/*static*/ int32 CCoolLightingTab::GetItemNum(void) { return 0; };
/*static*/ bool CCoolLightingTab::IsNumericItem(int32) { return false; };
/*static*/ bool CCoolLightingTab::GetItemFraction(int32, float*) { return false; };
/*static*/ bool CCoolLightingTab::GetItemRange(int32, float*, float*, float*) { return false; };
/*static*/ void CCoolLightingTab::SetItemValue(int32, float) {};
/*static*/ bool CCoolLightingTab::IsReadoutItem(int32) { return false; };
/*static*/ const char* CCoolLightingTab::GetItemHeader(int32) { return nullptr; };
/*static*/ void CCoolLightingTab::FormatItem(int32, char* pszBuffer, size_t capacity) { if (capacity) pszBuffer[0] = '\0'; };
/*static*/ void CCoolLightingTab::GetItemHelp(int32, const char*&, const char*&) {};
/*static*/ void CCoolLightingTab::AdjustItem(int32, int32, int32) {};
/*static*/ void CCoolLightingTab::ActivateItem(int32) {};
/*static*/ void CCoolLightingTab::ResetItem(int32) {};
/*static*/ void CCoolLightingTab::ResetAll(void) {};

#endif /* defined(TARGET_PC) */
