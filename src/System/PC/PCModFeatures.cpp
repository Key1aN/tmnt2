#include "PCModFeatures.hpp"
#include "PCCrashReporter.hpp"

#include <Windows.h>

#include <cstdio>
#include <cstring>
#include <cwchar>


unsigned int CPCModFeatures::m_flags = 0;


namespace
{
    bool GetFeatureStatePath(wchar_t* path, size_t capacity)
    {
        DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(capacity));
        if ((length == 0) || (length >= capacity))
            return false;

        wchar_t* separator = std::wcsrchr(path, L'\\');
        if (!separator)
            return false;

        *(separator + 1) = L'\0';
        const wchar_t* relative = L".t2-mod-manager\\features.txt";
        size_t used = std::wcslen(path);
        size_t remaining = capacity - used;
        return (wcscat_s(path, capacity, relative) == 0) &&
               (std::wcslen(relative) < remaining);
    };


    void TrimLine(char* line)
    {
        size_t length = std::strlen(line);
        while (length > 0)
        {
            char value = line[length - 1];
            if ((value != '\r') && (value != '\n') && (value != ' ') && (value != '\t'))
                break;
            line[--length] = '\0';
        };
    };
};


/*static*/ void CPCModFeatures::Initialize(void)
{
    m_flags = 0;

    wchar_t path[MAX_PATH] = {};
    if (!GetFeatureStatePath(path, COUNT_OF(path)))
    {
        CPCCrashReporter::Breadcrumb("T2CORE feature_state path=unavailable flags=0");
        return;
    }

    FILE* stream = nullptr;
    if (_wfopen_s(&stream, path, L"rb") != 0 || !stream)
    {
        CPCCrashReporter::Breadcrumb("T2CORE feature_state file=missing flags=0");
        return;
    }

    char line[160] = {};
    while (std::fgets(line, COUNT_OF(line), stream))
    {
        TrimLine(line);
        if (std::strcmp(line, "feature=intro-skip") == 0)
            m_flags |= FLAG_INTRO_SKIP;
        else if (std::strcmp(line, "feature=msaa") == 0)
            m_flags |= FLAG_MSAA;
        else if (std::strcmp(line, "feature=brutal-difficulties") == 0)
            m_flags |= FLAG_BRUTAL_DIFFICULTIES;
        else if (std::strcmp(line, "feature=widescreen") == 0)
            m_flags |= FLAG_WIDESCREEN;
        else if (std::strcmp(line, "feature=debug-tools-f4") == 0)
            m_flags |= FLAG_DEBUG_TOOLS;
        else if (std::strcmp(line, "feature=karai-boss-variant") == 0)
            m_flags |= FLAG_KARAI_BOSS_VARIANT;
        else if (std::strcmp(line, "feature=combo-assist") == 0)
            m_flags |= FLAG_COMBO_ASSIST;
        else if (std::strcmp(line, "feature=enhanced-graphics") == 0)
            m_flags |= FLAG_ENHANCED_GRAPHICS;
        else if (std::strcmp(line, "feature=cool-lighting") == 0)
            m_flags |= FLAG_COOL_LIGHTING;
        else if (std::strcmp(line, "feature=custom-combo-architect") == 0)
            m_flags |= FLAG_CUSTOM_COMBO;
        else if (std::strcmp(line, "feature=playable-shredder") == 0)
            m_flags |= FLAG_PLAYABLE_SHREDDER;
        else if (std::strcmp(line, "feature=nexus-chaos") == 0)
            m_flags |= FLAG_NEXUS_CHAOS;
        else if (std::strcmp(line, "feature=free-character-select") == 0)
            m_flags |= FLAG_FREE_CHARACTER_SELECT;
        else if (std::strcmp(line, "feature=hud-layout") == 0)
            m_flags |= FLAG_HUD_LAYOUT;
    }
    std::fclose(stream);

    CPCCrashReporter::Breadcrumb("T2CORE feature_state flags=0x%03X", m_flags);
};


/*static*/ bool CPCModFeatures::IsIntroSkipEnabled(void)
{
    return ((m_flags & FLAG_INTRO_SKIP) != 0);
};


/*static*/ bool CPCModFeatures::IsMSAAEnabled(void)
{
    return ((m_flags & FLAG_MSAA) != 0);
};


/*static*/ bool CPCModFeatures::IsMSAARuntimeAvailable(void)
{
    return IsMSAAEnabled() || IsDebugToolsEnabled();
};


/*static*/ bool CPCModFeatures::IsBrutalDifficultiesEnabled(void)
{
    return ((m_flags & FLAG_BRUTAL_DIFFICULTIES) != 0);
};


/*static*/ bool CPCModFeatures::IsWidescreenEnabled(void)
{
    return ((m_flags & FLAG_WIDESCREEN) != 0);
};


/*static*/ bool CPCModFeatures::IsDebugToolsEnabled(void)
{
    return ((m_flags & FLAG_DEBUG_TOOLS) != 0);
};


/*static*/ bool CPCModFeatures::IsKaraiBossVariantEnabled(void)
{
    return ((m_flags & FLAG_KARAI_BOSS_VARIANT) != 0);
};


/*static*/ bool CPCModFeatures::IsComboAssistEnabled(void)
{
    return ((m_flags & FLAG_COMBO_ASSIST) != 0);
};


/*static*/ bool CPCModFeatures::IsEnhancedGraphicsEnabled(void)
{
    return ((m_flags & FLAG_ENHANCED_GRAPHICS) != 0);
};


/*static*/ bool CPCModFeatures::IsCoolLightingEnabled(void)
{
    return ((m_flags & FLAG_COOL_LIGHTING) != 0);
};


/*static*/ bool CPCModFeatures::IsCustomComboEnabled(void)
{
    return ((m_flags & FLAG_CUSTOM_COMBO) != 0);
};


/*static*/ bool CPCModFeatures::IsPlayableShredderEnabled(void)
{
    return ((m_flags & FLAG_PLAYABLE_SHREDDER) != 0);
};


/*static*/ bool CPCModFeatures::IsNexusChaosEnabled(void)
{
    return ((m_flags & FLAG_NEXUS_CHAOS) != 0);
};


/*static*/ bool CPCModFeatures::IsFreeCharacterSelectEnabled(void)
{
    return ((m_flags & FLAG_FREE_CHARACTER_SELECT) != 0);
};


/*static*/ bool CPCModFeatures::IsHudLayoutEnabled(void)
{
    return ((m_flags & FLAG_HUD_LAYOUT) != 0);
};
