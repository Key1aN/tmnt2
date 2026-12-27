#pragma once


class CPCModFeatures
{
public:
    static void Initialize(void);
    static bool IsIntroSkipEnabled(void);
    static bool IsMSAAEnabled(void);
    static bool IsMSAARuntimeAvailable(void);
    static bool IsBrutalDifficultiesEnabled(void);
    static bool IsWidescreenEnabled(void);
    static bool IsDebugToolsEnabled(void);
    static bool IsKaraiBossVariantEnabled(void);
    static bool IsPlayableShredderEnabled(void);
    static bool IsComboAssistEnabled(void);
    static bool IsEnhancedGraphicsEnabled(void);
    static bool IsCoolLightingEnabled(void);
    static bool IsCustomComboEnabled(void);
    static bool IsNexusChaosEnabled(void);
    static bool IsFreeCharacterSelectEnabled(void);
    static bool IsHudLayoutEnabled(void);

private:
    enum FLAG
    {
        FLAG_INTRO_SKIP          = (1 << 0),
        FLAG_MSAA                = (1 << 1),
        FLAG_BRUTAL_DIFFICULTIES = (1 << 2),
        FLAG_WIDESCREEN          = (1 << 3),
        FLAG_DEBUG_TOOLS         = (1 << 4),
        FLAG_KARAI_BOSS_VARIANT  = (1 << 5),
        FLAG_COMBO_ASSIST        = (1 << 6),
        FLAG_ENHANCED_GRAPHICS   = (1 << 7),
        FLAG_COOL_LIGHTING       = (1 << 8),
        FLAG_CUSTOM_COMBO        = (1 << 9),
        FLAG_PLAYABLE_SHREDDER   = (1 << 10),
        FLAG_NEXUS_CHAOS         = (1 << 11),
        FLAG_FREE_CHARACTER_SELECT = (1 << 12),
        FLAG_HUD_LAYOUT          = (1 << 13),
    };

    static unsigned int m_flags;
};
