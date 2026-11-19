#pragma once


class CModel;


/*
 *  TMNT2 Cool Lighting v1.0.0 (feature "cool-lighting")
 *
 *  GTX 1660 Ti era lighting on top of the 2003 cel look:
 *   - dynamic effect lights: hit sparks, fire, explosions, special attacks, torches and pickups
 *     light up nearby characters (extra toon pass) and the floor (additive glow decal)
 *   - rim / back light on characters, coloured by the stage mood
 *   - screen-space light shafts toward the stage light
 *   - filmic tone curve with eye adaptation
 *   - per-stage lighting moods (from the stage's own baked lighting, hand-tuned for some stages)
 *
 *  F11 = ON / OFF, Ctrl+F11 = reload TMNT2_lighting.ini. Debug Tools > LIGHTING tab tunes everything.
 *  Character and floor lights are drawn by the game code; light shafts and the tone curve run in
 *  the Enhanced Graphics post pass (PCEnhancedGraphics.cpp), which also runs for this feature alone.
 */
class CCoolLighting
{
public:
    enum KEY
    {
        KEY_EFFECTLIGHTS = 0,
        KEY_EFFECTINTENSITY,
        KEY_FLOORGLOW,
        KEY_RIMLIGHT,
        KEY_RIMINTENSITY,
        KEY_RIMWIDTH,
        KEY_GODRAYS,
        KEY_GODRAYINTENSITY,
        KEY_GODRAYLENGTH,
        KEY_TONEMAP,
        KEY_TONESTRENGTH,
        KEY_EXPOSURE,
        KEY_EYEADAPTATION,
        KEY_ADAPTSTRENGTH,
        KEY_STAGEMOOD,
        KEY_MOODSTRENGTH,

        KEY_NUM,
    };

    struct POSTPARAMS
    {
        bool  m_bRays;
        float m_afToSun[3];         /* world direction toward the stage light (projected on the PC side) */
        float m_fRayIntensity;      /* already includes on-screen fade */
        float m_fRayLength;
        float m_afRayColor[3];
        bool  m_bTone;
        float m_fToneStrength;
        float m_fExposure;
        bool  m_bAdapt;
        float m_fAdaptStrength;
        float m_afMoodTint[3];
        float m_fMoodStrength;
    };

    static void Initialize(void);
    static void Terminate(void);

    /** package enabled (feature=cool-lighting) */
    static bool IsAvailable(void);
    /** package enabled and switched ON (F11) */
    static bool IsOn(void);
    static void SetOn(bool bOn);

    /** once per frame (hotkeys, light ageing); called from CEnhancedGraphics::FrameBegin */
    static void FrameBegin(float dt);

    static void OnStageLoaded(void* pRpWorld, void* pDirectionalLight, const char* pszStageName);
    static void OnStageUnloaded(void);
    static void OnEffectPlay(const char* pszName, const void* pvPosition, unsigned int hEffect, bool bTrace);

    /** extra additive toon passes for one character model (rim + nearest effect lights) */
    static void DrawCharacterLight(CModel* pModel);
    /** additive light pools on the floor under effect lights (after the world and water) */
    static void DrawFloorGlow(void);

    /** light shafts / tone curve inputs for this frame; false = nothing to do */
    static bool GetPostParams(POSTPARAMS* pParams);

    /* settings (LIGHTING tab) */
    static const char* GetKeyName(int key);
    static bool  IsKeyBool(int key);
    static float GetKeyMin(int key);
    static float GetKeyMax(int key);
    static float GetKeyDefault(int key);
    static float GetKeyValue(int key);
    static void  SetKeyValue(int key, float fValue);
    static bool  IsKeyEdited(int key);
    static void  ResetKey(int key);
    static void  ResetAll(void);
    static bool  SaveIni(void);
    static void  ReloadIni(void);

    /* readouts */
    static int   GetActiveLightCount(void);
    static int   GetLightsSeen(void);
    static const char* GetMoodName(void);
    static void  GetMoodColor(float afRim[3]);
};
