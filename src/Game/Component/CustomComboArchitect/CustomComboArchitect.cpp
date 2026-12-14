#include "CustomComboArchitect.hpp"

#if defined(TMNT2_DEBUG_TOOLS)

#include "Game/Component/CombatOverhaul/CombatOverhaul.hpp"
#include "Game/Component/GameData/GameData.hpp"
#include "Game/Component/GameMain/GameProperty.hpp"
#include "Game/Component/GameMain/GameTypes.hpp"
#include "Game/Component/GameMain/GameStage.hpp"
#include "Game/Component/Module/AccumulateModule.hpp"
#include "Game/Component/Player/PlayerCharacter.hpp"
#include "Game/Component/Player/PlayerID.hpp"
#include "System/PC/PCModFeatures.hpp"
#include "System/PC/PCFrameStats.hpp"

#if defined(TMNT2_IMGUI)
#include "imgui.h"
#endif /* defined(TMNT2_IMGUI) */

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>


namespace
{
    typedef CCustomComboArchitect CCA;

    //
    //  Shared move identifiers and retail statuses. Per-character timing and
    //  hit data live in s_aaMoveData below.
    //
    //  This shared metadata row retains Leonardo's timing as an initializer;
    //  GetMoveInfoForCharacter replaces those fields from s_aaMoveData below.
    //  All values came from the retail US player LPACs and their .anm motion
    //  durations. Chain time = the motion's authored chain "end" (the retail
    //  connect instant, see CChainMotionParameter); 0 means the motion has no
    //  chain block, i.e. it is a retail finisher. Last hit end = the latest
    //  hit-sphere end time.
    //
    //  Names: the in-game combo names without the word "Combo" (AAB Triple,
    //  AAC Blow, AABB Quadruple, AABC Stun, AABBB Aerial, AABBC Charge);
    //  A / AA continue the series (Single, Double).
    //
    static const CCA::MOVEINFO s_aMove[CCA::MOVE_NUM] =
    {
        //  move              motion        readable name (from data)       status                                chain    lastHit  length  open   follow exper.
        { CCA::MOVE_NONE,    "-",          "End of string",                PLAYERTYPES::STATUS_INVALID,          0.0f,    0.0f,    0.0f,   false, false, false },
        { CCA::MOVE_A,       "A",          "Single",                       PLAYERTYPES::STATUS_ATTACK_A,         0.2333f, 0.2000f, 0.5333f, true, true,  false },
        { CCA::MOVE_AA,      "AA",         "Double",                       PLAYERTYPES::STATUS_ATTACK_AA,        0.2000f, 0.2000f, 0.6000f, true, true,  false },
        { CCA::MOVE_AAB,     "AAB",        "Triple",                       PLAYERTYPES::STATUS_ATTACK_AAB,       0.4333f, 0.4333f, 0.7333f, true, true,  false },
        { CCA::MOVE_AAC,     "AAC",        "Blow",                         PLAYERTYPES::STATUS_ATTACK_AAC,       0.0f,    0.5000f, 1.0000f, true, true,  false },
        { CCA::MOVE_AABB,    "AABB",       "Quadruple",                    PLAYERTYPES::STATUS_ATTACK_AABB,      0.4667f, 0.4000f, 0.7333f, true, true,  false },
        { CCA::MOVE_AABC,    "AABC",       "Stun",                         PLAYERTYPES::STATUS_ATTACK_AABC,      0.0f,    0.4333f, 0.6667f, true, true,  false },
        { CCA::MOVE_AABBB,   "AABBB",      "Aerial",                       PLAYERTYPES::STATUS_ATTACK_AABBB,     0.0f,    0.6667f, 0.7333f, true, true,  false },
        { CCA::MOVE_AABBC,   "AABBC",      "Charge",                       PLAYERTYPES::STATUS_ATTACK_AABBC,     0.0f,    0.4333f, 0.7333f, true, true,  false },
        { CCA::MOVE_B,       "B",          "Strong Attack",                PLAYERTYPES::STATUS_ATTACK_B,         0.0f,    0.4000f, 0.9000f, true, true,  true  },
        { CCA::MOVE_RUN,     "RunAttack",  "Run Attack",                   PLAYERTYPES::STATUS_ATTACK_RUN,       0.0f,    0.4333f, 0.8333f, true, true,  true  },
        { CCA::MOVE_CHARGE,  "B (hold)",   "Charge Attack",                PLAYERTYPES::STATUS_ATTACK_B_CHARGE,  0.0f,    0.4000f, 0.9000f, true, false, false },
    };


    // Per-character retail motion data. Status identifiers and motion names
    // are shared, but connect points, hit windows, durations and damage are
    // not. These values were dumped from each retail US player LPAC.
    struct MOVEDATA
    {
        float m_fChainTime;
        float m_fLastHitEnd;
        float m_fDuration;
        int32 m_nHit;
        int32 m_anPower[4];
        char  m_reaction; // K knock, F launch/throw, S stun, D dindle, P sleep, Z freeze, W wave
    };

    static const MOVEDATA s_aaMoveData[PLAYERID::ID_MAX][CCA::MOVE_NUM] =
    {
        { // Leonardo
            {0,0,0,0,{0,0,0,0},'K'}, {0.2333f,0.2000f,0.5333f,1,{5,0,0,0},'K'}, {0.2000f,0.2000f,0.6000f,1,{5,0,0,0},'K'},
            {0.4333f,0.4333f,0.7333f,2,{5,5,0,0},'K'}, {0,0.5000f,1.0000f,2,{5,10,0,0},'F'}, {0.4667f,0.4000f,0.7333f,1,{15,0,0,0},'K'},
            {0,0.4333f,0.6667f,1,{10,0,0,0},'S'}, {0,0.6667f,0.7333f,4,{3,3,3,6},'K'}, {0,0.4333f,0.7333f,1,{5,0,0,0},'W'},
            {0,0.4000f,0.9000f,1,{10,0,0,0},'F'}, {0,0.4333f,0.8333f,2,{4,6,0,0},'F'}, {0,0.4000f,0.9000f,1,{10,0,0,0},'W'},
        },
        { // Raphael
            {0,0,0,0,{0,0,0,0},'K'}, {0.2000f,0.2000f,0.5333f,1,{5,0,0,0},'K'}, {0.3333f,0.3667f,0.6000f,1,{7,0,0,0},'K'},
            {0.2667f,0.3333f,0.6667f,2,{6,7,0,0},'K'}, {0,0.5667f,1.0000f,3,{20,15,5,0},'F'}, {0.4000f,0.4333f,0.8667f,2,{8,9,0,0},'K'},
            {0,0.6000f,0.8667f,2,{5,5,0,0},'S'}, {0,0.3333f,0.8667f,1,{18,0,0,0},'K'}, {0,0.7333f,1.0667f,3,{3,1,1,0},'W'},
            {0,0.3000f,0.7000f,1,{15,0,0,0},'F'}, {0,0.2667f,0.6333f,1,{15,0,0,0},'F'}, {0,0.3000f,0.7000f,1,{15,0,0,0},'W'},
        },
        { // Michelangelo
            {0,0,0,0,{0,0,0,0},'K'}, {0.4667f,0.4800f,0.7333f,2,{2,3,0,0},'K'}, {0.5333f,0.4667f,0.9333f,2,{3,3,0,0},'K'},
            {0.6667f,0.5000f,1.0000f,1,{10,0,0,0},'K'}, {0,0.7667f,1.4000f,4,{3,4,4,4},'F'}, {0.3333f,0.4333f,0.7000f,2,{7,8,0,0},'K'},
            {0,0.5000f,0.8667f,1,{10,0,0,0},'S'}, {0,0.4667f,0.6667f,3,{5,5,5,0},'K'}, {0,0.5333f,0.8667f,1,{5,0,0,0},'W'},
            {0,0.4667f,1.0000f,1,{10,0,0,0},'F'}, {0,0.5667f,0.9333f,1,{15,0,0,0},'F'}, {0,0.4667f,1.0000f,1,{10,0,0,0},'W'},
        },
        { // Donatello
            {0,0,0,0,{0,0,0,0},'K'}, {0.2333f,0.2000f,0.5333f,3,{3,1,1,0},'K'}, {0.5333f,0.4000f,0.9333f,2,{2,3,0,0},'K'},
            {0.2000f,0.2333f,0.5333f,3,{4,2,4,0},'K'}, {0,0.7667f,0.9333f,3,{10,3,2,0},'F'}, {0.3333f,0.3333f,0.6667f,3,{12,3,2,0},'K'},
            {0,0.6333f,1.0667f,3,{6,2,2,0},'S'}, {0,0.5000f,0.9333f,3,{7,1,7,0},'K'}, {0,0.6333f,1.0667f,3,{2,1,2,0},'W'},
            {0,0.5333f,1.0333f,3,{20,10,10,0},'F'}, {0,0.4000f,0.7333f,1,{5,0,0,0},'S'}, {0,0.5333f,1.0333f,3,{20,10,10,0},'W'},
        },
        { // Slashuur
            {0,0,0,0,{0,0,0,0},'K'}, {0.3333f,0.3333f,0.8000f,1,{5,0,0,0},'K'}, {0.3333f,0.3333f,0.6000f,1,{10,0,0,0},'K'},
            {0.4000f,0.3667f,0.6667f,1,{15,0,0,0},'K'}, {0,0.5000f,1.0667f,2,{10,10,0,0},'F'}, {0.4000f,0.4000f,0.8000f,1,{15,0,0,0},'K'},
            {0,0.3333f,0.6000f,1,{10,0,0,0},'D'}, {0,0.6000f,1.0000f,3,{5,5,5,0},'F'}, {0,0.5667f,0.8667f,3,{1,2,2,0},'W'},
            {0,0.4000f,0.8000f,1,{30,0,0,0},'F'}, {0,0.4333f,0.9000f,2,{15,15,0,0},'D'}, {0,0.4000f,0.8000f,1,{30,0,0,0},'W'},
        },
        { // Casey
            {0,0,0,0,{0,0,0,0},'K'}, {0.2667f,0.3000f,0.6000f,1,{5,0,0,0},'K'}, {0.2667f,0.3000f,0.6667f,1,{5,0,0,0},'K'},
            {0.2333f,0.2667f,0.6000f,1,{10,0,0,0},'K'}, {0,0.3667f,1.0667f,1,{15,0,0,0},'F'}, {0.5000f,0.5000f,1.0000f,1,{15,0,0,0},'K'},
            {0,0.4333f,1.2000f,1,{10,0,0,0},'S'}, {0,0.6667f,1.0667f,1,{15,0,0,0},'K'}, {0,0.6000f,1.0000f,1,{5,0,0,0},'W'},
            {0,0.5333f,1.0333f,1,{10,0,0,0},'F'}, {0,0.4333f,1.0000f,1,{5,0,0,0},'S'}, {0,0.5333f,1.0333f,1,{10,0,0,0},'W'},
        },
        { // Karai
            {0,0,0,0,{0,0,0,0},'K'}, {0.2333f,0.2333f,0.5667f,2,{2,3,0,0},'K'}, {0.2667f,0.2333f,0.6000f,1,{5,0,0,0},'K'},
            {0.1667f,0.1667f,0.5333f,1,{10,0,0,0},'K'}, {0,0.5333f,0.8667f,2,{7,8,0,0},'F'}, {0.3333f,0.3333f,0.6667f,2,{7,8,0,0},'K'},
            {0,0.3000f,0.8667f,2,{5,5,0,0},'Z'}, {0,0.4000f,0.8667f,4,{3,4,3,5},'K'}, {0,0.4333f,0.8667f,2,{4,1,0,0},'F'},
            {0,0.3333f,1.0333f,2,{15,15,0,0},'F'}, {0,0.5667f,1.0000f,1,{10,0,0,0},'F'}, {0,0.3333f,1.0333f,2,{15,15,0,0},'W'},
        },
        { // Splinter
            {0,0,0,0,{0,0,0,0},'K'}, {0.2333f,0.2667f,0.5333f,1,{5,0,0,0},'K'}, {0.3333f,0.3000f,0.6667f,1,{5,0,0,0},'K'},
            {0.3333f,0.3000f,0.6667f,1,{10,0,0,0},'K'}, {0,0.4000f,0.8000f,1,{15,0,0,0},'F'}, {0.4000f,0.3667f,0.7333f,1,{15,0,0,0},'K'},
            {0,0.3667f,0.8000f,1,{10,0,0,0},'P'}, {0,0.5000f,1.0000f,2,{7,8,0,0},'K'}, {0,0.6000f,1.1333f,1,{5,0,0,0},'W'},
            {0,0.8667f,1.4000f,1,{15,0,0,0},'F'}, {0,0.3667f,0.8333f,2,{10,10,0,0},'P'}, {0,0.8667f,1.4000f,1,{15,0,0,0},'W'},
        },
    };

    // Earliest active hit time; paired with MOVEDATA::m_fLastHitEnd to draw
    // an accurate active-window envelope without bloating the runtime table.
    static const float s_aafFirstHit[PLAYERID::ID_MAX][CCA::MOVE_NUM] =
    {
        {0, .1000f,.1000f,.2333f,.1667f,.2667f,.2667f,.2333f,.2000f,.3000f,.2667f,.3000f},
        {0, .1000f,.2000f,.0600f,.1000f,.2000f,.3000f,.1667f,.1000f,.1667f,.1667f,.1667f},
        {0, .1600f,.1600f,.1333f,.1667f,.1667f,.1333f,.1333f,.4000f,.2333f,.1000f,.2333f},
        {0, .1333f,.1667f,.0667f,.2000f,.1933f,.4000f,.2333f,.1000f,.2333f,.1333f,.2333f},
        {0, .2000f,.2333f,.2333f,.2333f,.2667f,.1333f,.2333f,.2333f,.3000f,.2667f,.3000f},
        {0, .1667f,.1333f,.1667f,.2000f,.2667f,.3000f,.3667f,.3667f,.3667f,.2667f,.3667f},
        {0, .0333f,.1000f,.0333f,.2000f,.1667f,.1000f,.0667f,.2000f,.2333f,.2000f,.2333f},
        {0, .1333f,.1667f,.1333f,.1333f,.1000f,.2000f,.0667f,.1000f,.3667f,.2333f,.3667f},
    };

    static int32 s_iEditorCharacter = PLAYERID::ID_LEO;

    static int32 ValidCharacter(int32 character)
    {
        return ((character >= PLAYERID::ID_START) && (character < PLAYERID::ID_MAX)) ? character : PLAYERID::ID_LEO;
    };

    static const char* CharacterName(int32 character)
    {
        static const char* s_names[PLAYERID::ID_MAX] =
        { "Leonardo", "Raphael", "Michelangelo", "Donatello", "Slashuur", "Casey", "Karai", "Splinter" };
        return s_names[ValidCharacter(character)];
    };

    static const char* CharacterKey(int32 character)
    {
        static const char* s_keys[PLAYERID::ID_MAX] =
        { "leo", "rap", "mic", "don", "sla", "cas", "kar", "spl" };
        return s_keys[ValidCharacter(character)];
    };

    static const char* CharacterShortName(int32 character)
    {
        static const char* s_names[PLAYERID::ID_MAX] =
        { "LEO", "RAP", "MIC", "DON", "SLA", "CAS", "KAR", "SPL" };
        return s_names[ValidCharacter(character)];
    };

    static int32 CharacterFromKey(const char* key)
    {
        for (int32 character = PLAYERID::ID_START; character < PLAYERID::ID_MAX; ++character)
        {
            if (std::strcmp(key, CharacterKey(character)) == 0)
                return character;
        };
        return -1;
    };

    static const MOVEDATA& MoveData(int32 character, CCA::MOVE move)
    {
        int32 m = ((move >= CCA::MOVE_NONE) && (move < CCA::MOVE_NUM)) ? static_cast<int32>(move) : 0;
        return s_aaMoveData[ValidCharacter(character)][m];
    };

    // "2 hits, launch, power 5+10" from the selected character's real data.
    static void MoveSummary(int32 character, CCA::MOVE move, char* pszBuffer, size_t capacity)
    {
        const MOVEDATA& h = MoveData(character, move);
        if (h.m_nHit == 0)
        {
            std::snprintf(pszBuffer, capacity, "%s", "the string ends here");
            return;
        };

        char szPower[32] = "";
        size_t len = 0;
        for (int32 i = 0; i < h.m_nHit; ++i)
        {
            int n = std::snprintf(szPower + len, sizeof(szPower) - len, "%s%d", (i ? "+" : ""), h.m_anPower[i]);
            if (n > 0)
                len += static_cast<size_t>(n);
        };

        const char* pszReaction = "knock";
        switch (h.m_reaction)
        {
        case 'F': pszReaction = "launch"; break;
        case 'S': pszReaction = "stun 4 s"; break;
        case 'D': pszReaction = "dindle"; break;
        case 'P': pszReaction = "sleep"; break;
        case 'Z': pszReaction = "freeze"; break;
        case 'W': pszReaction = "knock + wave"; break;
        default: break;
        };

        std::snprintf(pszBuffer, capacity, "%d hit%s, %s, power %s", h.m_nHit, (h.m_nHit > 1 ? "s" : ""), pszReaction, szPower);
    };


    enum PRESET
    {
        PRESET_SHOWCASE = 0,
        PRESET_CLASSIC,
        PRESET_BUILD1,
        PRESET_BUILD2,
        PRESET_BUILD3,
        PRESET_CUSTOM,
        PRESET_NUM,
        BUILD_NUM = 3,
    };

    static const char* s_apszPreset[PRESET_NUM] = { "Showcase mix", "Classic path (A A B B B)", "Build 1", "Build 2", "Build 3", "Custom" };

    struct PRESETDATA
    {
        int32 m_nLength;
        CCA::MOVE m_aSlot[CCA::SLOT_MAX][CCA::BUTTON_NUM];   // [slot][button], BUTTON_NONE column unused
        uint8 m_auCut[CCA::SLOT_MAX];                         // cut links slot i -> i+1, bit (from-1)*2 + (to-1)
    };


    static uint8 LinkBit(CCA::BUTTON from, CCA::BUTTON to)
    {
        return static_cast<uint8>(1u << (((from - 1) * 2) + (to - 1)));
    };

    static const PRESETDATA s_aPresetData[PRESET_BUILD1] =
    {
        // Showcase mix: every slot plays a different retail move per button.
        //   W-W-S = A > AA > AAC     S-W-W = B (charge) > AA > AABB
        //   W-S-W = A > AAB > AABB   S-S-W = B (charge) > AAB > AABB
        { 4, {
            { CCA::MOVE_NONE, CCA::MOVE_A,     CCA::MOVE_CHARGE },
            { CCA::MOVE_NONE, CCA::MOVE_AA,    CCA::MOVE_AAB    },
            { CCA::MOVE_NONE, CCA::MOVE_AABB,  CCA::MOVE_AAC    },
            { CCA::MOVE_NONE, CCA::MOVE_AABBB, CCA::MOVE_AABC   },
            { CCA::MOVE_NONE, CCA::MOVE_NONE,  CCA::MOVE_NONE   },
            { CCA::MOVE_NONE, CCA::MOVE_NONE,  CCA::MOVE_NONE   },
        } },

        // Classic path: the retail W W S S S string through the new router,
        // for a like-for-like BEFORE / AFTER comparison.
        { 5, {
            { CCA::MOVE_NONE, CCA::MOVE_A,     CCA::MOVE_CHARGE },
            { CCA::MOVE_NONE, CCA::MOVE_AA,    CCA::MOVE_NONE   },
            { CCA::MOVE_NONE, CCA::MOVE_NONE,  CCA::MOVE_AAB    },
            { CCA::MOVE_NONE, CCA::MOVE_NONE,  CCA::MOVE_AABB   },
            { CCA::MOVE_NONE, CCA::MOVE_NONE,  CCA::MOVE_AABBB  },
            { CCA::MOVE_NONE, CCA::MOVE_NONE,  CCA::MOVE_NONE   },
        } },
    };


    enum RECOVERY
    {
        RECOVERY_FULL = 0,      // finishers keep 90% of their motion before the next move
        RECOVERY_LAST_HIT,      // finishers can be cancelled right after their last hit
        RECOVERY_NUM,
    };


    struct CHAIN
    {
        const CPlayerCharacter* m_pChr;
        int32               m_character;    // copied while m_pChr is live; HUD must never dereference a retained pointer
        bool                m_bHuman;
        bool                m_bActive;
        bool                m_bClosed;
        int32               m_nSlot;
        CCA::MOVE           m_move;
        PLAYERTYPES::STATUS m_status;
        int32               m_nRepeat;
        CCA::BUTTON         m_latched;
        bool                m_bRefused;     // the last press was not used (HUD)
        float               m_fEndTime;     // when the string ended (HUD fade)
        CCA::ROUTEINFO      m_info;
    };


    struct CHARACTERSTATE
    {
        int32      m_iPreset;
        PRESETDATA m_profile;
        PRESETDATA m_aBuild[BUILD_NUM];
        bool       m_abBuild[BUILD_NUM];
    };

    struct STATE
    {
        bool      m_bEnabled;
        CHARACTERSTATE m_aCharacter[PLAYERID::ID_MAX];
        bool      m_bSandbox;           // false = crystal unlocks as retail
        int32     m_iRecovery;
        int32     m_nMaxRepeat;         // same move in a row; SLOT_MAX = no limit
        bool      m_bExperimental;
        int32     m_iHudMode;           // 0 off, 1 fade after the string, 2 always
        float     m_fBadgeStart;
        CHAIN     m_aChain[GAMETYPES::PLAYERS_MAX];
    };


    static STATE s_cca;
    static bool s_bInit = false;


    static CHARACTERSTATE& CharacterState(STATE& st, int32 character)
    {
        return st.m_aCharacter[ValidCharacter(character)];
    };

    static const CHARACTERSTATE& CharacterState(const STATE& st, int32 character)
    {
        return st.m_aCharacter[ValidCharacter(character)];
    };

    static CHARACTERSTATE& EditorState(STATE& st)
    {
        return CharacterState(st, s_iEditorCharacter);
    };

    static const CHARACTERSTATE& EditorState(const STATE& st)
    {
        return CharacterState(st, s_iEditorCharacter);
    };

    static void ApplyPreset(CHARACTERSTATE& cs, int32 iPreset)
    {
        if ((iPreset < 0) || (iPreset >= PRESET_CUSTOM))
            return;

        if (iPreset >= PRESET_BUILD1)
        {
            if (!cs.m_abBuild[iPreset - PRESET_BUILD1])
                return;     // empty build: nothing to load
            cs.m_profile = cs.m_aBuild[iPreset - PRESET_BUILD1];
        }
        else
        {
            cs.m_profile = s_aPresetData[iPreset];
        };
        cs.m_iPreset = iPreset;
    };


    // next loadable preset (skips empty builds)
    static void CyclePreset(CHARACTERSTATE& cs, int32 step)
    {
        int32 p = ((cs.m_iPreset >= PRESET_CUSTOM) ? ((step > 0) ? -1 : PRESET_CUSTOM) : cs.m_iPreset);
        for (int32 i = 0; i < PRESET_CUSTOM; ++i)
        {
            p += ((step < 0) ? -1 : 1);
            if (p < 0)
                p = PRESET_CUSTOM - 1;
            if (p >= PRESET_CUSTOM)
                p = 0;
            if ((p < PRESET_BUILD1) || cs.m_abBuild[p - PRESET_BUILD1])
            {
                ApplyPreset(cs, p);
                return;
            };
        };
    };


    static void ResetChain(CHAIN& c, const char* pszResult, bool bKeepRefusal = false)
    {
        bool bRefused = (bKeepRefusal && c.m_bRefused);
        bool bHuman = c.m_bHuman;
        const CPlayerCharacter* pChr = c.m_pChr;
        int32 character = c.m_character;
        CCA::ROUTEINFO info = c.m_info;

        std::memset(&c, 0, sizeof(c));
        c.m_bHuman = bHuman;
        c.m_pChr = pChr;
        c.m_character = (pChr ? character : PLAYERID::ID_INVALID);
        c.m_move = CCA::MOVE_NONE;
        c.m_status = PLAYERTYPES::STATUS_INVALID;
        c.m_latched = CCA::BUTTON_NONE;

        // keep the finished string on screen until the next one starts
        c.m_fEndTime = CGameProperty::GetTotalElapsedTime();
        c.m_info = info;
        c.m_info.m_bActive = false;
        c.m_bRefused = bRefused;
        if (pszResult && !bRefused)
            std::snprintf(c.m_info.m_szLastResult, sizeof(c.m_info.m_szLastResult), "%s", pszResult);
    };


    static void LoadSettings(STATE& st);
    static void ResetBoardCursor(void);


    static STATE& St(void)
    {
        if (!s_bInit)
        {
            s_bInit = true;
            std::memset(&s_cca, 0, sizeof(s_cca));
            s_cca.m_bEnabled = false;
            s_cca.m_bSandbox = false;
            s_cca.m_iRecovery = RECOVERY_FULL;
            s_cca.m_nMaxRepeat = 2;
            s_cca.m_bExperimental = false;
            s_cca.m_iHudMode = 1;
            s_cca.m_fBadgeStart = -1000.0f;
            for (int32 character = PLAYERID::ID_START; character < PLAYERID::ID_MAX; ++character)
                ApplyPreset(CharacterState(s_cca, character), PRESET_SHOWCASE);
            for (CHAIN& c : s_cca.m_aChain)
                ResetChain(c, nullptr);
            LoadSettings(s_cca);
        };

        return s_cca;
    };


    static float Now(void)
    {
        return CGameProperty::GetTotalElapsedTime();
    };


    // TMNT2_combo.log next to the game: one line per router decision, for
    // Combat Lab comparisons and bug reports.
    static CPCDebugLogFile& ComboLog(void)
    {
        static CPCDebugLogFile s_log("TMNT2_combo.log");
        return s_log;
    };


    static void LogLine(const CPlayerCharacter& rPlayerChr, const char* pszEvent, const char* pszDetail)
    {
        ComboLog().Write("t=%8.3f P%d %-8s %s", Now(), rPlayerChr.GetPlayerNo() + 1, pszEvent, pszDetail);
    };


    static bool IsMoveStatus(PLAYERTYPES::STATUS status)
    {
        return (((status >= PLAYERTYPES::STATUS_ATTACK_A) && (status <= PLAYERTYPES::STATUS_ATTACK_AABBC)) ||
                (status == PLAYERTYPES::STATUS_ATTACK_B_CHARGE) ||
                (status == PLAYERTYPES::STATUS_ATTACK_B) ||
                (status == PLAYERTYPES::STATUS_ATTACK_RUN));
    };


    static CCA::MOVE MoveFromStatus(PLAYERTYPES::STATUS status)
    {
        for (int32 i = 1; i < CCA::MOVE_NUM; ++i)
        {
            if (s_aMove[i].m_status == status)
                return s_aMove[i].m_move;
        };
        return CCA::MOVE_NONE;
    };


    static const char* ButtonName(CCA::BUTTON button)
    {
        return ((button == CCA::BUTTON_WEAK) ? "W" : ((button == CCA::BUTTON_STRONG) ? "S" : "-"));
    };


    static bool IsUnlocked(CCA::MOVE move)
    {
        if (St().m_bSandbox)
            return true;

        // the retail gates from PlayerStatusAttack.cpp, per move
        const auto& secret = CGameData::Record().Secret();
        switch (move)
        {
        case CCA::MOVE_AAC:   return (secret.GetAttackLevel() >= 1);
        case CCA::MOVE_AABB:  return (secret.GetAttackLevel() >= 2);
        case CCA::MOVE_AABC:  return (secret.GetDefenceLevel() >= 2);
        case CCA::MOVE_AABBB: return (secret.GetAerialLevel() >= 3);
        case CCA::MOVE_AABBC: return (secret.GetChargeLevel() >= 3);
        default:              return true;
        };
    };


    static float ConnectTime(int32 character, CCA::MOVE move)
    {
        const MOVEDATA& info = MoveData(character, move);
        if (info.m_fChainTime > 0.0f)
        {
            // Some non-Leonardo retail chains open a few frames before their
            // final hit sphere closes. That is safe in the authored tree but
            // can overlap arbitrary custom moves, so clamp custom routing to
            // the end of the active hit window.
            return ((info.m_fChainTime < info.m_fLastHitEnd) ? info.m_fLastHitEnd : info.m_fChainTime);
        };

        // No authored chain block: a retail finisher. Wait for its recovery
        // (90% of the motion), or only for its last hit sphere to close; in
        // both cases never before the last hit (AABBB's 4th hit ends at
        // 0.667 s, after 90% of its 0.733 s) and at least a frame before the
        // motion ends (CAttackCommon::OnRun returns to IDLE there).
        const float FRAME = (1.0f / 60.0f);
        float fTime = info.m_fLastHitEnd + FRAME;
        if ((St().m_iRecovery == RECOVERY_FULL) && ((info.m_fDuration * 0.9f) > fTime))
            fTime = info.m_fDuration * 0.9f;
        if (fTime > (info.m_fDuration - FRAME))
            fTime = info.m_fDuration - FRAME;
        return fTime;
    };


    static float LateWindow(void)
    {
        // Same rule as the chain window of Combo Assist and Combat Overhaul 17:
        // the longer of the active ones; retail = 0 (decided at the instant).
        float fWindow = (CPCModFeatures::IsComboAssistEnabled() ? 0.30f : 0.0f);
        if (CCombatOverhaul::GetComboLateWindow() > fWindow)
            fWindow = CCombatOverhaul::GetComboLateWindow();
        return fWindow;
    };


    // the Custom Combo Architect package (feature flag) and the Debug Tools
    // menu it lives in; without either the retail tree always runs
    static bool IsPackageEnabled(void)
    {
        return (CPCModFeatures::IsDebugToolsEnabled() && CPCModFeatures::IsCustomComboEnabled());
    };


    static bool IsEligible(const CPlayerCharacter& rPlayerChr)
    {
        if (!St().m_bEnabled || !IsPackageEnabled())
            return false;

        if ((rPlayerChr.GetID() < PLAYERID::ID_START) || (rPlayerChr.GetID() >= PLAYERID::ID_MAX))
            return false;

        // Shredder shares Leonardo's player ID for save/team compatibility but
        // uses the boss's compact motion set, not Leonardo's combo-board data.
        if ((rPlayerChr.GetID() == PLAYERID::ID_LEO) &&
            (rPlayerChr.GetCostume() == GAMETYPES::COSTUME_SHREDDER) &&
            CPCModFeatures::IsPlayableShredderEnabled())
            return false;

        int32 no = rPlayerChr.GetPlayerNo();
        if ((no < 0) || (no >= GAMETYPES::PLAYERS_MAX))
            return false;

        const CHAIN& c = St().m_aChain[no];
        return (c.m_bHuman && (c.m_pChr == &rPlayerChr));
    };


    static CHAIN* ChainOf(const CPlayerCharacter& rPlayerChr)
    {
        int32 no = rPlayerChr.GetPlayerNo();
        if ((no < 0) || (no >= GAMETYPES::PLAYERS_MAX))
            return nullptr;
        return &St().m_aChain[no];
    };


    static void PushHistory(CHAIN& c, CCA::MOVE move, CCA::BUTTON button)
    {
        CCA::ROUTEINFO& info = c.m_info;
        if (info.m_nHistory < CCA::HISTORY_MAX)
        {
            info.m_aMove[info.m_nHistory] = move;
            info.m_aButton[info.m_nHistory] = button;
            ++info.m_nHistory;
        };
        info.m_bActive = true;
    };


    static void BeginChain(CHAIN& c, CCA::MOVE move, CCA::BUTTON button)
    {
        ResetChain(c, nullptr);
        c.m_info.m_nHistory = 0;
        c.m_bActive = true;
        c.m_nSlot = 0;
        c.m_move = move;
        c.m_status = s_aMove[move].m_status;
        c.m_nRepeat = 1;
        PushHistory(c, move, button);
        std::snprintf(c.m_info.m_szLastResult, sizeof(c.m_info.m_szLastResult), "slot 1 %s: %s",
                      ButtonName(button), s_aMove[move].m_pszMotion);
    };


    // Enters the retail status of a move. The status' own OnAttach plays the
    // motion and runs every retail / overhaul hook; only the entry rule
    // (which status may follow which) is bypassed.
    static void PlayMove(CPlayerCharacter& rPlayerChr, CCA::MOVE move)
    {
        const CCA::MOVEINFO& info = s_aMove[move];
        bool bSameStatus = (rPlayerChr.GetStatus() == info.m_status);

        rPlayerChr.ForceChangeStatus(info.m_status);

        if (move == CCA::MOVE_B)
        {
            // CAttackB normally continues the motion its charge status started;
            // played straight from a string it starts the motion itself, with
            // no charge (phase zero: no wave, no power bonus) and the charge
            // gauge hidden.
            rPlayerChr.ChangeMotion(info.m_pszMotion, true);
            CAccumulateModule* pModule = static_cast<CAccumulateModule*>(rPlayerChr.GetModule(MODULETYPE::ACCUMULATE));
            if (pModule)
            {
                pModule->SetStepZero();
                pModule->SetDrawOff();
            };
        }
        else if (bSameStatus)
        {
            // the same move again: restart its motion (ChangeMotion keeps a
            // motion that is already playing unless forced)
            rPlayerChr.ChangeMotion(info.m_pszMotion, true);
        };
    };


    // Keeps the chain in step with the character: a status the router did
    // not choose (hit, dash cancel, motion end, retail opener) ends or starts it.
    static void SyncChain(CPlayerCharacter& rPlayerChr, CHAIN& c)
    {
        PLAYERTYPES::STATUS status = rPlayerChr.GetStatus();

        if (c.m_pChr != &rPlayerChr)
        {
            c.m_pChr = &rPlayerChr;
            c.m_character = rPlayerChr.GetID();
            ResetChain(c, (c.m_bActive ? "character changed" : nullptr));
        };

        if (c.m_bActive && (status != c.m_status))
        {
            // the charge is released: the string goes on from the released B
            if ((c.m_move == CCA::MOVE_CHARGE) && (status == PLAYERTYPES::STATUS_ATTACK_B))
            {
                // timing from here on is the B motion's (the slot keeps its
                // "B (hold)" label in the history)
                c.m_status = status;
                c.m_move = CCA::MOVE_B;
                c.m_nRepeat = 1;
                return;
            };

            const char* pszReason = "interrupted";
            if ((status == PLAYERTYPES::STATUS_IDLE) || (status == PLAYERTYPES::STATUS_WALK) || (status == PLAYERTYPES::STATUS_RUN))
                pszReason = (c.m_bClosed ? "string ended" : "string complete");
            else if ((status >= PLAYERTYPES::STATUS_DASH_CANCEL) && (status <= PLAYERTYPES::STATUS_DASH_FINISH))
                pszReason = "dash cancel";
            else if ((status >= PLAYERTYPES::STATUS_KNOCK_FRONT) && (status <= PLAYERTYPES::STATUS_DEAD_FLYAWAY))
                pszReason = "interrupted by a hit";
            else if ((status >= PLAYERTYPES::STATUS_GUARD_READY) && (status <= PLAYERTYPES::STATUS_GUARD_FINISH))
                pszReason = "guard";

            LogLine(rPlayerChr, "END", pszReason);
            // a refused press keeps its reason on the board and the HUD
            ResetChain(c, pszReason, true);
        };

        if (!c.m_bActive && IsMoveStatus(status))
        {
            // a retail opener (A, charge, run attack, Combat Overhaul's attack
            // out of guard / dash) starts the string at slot 1
            CCA::BUTTON button = ((status == PLAYERTYPES::STATUS_ATTACK_A) ? CCA::BUTTON_WEAK : CCA::BUTTON_STRONG);
            if (status == PLAYERTYPES::STATUS_ATTACK_RUN)
                button = CCA::BUTTON_NONE;
            BeginChain(c, MoveFromStatus(status), button);
            LogLine(rPlayerChr, "OPEN", c.m_info.m_szLastResult);
        };
    };


    static void Route(CPlayerCharacter& rPlayerChr, CHAIN& c)
    {
        CCA::BUTTON button = c.m_latched;
        c.m_latched = CCA::BUTTON_NONE;

        char szReason[64];
        CCA::BUTTON buttonNow = ((c.m_info.m_nHistory > 0) ? c.m_info.m_aButton[c.m_info.m_nHistory - 1] : CCA::BUTTON_NONE);
        CCA::MOVE next = CCA::PreviewRoute(c.m_nSlot + 1, button, c.m_move, c.m_nRepeat,
                                           szReason, sizeof(szReason), buttonNow, rPlayerChr.GetID());
        if (next == CCA::MOVE_NONE)
        {
            c.m_bClosed = true;
            c.m_bRefused = true;
            c.m_fEndTime = Now();
            std::snprintf(c.m_info.m_szLastResult, sizeof(c.m_info.m_szLastResult), "%s", szReason);
            LogLine(rPlayerChr, "REFUSED", szReason);
            return;
        };

        char szFrom[48];
        std::snprintf(szFrom, sizeof(szFrom), "%s at %.3f", s_aMove[c.m_move].m_pszMotion, rPlayerChr.GetMotionTime());

        c.m_nRepeat = ((next == c.m_move) ? (c.m_nRepeat + 1) : 1);
        c.m_nSlot += 1;
        c.m_move = next;
        c.m_status = s_aMove[next].m_status;

        PlayMove(rPlayerChr, next);
        PushHistory(c, next, button);

        std::snprintf(c.m_info.m_szLastResult, sizeof(c.m_info.m_szLastResult), "slot %d %s: %s",
                      c.m_nSlot + 1, ButtonName(button), s_aMove[next].m_pszMotion);

        char szLine[128];
        std::snprintf(szLine, sizeof(szLine), "%s (from %s)", c.m_info.m_szLastResult, szFrom);
        LogLine(rPlayerChr, "ROUTE", szLine);
    };


    // ---- menu ----

    enum ITEM
    {
        ITEM_ENABLE = 0,
        ITEM_CHARACTER,
        ITEM_PRESET,
        ITEM_LENGTH,
        ITEM_SLOT_FIRST,
        ITEM_SLOT_LAST = ITEM_SLOT_FIRST + (CCA::SLOT_MAX * 2) - 1,
        ITEM_RULE_CRYSTAL,
        ITEM_RULE_RECOVERY,
        ITEM_RULE_REPEAT,
        ITEM_RULE_EXPERIMENTAL,
        ITEM_HUD,
        ITEM_STATUS_MODE,
        ITEM_STATUS_STRING,
        ITEM_STATUS_RESULT,
        ITEM_RESET_DEFAULT,
        ITEM_RESTORE_RETAIL,
        ITEM_NUM,
    };


    static bool IsOffered(int32 nSlot, CCA::MOVE move)
    {
        const CCA::MOVEINFO& info = s_aMove[move];
        if (move == CCA::MOVE_NONE)
            return (nSlot > 0);     // slot 1 always plays something
        if (info.m_bExperimental && !St().m_bExperimental)
            return false;
        return ((nSlot == 0) ? info.m_bOpener : info.m_bFollowUp);
    };


    static CCA::MOVE CycleMove(int32 nSlot, CCA::MOVE move, int32 direction)
    {
        int32 m = static_cast<int32>(move);
        for (int32 i = 0; i < CCA::MOVE_NUM; ++i)
        {
            m += ((direction < 0) ? -1 : 1);
            if (m < 0)
                m = CCA::MOVE_NUM - 1;
            if (m >= CCA::MOVE_NUM)
                m = 0;
            if (IsOffered(nSlot, static_cast<CCA::MOVE>(m)))
                return static_cast<CCA::MOVE>(m);
        };
        return move;
    };


    static void FormatString(const CHAIN& c, char* pszBuffer, size_t capacity)
    {
        size_t len = 0;
        pszBuffer[0] = '\0';
        for (int32 i = 0; i < c.m_info.m_nHistory; ++i)
        {
            int n = std::snprintf(pszBuffer + len, capacity - len, "%s%s %s", (i ? " > " : ""),
                                  ButtonName(c.m_info.m_aButton[i]), s_aMove[c.m_info.m_aMove[i]].m_pszMotion);
            if ((n < 0) || (static_cast<size_t>(n) >= (capacity - len)))
                break;
            len += static_cast<size_t>(n);
        };
        if (!c.m_info.m_nHistory)
            std::snprintf(pszBuffer, capacity, "%s", "-");
    };


    static int32 HumanPlayerNo(void)
    {
        for (int32 i = 0; i < GAMETYPES::PLAYERS_MAX; ++i)
        {
            if (St().m_aChain[i].m_bHuman && St().m_aChain[i].m_pChr)
                return i;
        };
        return 0;
    };
}; /* namespace */


/*static*/ bool CCustomComboArchitect::IsEnabled(void)
{
    return St().m_bEnabled;
};


/*static*/ void CCustomComboArchitect::SetEnabled(bool bEnable)
{
    STATE& st = St();
    st.m_bEnabled = (bEnable && IsPackageEnabled());
    st.m_fBadgeStart = (CGameStage::GetCurrent() ? Now() : 0.0f);
    for (CHAIN& c : st.m_aChain)
        ResetChain(c, (st.m_bEnabled ? "custom combos ON" : (bEnable ? "package not enabled in T2 Mod Manager" : "retail combo tree")));
};


/*static*/ const CCustomComboArchitect::MOVEINFO& CCustomComboArchitect::GetMoveInfoForCharacter(int32 character, MOVE move)
{
    if ((move < 0) || (move >= MOVE_NUM))
        move = MOVE_NONE;
    static MOVEINFO s_info[PLAYERID::ID_MAX][MOVE_NUM];
    static bool s_bMoveInfoInit = false;
    if (!s_bMoveInfoInit)
    {
        s_bMoveInfoInit = true;
        for (int32 c = PLAYERID::ID_START; c < PLAYERID::ID_MAX; ++c)
        {
            for (int32 m = MOVE_NONE; m < MOVE_NUM; ++m)
            {
                s_info[c][m] = s_aMove[m];
                const MOVEDATA& data = MoveData(c, static_cast<MOVE>(m));
                s_info[c][m].m_fChainTime = data.m_fChainTime;
                s_info[c][m].m_fLastHitEnd = data.m_fLastHitEnd;
                s_info[c][m].m_fDuration = data.m_fDuration;
            };
        };
    };
    return s_info[ValidCharacter(character)][move];
};


/*static*/ const CCustomComboArchitect::MOVEINFO& CCustomComboArchitect::GetMoveInfo(MOVE move)
{
    return GetMoveInfoForCharacter(s_iEditorCharacter, move);
};


/*static*/ int32 CCustomComboArchitect::GetEditorCharacter(void)
{
    return s_iEditorCharacter;
};


/*static*/ void CCustomComboArchitect::SetEditorCharacter(int32 character)
{
    s_iEditorCharacter = ValidCharacter(character);
    ResetBoardCursor();
};


/*static*/ CCustomComboArchitect::MOVE
CCustomComboArchitect::PreviewRoute(int32 nSlot, BUTTON button, MOVE moveCurrent, int32 nRepeat,
                                    char* pszReason, size_t capacity, BUTTON buttonCurrent, int32 character)
{
    STATE& st = St();
    const CHARACTERSTATE& cs = CharacterState(st, (character < 0) ? s_iEditorCharacter : character);

    if ((button != BUTTON_WEAK) && (button != BUTTON_STRONG))
    {
        std::snprintf(pszReason, capacity, "%s", "no button");
        return MOVE_NONE;
    };

    if ((nSlot < 0) || (nSlot >= cs.m_profile.m_nLength))
    {
        std::snprintf(pszReason, capacity, "end of string (%d slots)", cs.m_profile.m_nLength);
        return MOVE_NONE;
    };

    MOVE move = cs.m_profile.m_aSlot[nSlot][button];
    const MOVEINFO& info = GetMoveInfoForCharacter((character < 0) ? s_iEditorCharacter : character, move);

    if (move == MOVE_NONE)
    {
        std::snprintf(pszReason, capacity, "slot %d %s is empty", nSlot + 1, ButtonName(button));
        return MOVE_NONE;
    };

    if ((nSlot == 0) ? !info.m_bOpener : !info.m_bFollowUp)
    {
        std::snprintf(pszReason, capacity, "%s cannot be slot %d", info.m_pszMotion, nSlot + 1);
        return MOVE_NONE;
    };

    if (info.m_bExperimental && !st.m_bExperimental)
    {
        std::snprintf(pszReason, capacity, "%s: experimental moves are off", info.m_pszMotion);
        return MOVE_NONE;
    };

    if (!IsUnlocked(move))
    {
        std::snprintf(pszReason, capacity, "%s locked (crystal upgrade)", info.m_pszMotion);
        return MOVE_NONE;
    };

    // cut link from the node the string is on to this one
    if ((nSlot > 0) && ((buttonCurrent == BUTTON_WEAK) || (buttonCurrent == BUTTON_STRONG)) &&
        (cs.m_profile.m_auCut[nSlot - 1] & LinkBit(buttonCurrent, button)))
    {
        MOVE from = cs.m_profile.m_aSlot[nSlot - 1][buttonCurrent];
        std::snprintf(pszReason, capacity, "link cut: %s > %s", s_aMove[from].m_pszName, info.m_pszName);
        return MOVE_NONE;
    };

    if ((move == moveCurrent) && (nRepeat >= st.m_nMaxRepeat))
    {
        std::snprintf(pszReason, capacity, "%s: repeat limit (%d in a row)", info.m_pszMotion, st.m_nMaxRepeat);
        return MOVE_NONE;
    };

    std::snprintf(pszReason, capacity, "%s", "ok");
    return move;
};


/*static*/ bool CCustomComboArchitect::OwnsChain(const CPlayerCharacter& rPlayerChr)
{
    return IsEligible(rPlayerChr);
};


/*static*/ void CCustomComboArchitect::OnManipulatorInput(CPlayerCharacter& rPlayerChr, bool bHuman, int32 iAttack)
{
    CHAIN* pChain = ChainOf(rPlayerChr);
    if (!pChain)
        return;

    // Companions may share their owner's player number. Never let an AI
    // manipulator steal/disable the human chain in that shared slot.
    if (!bHuman)
    {
        if (pChain->m_pChr == &rPlayerChr)
            pChain->m_bHuman = false;
        return;
    };
    if (pChain->m_pChr != &rPlayerChr)
    {
        if (pChain->m_bActive)
            ResetChain(*pChain, "character changed");
        pChain->m_pChr = &rPlayerChr;
    };
    pChain->m_character = rPlayerChr.GetID();
    pChain->m_bHuman = true;

    if (!IsEligible(rPlayerChr))
        return;

    CHAIN& c = *pChain;
    SyncChain(rPlayerChr, c);

    if (!c.m_bActive || c.m_bClosed || (iAttack == 0) || (c.m_move == MOVE_CHARGE))
        return;

    // Retail latch rule (CPlayerCharacter::RequestAttackA/B/C): the first
    // press is kept; a Strong press replaces a kept Weak one (A then B is
    // read as the A+B chord). The chord itself counts as Strong.
    BUTTON button = ((iAttack == 1) ? BUTTON_WEAK : BUTTON_STRONG);
    if ((c.m_latched == BUTTON_NONE) || ((c.m_latched == BUTTON_WEAK) && (button == BUTTON_STRONG)))
        c.m_latched = button;
};


/*static*/ bool CCustomComboArchitect::TryOpener(CPlayerCharacter& rPlayerChr, int32 iAttack)
{
    if (!IsEligible(rPlayerChr) || ((iAttack != 1) && (iAttack != 2)))
        return false;

    // a long run keeps the retail run attack (positional opener)
    if ((rPlayerChr.GetStatus() == PLAYERTYPES::STATUS_RUN) && (rPlayerChr.GetStatusDuration() >= 1.0f))
        return false;

    BUTTON button = ((iAttack == 1) ? BUTTON_WEAK : BUTTON_STRONG);
    MOVE move = CharacterState(St(), rPlayerChr.GetID()).m_profile.m_aSlot[0][button];

    // the retail opener for that button: let the retail code play it
    if ((move == MOVE_NONE) ||
        ((button == BUTTON_WEAK) && (move == MOVE_A)) ||
        ((button == BUTTON_STRONG) && (move == MOVE_CHARGE)))
    {
        return false;
    };

    CHAIN* pChain = ChainOf(rPlayerChr);
    char szReason[64];
    if (PreviewRoute(0, button, MOVE_NONE, 0, szReason, sizeof(szReason), BUTTON_NONE, rPlayerChr.GetID()) == MOVE_NONE)
    {
        // a locked / hidden opener falls back to the retail button
        if (pChain)
        {
            std::snprintf(pChain->m_info.m_szLastResult, sizeof(pChain->m_info.m_szLastResult), "%s (retail opener)", szReason);
            pChain->m_bRefused = true;
            pChain->m_fEndTime = Now();
        };
        return false;
    };

    PlayMove(rPlayerChr, move);
    if (pChain)
    {
        pChain->m_pChr = &rPlayerChr;
        pChain->m_character = rPlayerChr.GetID();
        BeginChain(*pChain, move, button);
        LogLine(rPlayerChr, "OPEN", pChain->m_info.m_szLastResult);
    };

    return true;
};


/*static*/ void CCustomComboArchitect::OnPlayerRun(CPlayerCharacter& rPlayerChr)
{
    CHAIN* pChain = ChainOf(rPlayerChr);
    if (!pChain)
        return;

    CHAIN& c = *pChain;
    if (!IsEligible(rPlayerChr))
    {
        if (c.m_bActive)
            ResetChain(c, "retail combo tree");
        return;
    };

    SyncChain(rPlayerChr, c);
    ComboLog().FlushIfDue();

    if (!c.m_bActive || c.m_bClosed || (c.m_move == MOVE_CHARGE) || (rPlayerChr.GetStatus() != c.m_status))
        return;

    // Motion time, not status time: the released charge attack continues the
    // motion its charge started, and a slowed motion reaches it later.
    float fTime = rPlayerChr.GetMotionTime();
    float fConnect = ConnectTime(rPlayerChr.GetID(), c.m_move);
    if (fTime < fConnect)
        return;

    if (c.m_latched != BUTTON_NONE)
    {
        Route(rPlayerChr, c);
        return;
    };

    // no press by the connect point: retail drops later presses, the chain
    // window (Combo Assist / Overhaul 17) keeps it open for a while
    float fWindow = LateWindow();
    if ((fWindow <= 0.0f) || (fTime >= (fConnect + fWindow)) || rPlayerChr.IsMotionEnd())
    {
        c.m_bClosed = true;
        c.m_fEndTime = Now();
        std::snprintf(c.m_info.m_szLastResult, sizeof(c.m_info.m_szLastResult), "no press by slot %d connect point", c.m_nSlot + 1);
        LogLine(rPlayerChr, "CLOSED", c.m_info.m_szLastResult);
        ComboLog().Flush();
    };
};


/*static*/ bool CCustomComboArchitect::GetHudText(int32 nPlayerNo, char* pszLine1, char* pszLine2, size_t capacity)
{
    STATE& st = St();
    if (!st.m_bEnabled || (st.m_iHudMode == 0))
        return false;

    if ((nPlayerNo < 0) || (nPlayerNo >= GAMETYPES::PLAYERS_MAX))
        nPlayerNo = HumanPlayerNo();

    const CHAIN& c = st.m_aChain[nPlayerNo];
    char szString[96];
    FormatString(c, szString, sizeof(szString));

    std::snprintf(pszLine1, capacity, "CUSTOM COMBO %s  %s", (c.m_info.m_bActive ? "|" : "-"), szString);
    std::snprintf(pszLine2, capacity, "%s", c.m_info.m_szLastResult[0] ? c.m_info.m_szLastResult : "press A / B");
    return true;
};


/*static*/ bool CCustomComboArchitect::IsHudEnabled(void)
{
    return (St().m_bEnabled && (St().m_iHudMode != 0));
};


/*static*/ float CCustomComboArchitect::GetBadgeTime(void)
{
    if (!CGameStage::GetCurrent())
        return 1000.0f;

    float fTime = (Now() - St().m_fBadgeStart);
    return ((fTime < 0.0f) ? 1000.0f : fTime);
};


//
//  Debug Tools page
//
/*static*/ int32 CCustomComboArchitect::GetItemNum(void)
{
    return ITEM_NUM;
};


/*static*/ bool CCustomComboArchitect::IsNumericItem(int32 index)
{
    return (index == ITEM_LENGTH) || (index == ITEM_RULE_REPEAT);
};


/*static*/ const char* CCustomComboArchitect::GetItemHeader(int32 index)
{
    switch (index)
    {
    case ITEM_ENABLE:        return "CUSTOM COMBO ARCHITECT v0.4.0 (ALL CHARACTERS)";
    case ITEM_SLOT_FIRST:    return "COMBO SLOTS  (W = WEAK / A,  S = STRONG / B)";
    case ITEM_RULE_CRYSTAL:  return "TRANSITION RULES";
    case ITEM_HUD:           return "DISPLAY";
    case ITEM_STATUS_MODE:   return "LIVE STATUS";
    case ITEM_RESET_DEFAULT: return "ACTIONS";
    default:                 return nullptr;
    };
};


/*static*/ void CCustomComboArchitect::FormatItem(int32 index, char* pszBuffer, size_t capacity)
{
    STATE& st = St();
    CHARACTERSTATE& cs = EditorState(st);

    // Label and value are separated by two or more spaces and a switch value
    // is exactly ON / OFF: the Debug Tools menu relies on both.
    if (index == ITEM_ENABLE)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Custom combos (F5)", st.m_bEnabled ? "ON" : "OFF");
    }
    else if (index == ITEM_CHARACTER)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Edit character", CharacterName(s_iEditorCharacter));
    }
    else if (index == ITEM_PRESET)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Preset", s_apszPreset[cs.m_iPreset]);
    }
    else if (index == ITEM_LENGTH)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %d slots", "String length", cs.m_profile.m_nLength);
    }
    else if ((index >= ITEM_SLOT_FIRST) && (index <= ITEM_SLOT_LAST))
    {
        int32 nSlot = (index - ITEM_SLOT_FIRST) / 2;
        BUTTON button = (((index - ITEM_SLOT_FIRST) % 2) ? BUTTON_STRONG : BUTTON_WEAK);
        MOVE move = cs.m_profile.m_aSlot[nSlot][button];
        const MOVEINFO& info = GetMoveInfoForCharacter(s_iEditorCharacter, move);

        char szLabel[40];
        std::snprintf(szLabel, sizeof(szLabel), "Slot %d %s", nSlot + 1, (button == BUTTON_WEAK) ? "Weak" : "Strong");

        if (nSlot >= cs.m_profile.m_nLength)
        {
            std::snprintf(pszBuffer, capacity, "%-29s  %s", szLabel, "(beyond string length)");
        }
        else if (move == MOVE_NONE)
        {
            std::snprintf(pszBuffer, capacity, "%-29s  %s", szLabel, "-  (string ends)");
        }
        else
        {
            const char* pszTag = "";
            if (!IsUnlocked(move))
                pszTag = "  [LOCKED]";
            else if (info.m_bExperimental)
                pszTag = "  [TEST]";
            char szSummary[48];
            MoveSummary(s_iEditorCharacter, move, szSummary, sizeof(szSummary));
            std::snprintf(pszBuffer, capacity, "%-29s  %s  %s (%s)%s", szLabel, info.m_pszMotion, info.m_pszName, szSummary, pszTag);
        };
    }
    else if (index == ITEM_RULE_CRYSTAL)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Crystal unlocks", st.m_bSandbox ? "Sandbox (all moves)" : "Retail (respect upgrades)");
    }
    else if (index == ITEM_RULE_RECOVERY)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Finisher recovery",
                      (st.m_iRecovery == RECOVERY_FULL) ? "Full (90% of motion)" : "Short (after last hit)");
    }
    else if (index == ITEM_RULE_REPEAT)
    {
        if (st.m_nMaxRepeat >= SLOT_MAX)
            std::snprintf(pszBuffer, capacity, "%-29s  %s", "Same move in a row", "no limit");
        else
            std::snprintf(pszBuffer, capacity, "%-29s  max %d", "Same move in a row", st.m_nMaxRepeat);
    }
    else if (index == ITEM_RULE_EXPERIMENTAL)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Experimental moves (B, Run)", st.m_bExperimental ? "ON" : "OFF");
    }
    else if (index == ITEM_HUD)
    {
        static const char* s_apszHud[] = { "Off", "Fade after the string", "Always" };
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Combo HUD", s_apszHud[st.m_iHudMode % 3]);
    }
    else if (index == ITEM_STATUS_MODE)
    {
        const char* pszMode = (st.m_bEnabled ? "CUSTOM ROUTER (ALL PLAYABLE)" : "RETAIL COMBO TREE");
        if (!IsPackageEnabled())
            pszMode = "RETAIL (package not enabled)";
        std::snprintf(pszBuffer, capacity, "%-29s  %s  |  Overhaul %s", "Attack routing", pszMode,
                      CCombatOverhaul::IsEnabled() ? "AFTER" : "BEFORE");
    }
    else if (index == ITEM_STATUS_STRING)
    {
        char szString[96];
        FormatString(st.m_aChain[HumanPlayerNo()], szString, sizeof(szString));
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Last string", szString);
    }
    else if (index == ITEM_STATUS_RESULT)
    {
        const char* pszResult = st.m_aChain[HumanPlayerNo()].m_info.m_szLastResult;
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Last router result", pszResult[0] ? pszResult : "-");
    }
    else if (index == ITEM_RESET_DEFAULT)
    {
        std::snprintf(pszBuffer, capacity, "%s", "Reset combo to default (Showcase mix)");
    }
    else if (index == ITEM_RESTORE_RETAIL)
    {
        std::snprintf(pszBuffer, capacity, "%s", "Restore original combat (custom combos OFF)");
    }
    else if (capacity > 0)
    {
        pszBuffer[0] = '\0';
    };
};


/*static*/ void CCustomComboArchitect::GetItemHelp(int32 index, const char*& rpszScope, const char*& rpszDescription)
{
    if (index == ITEM_ENABLE)
    {
        rpszScope = "LIVE - ALL PLAYABLE CHARACTERS - HUMAN PLAYER";
        rpszDescription = "ON: every playable character uses their own board. Each Weak or Strong press advances one slot, using that character's retail motion, hits, damage and effects. OFF: the retail combo tree. F5 switches at any time. Independent of F6 (Combat Overhaul).";
    }
    else if (index == ITEM_CHARACTER)
    {
        rpszScope = "EDITOR - LEFT / RIGHT TO CHOOSE";
        rpszDescription = "Selects which independent board and saved builds you are editing. Leonardo, Raphael, Michelangelo, Donatello, Slashuur, Casey, Karai and Splinter are supported. AI companions and recorded demos keep the retail tree.";
    }
    else if (index == ITEM_PRESET)
    {
        rpszScope = "LIVE";
        rpszDescription = "Showcase mix: a different move on every slot and button (W-W-S = A, AA, AAC; W-S-W = A, AAB, AABB). Classic path: the retail W W S S S string (A, AA, AAB, AABB, AABBB) through the new router, for comparison. Editing a slot switches to Custom.";
    }
    else if (index == ITEM_LENGTH)
    {
        rpszScope = "LIVE";
        rpszDescription = "How many presses one string can take (3 to 6). After the last slot the string ends; the move plays out and the next press starts again at slot 1.";
    }
    else if ((index >= ITEM_SLOT_FIRST) && (index <= ITEM_SLOT_LAST))
    {
        rpszScope = "LIVE - LEFT / RIGHT TO CHOOSE";
        rpszDescription = "The move this button plays at this position. Timing, hits, reaction and base power are read from the selected character's retail data. '-' ends the string on that button. Slot 1 Strong 'B (hold)' keeps the retail charge attack. [LOCKED] = needs the crystal upgrade. [TEST] = verified in data but not yet accepted in live play.";
    }
    else if (index == ITEM_RULE_CRYSTAL)
    {
        rpszScope = "LIVE - CUSTOM COMBOS ONLY";
        rpszDescription = "Retail: AAC, AABB, AABC, AABBB and AABBC need the same crystal upgrades as in the retail tree; a locked move is not played and the string ends there. Sandbox: every move is available. The retail tree (custom combos OFF) always uses the retail unlocks.";
    }
    else if (index == ITEM_RULE_RECOVERY)
    {
        rpszScope = "LIVE";
        rpszDescription = "When the next move may start after a move that has no follow-up in the retail data (AAC, AABC, AABBB, AABBC, B, Run Attack). Full: after 90% of its motion, so heavy moves keep their recovery. Short: right after its last hit. Moves with a retail follow-up (A, AA, AAB, AABB) always use their authored connect time.";
    }
    else if (index == ITEM_RULE_REPEAT)
    {
        rpszScope = "LIVE";
        rpszDescription = "How many times the same move may follow itself in one string. Above the limit the press is not used and the string ends.";
    }
    else if (index == ITEM_RULE_EXPERIMENTAL)
    {
        rpszScope = "LIVE";
        rpszDescription = "Offers B (the strong attack without charge, started from its first frame) and Run Attack as string moves. Both follow the same rules but have not been checked in play yet.";
    }
    else if (index == ITEM_HUD)
    {
        rpszScope = "DISPLAY";
        rpszDescription = "Shows the current string (button and move per slot) and the router's last decision at the bottom left while custom combos are ON.";
    }
    else if ((index >= ITEM_STATUS_MODE) && (index <= ITEM_STATUS_RESULT))
    {
        rpszScope = "READ ONLY";
        rpszDescription = "What routes the current human player's attacks, the last string played and why it ended or which move the router chose.";
    }
    else if (index == ITEM_RESET_DEFAULT)
    {
        rpszScope = "LIVE";
        rpszDescription = "Puts the Showcase mix back and the rules to their defaults. Keeps custom combos ON or OFF.";
    }
    else if (index == ITEM_RESTORE_RETAIL)
    {
        rpszScope = "LIVE";
        rpszDescription = "Switches custom combos OFF: every character uses the retail combo tree again (Combat Overhaul remains independent on F6).";
    };
};


/*static*/ void CCustomComboArchitect::AdjustItem(int32 index, int32 direction, int32 multiplier)
{
    STATE& st = St();
    CHARACTERSTATE& cs = EditorState(st);
    int32 step = ((direction < 0) ? -1 : 1);
    (void)multiplier;

    if (index == ITEM_ENABLE)
    {
        SetEnabled(!st.m_bEnabled);
    }
    else if (index == ITEM_CHARACTER)
    {
        int32 character = s_iEditorCharacter + step;
        if (character < PLAYERID::ID_START) character = PLAYERID::ID_MAX - 1;
        if (character >= PLAYERID::ID_MAX) character = PLAYERID::ID_START;
        SetEditorCharacter(character);
    }
    else if (index == ITEM_PRESET)
    {
        CyclePreset(EditorState(st), step);
    }
    else if (index == ITEM_LENGTH)
    {
        int32 n = cs.m_profile.m_nLength + step;
        if (n < SLOT_MIN)
            n = SLOT_MIN;
        if (n > SLOT_MAX)
            n = SLOT_MAX;
        cs.m_profile.m_nLength = n;
        cs.m_iPreset = PRESET_CUSTOM;
    }
    else if ((index >= ITEM_SLOT_FIRST) && (index <= ITEM_SLOT_LAST))
    {
        int32 nSlot = (index - ITEM_SLOT_FIRST) / 2;
        BUTTON button = (((index - ITEM_SLOT_FIRST) % 2) ? BUTTON_STRONG : BUTTON_WEAK);
        cs.m_profile.m_aSlot[nSlot][button] = CycleMove(nSlot, cs.m_profile.m_aSlot[nSlot][button], step);
        cs.m_iPreset = PRESET_CUSTOM;
    }
    else if (index == ITEM_RULE_CRYSTAL)
    {
        st.m_bSandbox = !st.m_bSandbox;
    }
    else if (index == ITEM_RULE_RECOVERY)
    {
        st.m_iRecovery = ((st.m_iRecovery == RECOVERY_FULL) ? RECOVERY_LAST_HIT : RECOVERY_FULL);
    }
    else if (index == ITEM_RULE_REPEAT)
    {
        int32 n = st.m_nMaxRepeat + step;
        if (n < 1)
            n = 1;
        if (n > SLOT_MAX)
            n = SLOT_MAX;
        st.m_nMaxRepeat = n;
    }
    else if (index == ITEM_RULE_EXPERIMENTAL)
    {
        st.m_bExperimental = !st.m_bExperimental;
        if (!st.m_bExperimental)
        {
            // take hidden moves out of the profile (slot 1 falls back to retail)
            for (int32 s = 0; s < SLOT_MAX; ++s)
            {
                for (int32 b = BUTTON_WEAK; b < BUTTON_NUM; ++b)
                {
                    MOVE& m = cs.m_profile.m_aSlot[s][b];
                    if (s_aMove[m].m_bExperimental)
                        m = ((s > 0) ? MOVE_NONE : ((b == BUTTON_WEAK) ? MOVE_A : MOVE_CHARGE));
                };
            };
        };
    }
    else if (index == ITEM_HUD)
    {
        st.m_iHudMode = ((st.m_iHudMode + 1) % 3);
    }
    else if (index == ITEM_RESET_DEFAULT)
    {
        ResetAll();
    }
    else if (index == ITEM_RESTORE_RETAIL)
    {
        SetEnabled(false);
    };

    Save();
};


/*static*/ void CCustomComboArchitect::ResetItem(int32 index)
{
    STATE& st = St();
    CHARACTERSTATE& cs = EditorState(st);

    if (index == ITEM_PRESET)
    {
        ApplyPreset(cs, PRESET_SHOWCASE);
    }
    else if (index == ITEM_LENGTH)
    {
        cs.m_profile.m_nLength = s_aPresetData[PRESET_SHOWCASE].m_nLength;
        cs.m_iPreset = PRESET_CUSTOM;
    }
    else if ((index >= ITEM_SLOT_FIRST) && (index <= ITEM_SLOT_LAST))
    {
        int32 nSlot = (index - ITEM_SLOT_FIRST) / 2;
        int32 b = (((index - ITEM_SLOT_FIRST) % 2) ? BUTTON_STRONG : BUTTON_WEAK);
        cs.m_profile.m_aSlot[nSlot][b] = s_aPresetData[PRESET_SHOWCASE].m_aSlot[nSlot][b];
        cs.m_iPreset = PRESET_CUSTOM;
    }
    else if (index == ITEM_RULE_CRYSTAL)
    {
        st.m_bSandbox = false;
    }
    else if (index == ITEM_RULE_RECOVERY)
    {
        st.m_iRecovery = RECOVERY_FULL;
    }
    else if (index == ITEM_RULE_REPEAT)
    {
        st.m_nMaxRepeat = 2;
    }
    else if (index == ITEM_RULE_EXPERIMENTAL)
    {
        if (st.m_bExperimental)
            AdjustItem(index, 1, 1);
    }
    else if (index == ITEM_HUD)
    {
        st.m_iHudMode = 1;
    };

    Save();
};


/*static*/ void CCustomComboArchitect::ResetAll(void)
{
    STATE& st = St();
    ApplyPreset(EditorState(st), PRESET_SHOWCASE);
    st.m_bSandbox = false;
    st.m_iRecovery = RECOVERY_FULL;
    st.m_nMaxRepeat = 2;
    st.m_bExperimental = false;
    st.m_iHudMode = 1;

    ResetBoardCursor();
    Save();
};


//
//  ---- settings file: TMNT2_combos.ini next to the game ----
//
//  The current profile, the rules and three saved builds. Custom combos
//  themselves always start OFF (BEFORE / AFTER stays a deliberate switch).
//
namespace
{
    static const char* SETTINGS_FILE = "TMNT2_combos.ini";

    static const char* MoveKey(CCA::MOVE move)
    {
        static const char* s_apszKey[CCA::MOVE_NUM] =
        { "NONE", "A", "AA", "AAB", "AAC", "AABB", "AABC", "AABBB", "AABBC", "B", "RUN", "CHARGE" };
        return s_apszKey[((move >= 0) && (move < CCA::MOVE_NUM)) ? move : 0];
    };


    static CCA::MOVE MoveFromKey(const char* psz)
    {
        for (int32 i = 0; i < CCA::MOVE_NUM; ++i)
        {
            if (std::strcmp(psz, MoveKey(static_cast<CCA::MOVE>(i))) == 0)
                return static_cast<CCA::MOVE>(i);
        };
        return CCA::MOVE_NONE;
    };


    // "4;A,CHARGE;AA,AAB;..." <-> PRESETDATA
    static void FormatProfile(const PRESETDATA& data, char* pszBuffer, size_t capacity)
    {
        size_t len = 0;
        int n = std::snprintf(pszBuffer, capacity, "%d", data.m_nLength);
        len = ((n > 0) ? static_cast<size_t>(n) : 0);
        for (int32 i = 0; (i < CCA::SLOT_MAX) && (len < capacity); ++i)
        {
            n = std::snprintf(pszBuffer + len, capacity - len, ";%s,%s",
                              MoveKey(data.m_aSlot[i][CCA::BUTTON_WEAK]), MoveKey(data.m_aSlot[i][CCA::BUTTON_STRONG]));
            if (n > 0)
                len += static_cast<size_t>(n);
        };

        // cut links (v0.3.0): "|c1,c2,..." one bit mask per slot transition
        bool bAnyCut = false;
        for (int32 i = 0; i < CCA::SLOT_MAX; ++i)
            bAnyCut = (bAnyCut || (data.m_auCut[i] != 0));
        for (int32 i = 0; bAnyCut && (i < CCA::SLOT_MAX) && (len < capacity); ++i)
        {
            n = std::snprintf(pszBuffer + len, capacity - len, "%s%u", (i ? "," : "|"), static_cast<unsigned>(data.m_auCut[i]));
            if (n > 0)
                len += static_cast<size_t>(n);
        };
    };


    static bool ParseProfile(const char* psz, PRESETDATA& data)
    {
        PRESETDATA out;
        std::memset(&out, 0, sizeof(out));
        out.m_nLength = std::atoi(psz);
        if ((out.m_nLength < CCA::SLOT_MIN) || (out.m_nLength > CCA::SLOT_MAX))
            return false;

        const char* pCut = std::strchr(psz, '|');
        for (int32 i = 0; (i < CCA::SLOT_MAX) && pCut; ++i)
        {
            out.m_auCut[i] = static_cast<uint8>(std::atoi(pCut + 1) & 0x0F);
            pCut = std::strchr(pCut + 1, ',');
        };

        const char* p = std::strchr(psz, ';');
        int32 nParsed = 0;
        for (; (nParsed < CCA::SLOT_MAX) && p; ++nParsed)
        {
            char szW[16] = "", szS[16] = "";
            if (std::sscanf(p + 1, "%15[^,;|],%15[^,;|\r\n]", szW, szS) != 2)
                return false;
            out.m_aSlot[nParsed][CCA::BUTTON_WEAK] = MoveFromKey(szW);
            out.m_aSlot[nParsed][CCA::BUTTON_STRONG] = MoveFromKey(szS);
            p = std::strchr(p + 1, ';');
        };
        if (nParsed != CCA::SLOT_MAX)
            return false;

        // slot 1 never empty; the charge only in slot 1
        if (out.m_aSlot[0][CCA::BUTTON_WEAK] == CCA::MOVE_NONE)
            out.m_aSlot[0][CCA::BUTTON_WEAK] = CCA::MOVE_A;
        if (out.m_aSlot[0][CCA::BUTTON_STRONG] == CCA::MOVE_NONE)
            out.m_aSlot[0][CCA::BUTTON_STRONG] = CCA::MOVE_CHARGE;
        for (int32 i = 1; i < CCA::SLOT_MAX; ++i)
        {
            for (int32 b = CCA::BUTTON_WEAK; b < CCA::BUTTON_NUM; ++b)
            {
                if (out.m_aSlot[i][b] == CCA::MOVE_CHARGE)
                    out.m_aSlot[i][b] = CCA::MOVE_NONE;
            };
        };

        data = out;
        return true;
    };


    static void LoadSettings(STATE& st)
    {
        FILE* fp = std::fopen(SETTINGS_FILE, "rb");
        if (!fp)
            return;

        char line[256];
        while (std::fgets(line, sizeof(line), fp))
        {
            char* eq = std::strchr(line, '=');
            if (!eq || (line[0] == '#') || (line[0] == ';') || (line[0] == '['))
                continue;
            *eq = '\0';
            const char* key = line;
            const char* val = eq + 1;

            if (std::strcmp(key, "profile") == 0) // v0.3.x migration
            {
                ParseProfile(val, CharacterState(st, PLAYERID::ID_LEO).m_profile);
            }
            else if (std::strcmp(key, "preset") == 0) // v0.3.x migration
            {
                int32 p = std::atoi(val);
                CharacterState(st, PLAYERID::ID_LEO).m_iPreset = (((p >= 0) && (p < PRESET_NUM)) ? p : PRESET_CUSTOM);
            }
            else if ((std::strncmp(key, "build", 5) == 0) && !std::strchr(key, '_')) // v0.3.x migration
            {
                int32 b = std::atoi(key + 5) - 1;
                if ((b >= 0) && (b < BUILD_NUM))
                {
                    CHARACTERSTATE& cs = CharacterState(st, PLAYERID::ID_LEO);
                    cs.m_abBuild[b] = ParseProfile(val, cs.m_aBuild[b]);
                };
            }
            else if (std::strncmp(key, "profile_", 8) == 0)
            {
                int32 character = CharacterFromKey(key + 8);
                if (character >= 0)
                    ParseProfile(val, CharacterState(st, character).m_profile);
            }
            else if (std::strncmp(key, "preset_", 7) == 0)
            {
                int32 character = CharacterFromKey(key + 7);
                int32 p = std::atoi(val);
                if (character >= 0)
                    CharacterState(st, character).m_iPreset = (((p >= 0) && (p < PRESET_NUM)) ? p : PRESET_CUSTOM);
            }
            else if (std::strncmp(key, "build", 5) == 0)
            {
                int32 b = std::atoi(key + 5) - 1;
                const char* suffix = std::strchr(key, '_');
                int32 character = suffix ? CharacterFromKey(suffix + 1) : -1;
                if ((character >= 0) && (b >= 0) && (b < BUILD_NUM))
                {
                    CHARACTERSTATE& cs = CharacterState(st, character);
                    cs.m_abBuild[b] = ParseProfile(val, cs.m_aBuild[b]);
                };
            }
            else if (std::strcmp(key, "editor") == 0)
            {
                char szKey[16] = "";
                std::sscanf(val, "%15s", szKey);
                int32 character = CharacterFromKey(szKey);
                if (character >= 0)
                    s_iEditorCharacter = character;
            }
            else if (std::strcmp(key, "sandbox") == 0)
                st.m_bSandbox = (std::atoi(val) != 0);
            else if (std::strcmp(key, "recovery") == 0)
                st.m_iRecovery = ((std::atoi(val) == RECOVERY_LAST_HIT) ? RECOVERY_LAST_HIT : RECOVERY_FULL);
            else if (std::strcmp(key, "repeat") == 0)
            {
                int32 n = std::atoi(val);
                st.m_nMaxRepeat = (((n >= 1) && (n <= CCA::SLOT_MAX)) ? n : 2);
            }
            else if (std::strcmp(key, "experimental") == 0)
                st.m_bExperimental = (std::atoi(val) != 0);
            else if (std::strcmp(key, "hud") == 0)
            {
                int32 n = std::atoi(val);
                st.m_iHudMode = (((n >= 0) && (n <= 2)) ? n : 1);
            };
        };
        std::fclose(fp);
    };


    struct BOARD
    {
        int32 m_iFocus;         // FOCUS_*
        int32 m_iSlot;          // board column (== length: the "add slot" column)
        int32 m_iRow;           // 0 Weak, 1 Strong
        int32 m_iPalette;       // index in the palette list
        int32 m_iChip;          // index in the chip row
        bool  m_bPadUsed;       // show the pad cursor (hidden after a mouse click)
        int32 m_iLinkTo;        // link mode: 0 = to the next Weak, 1 = to the next Strong
    };

    enum
    {
        FOCUS_BOARD = 0,
        FOCUS_PALETTE,
        FOCUS_CHIPS,
        FOCUS_LINKS,            // links out of the selected circle (pad / keys)
    };

    enum CHIP
    {
        CHIP_ENABLE = 0,
        CHIP_CHARACTER,
        CHIP_PRESET,
        CHIP_SAVE1,
        CHIP_SAVE2,
        CHIP_SAVE3,
        CHIP_SLOTS,
        CHIP_CRYSTAL,
        CHIP_RECOVERY,
        CHIP_REPEAT,
        CHIP_EXPERIMENTAL,
        CHIP_HUD,
        CHIP_RESET,
        CHIP_NUM,
    };

    static BOARD s_board = { FOCUS_BOARD, 0, 0, 0, 0, false, 0 };


    static void ResetBoardCursor(void)
    {
        BOARD reset = { FOCUS_BOARD, 0, 0, 0, 0, false, 0 };
        s_board = reset;
    };


    static CCA::BUTTON RowButton(int32 row)
    {
        return ((row == 0) ? CCA::BUTTON_WEAK : CCA::BUTTON_STRONG);
    };


    // moves the palette offers for a slot, in display order
    static int32 PaletteList(int32 nSlot, CCA::MOVE* pMove, int32 capacity)
    {
        int32 n = 0;
        for (int32 m = 0; (m < CCA::MOVE_NUM) && (n < capacity); ++m)
        {
            if (IsOffered(nSlot, static_cast<CCA::MOVE>(m)))
                pMove[n++] = static_cast<CCA::MOVE>(m);
        };
        return n;
    };


    static void AssignSlot(int32 nSlot, CCA::BUTTON button, CCA::MOVE move)
    {
        STATE& st = St();
        CHARACTERSTATE& cs = EditorState(st);
        if ((nSlot < 0) || (nSlot >= CCA::SLOT_MAX) || !IsOffered(nSlot, move))
            return;
        cs.m_profile.m_aSlot[nSlot][button] = move;
        cs.m_iPreset = PRESET_CUSTOM;
        CCA::Save();
    };


    static void ClearSlot(int32 nSlot, CCA::BUTTON button)
    {
        // slot 1 goes back to the retail opener of that button
        AssignSlot(nSlot, button, ((nSlot > 0) ? CCA::MOVE_NONE : ((button == CCA::BUTTON_WEAK) ? CCA::MOVE_A : CCA::MOVE_CHARGE)));
    };


    static void SetLength(int32 n)
    {
        STATE& st = St();
        CHARACTERSTATE& cs = EditorState(st);
        n = ((n < CCA::SLOT_MIN) ? CCA::SLOT_MIN : ((n > CCA::SLOT_MAX) ? CCA::SLOT_MAX : n));
        if (n == cs.m_profile.m_nLength)
            return;
        cs.m_profile.m_nLength = n;
        cs.m_iPreset = PRESET_CUSTOM;
        if (s_board.m_iSlot > n)
            s_board.m_iSlot = n;
        CCA::Save();
    };


    static void SaveBuild(int32 b)
    {
        STATE& st = St();
        CHARACTERSTATE& cs = EditorState(st);
        cs.m_aBuild[b] = cs.m_profile;
        cs.m_abBuild[b] = true;
        cs.m_iPreset = PRESET_BUILD1 + b;
        CCA::Save();
    };


    static void ActivateChip(int32 chip, int32 step)
    {
        STATE& st = St();
        CHARACTERSTATE& cs = EditorState(st);
        switch (chip)
        {
        case CHIP_ENABLE:       CCA::SetEnabled(!st.m_bEnabled); return;
        case CHIP_CHARACTER:
            {
                int32 character = s_iEditorCharacter + ((step < 0) ? -1 : 1);
                if (character < PLAYERID::ID_START) character = PLAYERID::ID_MAX - 1;
                if (character >= PLAYERID::ID_MAX) character = PLAYERID::ID_START;
                CCA::SetEditorCharacter(character);
            };
            break;
        case CHIP_PRESET:       CyclePreset(cs, step); break;
        case CHIP_SAVE1:        SaveBuild(0); return;
        case CHIP_SAVE2:        SaveBuild(1); return;
        case CHIP_SAVE3:        SaveBuild(2); return;
        case CHIP_SLOTS:
            {
                int32 n = cs.m_profile.m_nLength + step;
                if (n > CCA::SLOT_MAX) n = CCA::SLOT_MIN;
                if (n < CCA::SLOT_MIN) n = CCA::SLOT_MAX;
                SetLength(n);
            };
            return;
        case CHIP_CRYSTAL:      st.m_bSandbox = !st.m_bSandbox; break;
        case CHIP_RECOVERY:     st.m_iRecovery = ((st.m_iRecovery == RECOVERY_FULL) ? RECOVERY_LAST_HIT : RECOVERY_FULL); break;
        case CHIP_REPEAT:
            st.m_nMaxRepeat += step;
            if (st.m_nMaxRepeat > CCA::SLOT_MAX) st.m_nMaxRepeat = 1;
            if (st.m_nMaxRepeat < 1) st.m_nMaxRepeat = CCA::SLOT_MAX;
            break;
        case CHIP_EXPERIMENTAL: CCA::AdjustItem(ITEM_RULE_EXPERIMENTAL, 1, 1); return;
        case CHIP_HUD:          st.m_iHudMode = ((st.m_iHudMode + ((step < 0) ? 2 : 1)) % 3); break;
        case CHIP_RESET:        CCA::ResetAll(); return;
        default: return;
        };
        CCA::Save();
    };


    static void ChipLabel(int32 chip, char* pszBuffer, size_t capacity)
    {
        STATE& st = St();
        CHARACTERSTATE& cs = EditorState(st);
        static const char* s_apszHud[] = { "OFF", "FADE", "ALWAYS" };
        switch (chip)
        {
        case CHIP_ENABLE:       std::snprintf(pszBuffer, capacity, "%s", st.m_bEnabled ? "CUSTOM COMBOS: ON" : "CUSTOM COMBOS: OFF (RETAIL)"); break;
        case CHIP_CHARACTER:    std::snprintf(pszBuffer, capacity, "Character: %s", CharacterName(s_iEditorCharacter)); break;
        case CHIP_PRESET:       std::snprintf(pszBuffer, capacity, "%s preset: %s", CharacterShortName(s_iEditorCharacter), s_apszPreset[cs.m_iPreset]); break;
        case CHIP_SAVE1:        std::snprintf(pszBuffer, capacity, "Save build 1%s", cs.m_abBuild[0] ? "" : " (empty)"); break;
        case CHIP_SAVE2:        std::snprintf(pszBuffer, capacity, "Save build 2%s", cs.m_abBuild[1] ? "" : " (empty)"); break;
        case CHIP_SAVE3:        std::snprintf(pszBuffer, capacity, "Save build 3%s", cs.m_abBuild[2] ? "" : " (empty)"); break;
        case CHIP_SLOTS:        std::snprintf(pszBuffer, capacity, "Slots: %d", cs.m_profile.m_nLength); break;
        case CHIP_CRYSTAL:      std::snprintf(pszBuffer, capacity, "Crystals: %s", st.m_bSandbox ? "SANDBOX" : "RETAIL"); break;
        case CHIP_RECOVERY:     std::snprintf(pszBuffer, capacity, "Finisher recovery: %s", (st.m_iRecovery == RECOVERY_FULL) ? "FULL" : "SHORT"); break;
        case CHIP_REPEAT:
            if (st.m_nMaxRepeat >= CCA::SLOT_MAX)
                std::snprintf(pszBuffer, capacity, "%s", "Same move: no limit");
            else
                std::snprintf(pszBuffer, capacity, "Same move: max %d", st.m_nMaxRepeat);
            break;
        case CHIP_EXPERIMENTAL: std::snprintf(pszBuffer, capacity, "Experimental: %s", st.m_bExperimental ? "ON" : "OFF"); break;
        case CHIP_HUD:          std::snprintf(pszBuffer, capacity, "HUD: %s", s_apszHud[st.m_iHudMode % 3]); break;
        case CHIP_RESET:        std::snprintf(pszBuffer, capacity, "%s", "Reset board"); break;
        default:                if (capacity) pszBuffer[0] = '\0'; break;
        };
    };


    static const char* UnlockText(CCA::MOVE move)
    {
        switch (move)
        {
        case CCA::MOVE_AAC:   return "Needs Attack crystal Lv1 (retail unlock)";
        case CCA::MOVE_AABB:  return "Needs Attack crystal Lv2 (retail unlock)";
        case CCA::MOVE_AABC:  return "Needs Defence crystal Lv2 (retail unlock)";
        case CCA::MOVE_AABBB: return "Needs Aerial crystal Lv3 (retail unlock)";
        case CCA::MOVE_AABBC: return "Needs Charge crystal Lv3 (retail unlock)";
        default:              return "Always available";
        };
    };


    // short name drawn inside a circle (the in-game combo names)
    static const char* NodeLabel(CCA::MOVE move)
    {
        switch (move)
        {
        case CCA::MOVE_NONE:   return "END";
        case CCA::MOVE_B:      return "Strong";
        case CCA::MOVE_RUN:    return "Run";
        case CCA::MOVE_CHARGE: return "Hold B";
        default:               return s_aMove[move].m_pszName;
        };
    };
}; /* namespace */


/*static*/ void CCustomComboArchitect::Save(void)
{
    STATE& st = St();
    FILE* fp = std::fopen(SETTINGS_FILE, "wb");
    if (!fp)
        return;

    char sz[200];
    std::fprintf(fp, "# TMNT2 Custom Combo Architect v0.4.0 - one independent board per playable character\r\n");
    std::fprintf(fp, "# profile_NAME / buildN_NAME = slots;W,S per slot (NONE A AA AAB AAC AABB AABC AABBB AABBC B RUN CHARGE)\r\n");
    std::fprintf(fp, "# optional |c1,...,c6 = cut links per slot transition (bit 1 W>W, 2 W>S, 4 S>W, 8 S>S)\r\n");
    std::fprintf(fp, "editor=%s\r\n", CharacterKey(s_iEditorCharacter));
    for (int32 character = PLAYERID::ID_START; character < PLAYERID::ID_MAX; ++character)
    {
        const CHARACTERSTATE& cs = CharacterState(st, character);
        FormatProfile(cs.m_profile, sz, sizeof(sz));
        std::fprintf(fp, "profile_%s=%s\r\n", CharacterKey(character), sz);
        std::fprintf(fp, "preset_%s=%d\r\n", CharacterKey(character), cs.m_iPreset);
        for (int32 b = 0; b < BUILD_NUM; ++b)
        {
            if (!cs.m_abBuild[b])
                continue;
            FormatProfile(cs.m_aBuild[b], sz, sizeof(sz));
            std::fprintf(fp, "build%d_%s=%s\r\n", b + 1, CharacterKey(character), sz);
        };
    };
    std::fprintf(fp, "sandbox=%d\r\nrecovery=%d\r\nrepeat=%d\r\nexperimental=%d\r\nhud=%d\r\n",
                 st.m_bSandbox ? 1 : 0, st.m_iRecovery, st.m_nMaxRepeat, st.m_bExperimental ? 1 : 0, st.m_iHudMode);
    std::fclose(fp);
};


/*static*/ void CCustomComboArchitect::SetLinkCut(int32 nFromSlot, BUTTON from, BUTTON to, bool bCut)
{
    if ((nFromSlot < 0) || ((nFromSlot + 1) >= SLOT_MAX) || (from < BUTTON_WEAK) || (from > BUTTON_STRONG) ||
        (to < BUTTON_WEAK) || (to > BUTTON_STRONG))
        return;

    STATE& st = St();
    CHARACTERSTATE& cs = EditorState(st);
    uint8& mask = cs.m_profile.m_auCut[nFromSlot];
    mask = static_cast<uint8>(bCut ? (mask | LinkBit(from, to)) : (mask & ~LinkBit(from, to)));
    cs.m_iPreset = PRESET_CUSTOM;
    Save();
};


/*static*/ bool CCustomComboArchitect::IsLinkCut(int32 nFromSlot, BUTTON from, BUTTON to)
{
    if ((nFromSlot < 0) || ((nFromSlot + 1) >= SLOT_MAX) || (from < BUTTON_WEAK) || (from > BUTTON_STRONG) ||
        (to < BUTTON_WEAK) || (to > BUTTON_STRONG))
        return false;
    return ((EditorState(St()).m_profile.m_auCut[nFromSlot] & LinkBit(from, to)) != 0);
};


/*static*/ const char* CCustomComboArchitect::GetMoveRole(MOVE move)
{
    return GetMoveInfo(move).m_pszName;
};


/*static*/ int32 CCustomComboArchitect::GetHudMode(void)
{
    return St().m_iHudMode;
};


/*static*/ bool CCustomComboArchitect::GetHudState(int32 nPlayerNo, HUDSTATE& rState)
{
    STATE& st = St();
    if (!st.m_bEnabled || (st.m_iHudMode == 0))
        return false;

    if ((nPlayerNo < 0) || (nPlayerNo >= GAMETYPES::PLAYERS_MAX))
        nPlayerNo = HumanPlayerNo();

    const CHAIN& c = st.m_aChain[nPlayerNo];
    // A chain may outlive its CPlayerCharacter during a stage transition.
    // m_character is captured by live player callbacks, so render/HUD code
    // never follows the retained identity pointer after the player is freed.
    int32 character = ((c.m_character >= PLAYERID::ID_START) && (c.m_character < PLAYERID::ID_MAX)
                           ? c.m_character
                           : s_iEditorCharacter);
    const CHARACTERSTATE& cs = CharacterState(st, character);
    std::memset(&rState, 0, sizeof(rState));
    rState.m_nLength = cs.m_profile.m_nLength;
    for (int32 i = 0; i < SLOT_MAX; ++i)
    {
        for (int32 b = BUTTON_WEAK; b < BUTTON_NUM; ++b)
        {
            rState.m_aSlot[i][b] = cs.m_profile.m_aSlot[i][b];
            rState.m_abLocked[i][b] = !IsUnlocked(cs.m_profile.m_aSlot[i][b]);
        };
    };
    rState.m_nHistory = c.m_info.m_nHistory;
    for (int32 i = 0; i < c.m_info.m_nHistory; ++i)
    {
        rState.m_aMove[i] = c.m_info.m_aMove[i];
        rState.m_aButton[i] = c.m_info.m_aButton[i];
    };
    rState.m_bActive = c.m_info.m_bActive && !c.m_bClosed;
    rState.m_bRefused = c.m_bRefused;

    // fade: full while the string runs, 2.5 s after it ends, then out
    float fAlpha = 1.0f;
    if (!rState.m_bActive)
    {
        float fSince = (Now() - c.m_fEndTime);
        if (st.m_iHudMode == 1)
            fAlpha = ((fSince < 2.5f) ? 1.0f : ((fSince < 3.0f) ? ((3.0f - fSince) / 0.5f) : 0.0f));
        else
            fAlpha = ((fSince < 2.5f) ? 1.0f : 0.55f);
        if (c.m_info.m_nHistory == 0)
            fAlpha = ((st.m_iHudMode == 2) ? 0.55f : 0.0f);
    };
    rState.m_fAlpha = fAlpha;

    // upper case result for the game font
    const char* pszResult = c.m_info.m_szLastResult;
    size_t i = 0;
    for (; pszResult[i] && (i + 1 < sizeof(rState.m_szResult)); ++i)
    {
        char ch = pszResult[i];
        rState.m_szResult[i] = (((ch >= 'a') && (ch <= 'z')) ? static_cast<char>(ch - 'a' + 'A') : ch);
    };
    rState.m_szResult[i] = '\0';
    return (fAlpha > 0.0f);
};


/*static*/ bool CCustomComboArchitect::BoardWantsBack(void)
{
    return (s_board.m_iFocus != FOCUS_BOARD);
};


/*static*/ bool CCustomComboArchitect::BoardInput(BOARDINPUT input)
{
    STATE& st = St();
    CHARACTERSTATE& cs = EditorState(st);
    BOARD& bd = s_board;
    bd.m_bPadUsed = true;
    int32 nLength = cs.m_profile.m_nLength;
    int32 nColumns = nLength + ((nLength < SLOT_MAX) ? 1 : 0);     // + the "add slot" column

    if (input == BOARDINPUT_TOGGLE)
    {
        SetEnabled(!st.m_bEnabled);
        return true;
    };

    if (bd.m_iFocus == FOCUS_LINKS)
    {
        switch (input)
        {
        case BOARDINPUT_UP:     bd.m_iLinkTo = 0; break;
        case BOARDINPUT_DOWN:   bd.m_iLinkTo = 1; break;
        case BOARDINPUT_LEFT:   if (bd.m_iSlot > 0) --bd.m_iSlot; break;
        case BOARDINPUT_RIGHT:  if ((bd.m_iSlot + 2) < nLength) ++bd.m_iSlot; break;
        case BOARDINPUT_ACCEPT:
            SetLinkCut(bd.m_iSlot, RowButton(bd.m_iRow), RowButton(bd.m_iLinkTo),
                       !IsLinkCut(bd.m_iSlot, RowButton(bd.m_iRow), RowButton(bd.m_iLinkTo)));
            break;
        case BOARDINPUT_LINKS:
        case BOARDINPUT_BACK:
        case BOARDINPUT_CLEAR:
            bd.m_iFocus = FOCUS_BOARD;
            break;
        default: return false;
        };
        return true;
    };

    if (bd.m_iFocus == FOCUS_BOARD)
    {
        switch (input)
        {
        case BOARDINPUT_LEFT:  bd.m_iSlot = ((bd.m_iSlot > 0) ? (bd.m_iSlot - 1) : (nColumns - 1)); break;
        case BOARDINPUT_RIGHT: bd.m_iSlot = (((bd.m_iSlot + 1) < nColumns) ? (bd.m_iSlot + 1) : 0); break;
        case BOARDINPUT_UP:    if (bd.m_iRow == 1) bd.m_iRow = 0; else { bd.m_iFocus = FOCUS_CHIPS; bd.m_iChip = 0; }; break;
        case BOARDINPUT_DOWN:  if (bd.m_iRow == 0) bd.m_iRow = 1; else bd.m_iFocus = FOCUS_CHIPS; break;
        case BOARDINPUT_ACCEPT:
            if (bd.m_iSlot >= nLength)
            {
                SetLength(nLength + 1);
            }
            else
            {
                MOVE aList[MOVE_NUM];
                int32 n = PaletteList(bd.m_iSlot, aList, MOVE_NUM);
                MOVE cur = cs.m_profile.m_aSlot[bd.m_iSlot][RowButton(bd.m_iRow)];
                bd.m_iPalette = 0;
                for (int32 i = 0; i < n; ++i)
                {
                    if (aList[i] == cur)
                        bd.m_iPalette = i;
                };
                bd.m_iFocus = FOCUS_PALETTE;
            };
            break;
        case BOARDINPUT_CLEAR:
            if (bd.m_iSlot < nLength)
                ClearSlot(bd.m_iSlot, RowButton(bd.m_iRow));
            else if (nLength > SLOT_MIN)
                SetLength(nLength - 1);
            break;
        case BOARDINPUT_LINKS:
            // links out of this circle (not from the last slot or from END)
            if (((bd.m_iSlot + 1) < nLength) && (cs.m_profile.m_aSlot[bd.m_iSlot][RowButton(bd.m_iRow)] != MOVE_NONE))
            {
                bd.m_iLinkTo = bd.m_iRow;
                bd.m_iFocus = FOCUS_LINKS;
            };
            break;
        default: return false;
        };
        return true;
    };

    if (bd.m_iFocus == FOCUS_PALETTE)
    {
        MOVE aList[MOVE_NUM];
        int32 n = PaletteList(bd.m_iSlot, aList, MOVE_NUM);
        switch (input)
        {
        case BOARDINPUT_LEFT:  bd.m_iPalette = ((bd.m_iPalette > 0) ? (bd.m_iPalette - 1) : (n - 1)); break;
        case BOARDINPUT_RIGHT: bd.m_iPalette = (((bd.m_iPalette + 1) < n) ? (bd.m_iPalette + 1) : 0); break;
        case BOARDINPUT_ACCEPT:
            if ((bd.m_iPalette >= 0) && (bd.m_iPalette < n))
                AssignSlot(bd.m_iSlot, RowButton(bd.m_iRow), aList[bd.m_iPalette]);
            // God Hand style quick build: on to the next slot, same button
            if ((bd.m_iSlot + 1) < cs.m_profile.m_nLength)
                ++bd.m_iSlot;
            bd.m_iFocus = FOCUS_BOARD;
            break;
        case BOARDINPUT_UP:
        case BOARDINPUT_DOWN:
        case BOARDINPUT_BACK:
            bd.m_iFocus = FOCUS_BOARD;
            break;
        case BOARDINPUT_CLEAR:
            ClearSlot(bd.m_iSlot, RowButton(bd.m_iRow));
            bd.m_iFocus = FOCUS_BOARD;
            break;
        default: return false;
        };
        return true;
    };

    // chips
    switch (input)
    {
    case BOARDINPUT_LEFT:   bd.m_iChip = ((bd.m_iChip > 0) ? (bd.m_iChip - 1) : (CHIP_NUM - 1)); break;
    case BOARDINPUT_RIGHT:  bd.m_iChip = (((bd.m_iChip + 1) < CHIP_NUM) ? (bd.m_iChip + 1) : 0); break;
    case BOARDINPUT_ACCEPT: ActivateChip(bd.m_iChip, 1); break;
    case BOARDINPUT_CLEAR:  ActivateChip(bd.m_iChip, -1); break;
    case BOARDINPUT_UP:     bd.m_iFocus = FOCUS_BOARD; bd.m_iRow = 1; break;
    case BOARDINPUT_DOWN:   bd.m_iFocus = FOCUS_BOARD; bd.m_iRow = 0; break;
    case BOARDINPUT_BACK:   bd.m_iFocus = FOCUS_BOARD; break;
    default: return false;
    };
    return true;
};


#if defined(TMNT2_IMGUI)

namespace
{
    static const ImU32 COL_WEAK      = IM_COL32( 70, 150, 255, 255);
    static const ImU32 COL_STRONG    = IM_COL32(255, 150,  50, 255);
    static const ImU32 COL_LIVE      = IM_COL32(120, 235, 255, 255);
    static const ImU32 COL_LOCK      = IM_COL32(235,  75,  75, 255);
    static const ImU32 COL_TEST      = IM_COL32(255, 205,  70, 255);
    static const ImU32 COL_TEXT      = IM_COL32(235, 238, 245, 255);
    static const ImU32 COL_DIM       = IM_COL32(150, 155, 170, 255);
    static const ImU32 COL_EMPTY     = IM_COL32( 95, 100, 115, 255);
    static const ImU32 COL_CURSOR    = IM_COL32(255, 255, 255, 255);

    static inline float MAXF(float a, float b) { return ((a > b) ? a : b); };
    static inline float MINF(float a, float b) { return ((a < b) ? a : b); };


    static ImU32 WithAlpha(ImU32 col, int32 alpha)
    {
        return ((col & ~IM_COL32_A_MASK) | (static_cast<ImU32>(alpha & 0xFF) << IM_COL32_A_SHIFT));
    };


    static ImU32 ReactionColor(char r)
    {
        switch (r)
        {
        case 'F': return IM_COL32(255, 120,  40, 255);  // launch
        case 'S': return IM_COL32(200, 110, 255, 255);  // stun
        case 'D': return IM_COL32(255, 210,  70, 255);  // dindle
        case 'P': return IM_COL32(120, 150, 255, 255);  // sleep
        case 'Z': return IM_COL32(100, 220, 255, 255);  // freeze
        case 'W': return IM_COL32( 90, 230, 230, 255);  // wave
        default:  return IM_COL32(170, 175, 190, 255);  // knock
        };
    };


    static void TextCentered(ImDrawList* dl, ImFont* font, float size, const ImVec2& c, ImU32 col, const char* psz)
    {
        ImVec2 ts = font->CalcTextSizeA(size, 10000.0f, 0.0f, psz);
        dl->AddText(font, size, ImVec2(c.x - (ts.x * 0.5f), c.y - (ts.y * 0.5f)), col, psz);
    };


    static void DashedCircle(ImDrawList* dl, const ImVec2& c, float r, ImU32 col, float thickness)
    {
        const int32 DASH = 16;
        for (int32 i = 0; i < DASH; ++i)
        {
            float a0 = (6.2831853f * static_cast<float>(i)) / DASH;
            float a1 = a0 + ((6.2831853f / DASH) * 0.55f);
            dl->PathArcTo(c, r, a0, a1, 4);
            dl->PathStroke(col, ImDrawFlags_None, thickness);
        };
    };


    // one move circle: fill by button, rim by state, label inside
    static void DrawMoveCircle(ImDrawList* dl, ImFont* font, const ImVec2& c, float r, CCA::MOVE move, ImU32 colButton,
                               bool bLive, bool bLocked, bool bHover, bool bCursor, float pulse)
    {
        if (move == CCA::MOVE_NONE)
        {
            dl->AddCircleFilled(c, r, IM_COL32(28, 30, 36, 235), 40);
            DashedCircle(dl, c, r, (bHover ? COL_TEXT : COL_EMPTY), 2.0f);
            TextCentered(dl, font, r * 0.48f, c, COL_EMPTY, "END");
        }
        else
        {
            if (bLive)
                dl->AddCircleFilled(c, r + 7.0f + (pulse * 3.0f), WithAlpha(COL_LIVE, 55), 40);
            dl->AddCircleFilled(c, r, (bLive ? WithAlpha(colButton, 235) : WithAlpha(colButton, (bHover ? 120 : 80))), 40);
            dl->AddCircle(c, r, (bLocked ? COL_LOCK : (bLive ? COL_LIVE : colButton)), 40, (bLive ? 3.5f : 2.5f));

            // name, fitted to the circle, and the motion identifier under it
            const char* pszLabel = NodeLabel(move);
            float size = r * 0.50f;
            float w1 = font->CalcTextSizeA(1.0f, 10000.0f, 0.0f, pszLabel).x;
            if ((w1 * size) > (r * 1.70f))
                size = (r * 1.70f) / w1;
            TextCentered(dl, font, size, ImVec2(c.x, c.y - (r * 0.10f)), COL_TEXT, pszLabel);
            TextCentered(dl, font, r * 0.30f, ImVec2(c.x, c.y + (r * 0.40f)), WithAlpha(COL_TEXT, 170),
                         ((move == CCA::MOVE_CHARGE) ? "B" : s_aMove[move].m_pszMotion));

            // reaction dot (launch / stun / wave)
            char reaction = MoveData(s_iEditorCharacter, move).m_reaction;
            if (reaction != 'K')
            {
                ImVec2 d(c.x + (r * 0.72f), c.y - (r * 0.72f));
                dl->AddCircleFilled(d, r * 0.22f, ReactionColor(reaction), 16);
                dl->AddCircle(d, r * 0.22f, IM_COL32(20, 20, 24, 255), 16, 1.5f);
            };
            if (bLocked)
                TextCentered(dl, font, r * 0.30f, ImVec2(c.x, c.y + r + (r * 0.30f)), COL_LOCK, "LOCKED");
            else if (s_aMove[move].m_bExperimental)
                TextCentered(dl, font, r * 0.30f, ImVec2(c.x, c.y + r + (r * 0.30f)), COL_TEST, "TEST");
        };

        if (bCursor)
        {
            dl->AddCircle(c, r + 5.0f + (pulse * 2.0f), COL_CURSOR, 40, 3.0f);
        };
    };


    static const char* DRAG_TYPE = "CCA_MOVE";


    static void DragSource(CCA::MOVE move)
    {
        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
        {
            int32 v = static_cast<int32>(move);
            ImGui::SetDragDropPayload(DRAG_TYPE, &v, sizeof(v));
            ImGui::Text("%s  %s", NodeLabel(move), s_aMove[move].m_pszName);
            ImGui::EndDragDropSource();
        };
    };


    static bool DropTarget(CCA::MOVE& rMove)
    {
        bool bDropped = false;
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* pPayload = ImGui::AcceptDragDropPayload(DRAG_TYPE))
            {
                rMove = static_cast<CCA::MOVE>(*static_cast<const int32*>(pPayload->Data));
                bDropped = true;
            };
            ImGui::EndDragDropTarget();
        };
        return bDropped;
    };


    // move card: name, summary, unlock, and a timing bar with the hit windows
    // and the point where the next move may start
    static void DrawMoveCard(CCA::MOVE move, int32 nSlot, float width)
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImFont* font = ImGui::GetFont();
        const float em = ImGui::GetFontSize();
        const CCA::MOVEINFO& info = CCA::GetMoveInfoForCharacter(s_iEditorCharacter, move);

        ImVec2 p = ImGui::GetCursorScreenPos();
        float h = em * 6.4f;
        dl->AddRectFilled(p, ImVec2(p.x + width, p.y + h), IM_COL32(22, 26, 34, 235), 6.0f);
        dl->AddRect(p, ImVec2(p.x + width, p.y + h), IM_COL32(70, 90, 120, 255), 6.0f, 0, 1.5f);

        float r = em * 1.6f;
        ImVec2 c(p.x + em * 0.6f + r, p.y + h * 0.5f);
        ImU32 colButton = ((s_board.m_iRow == 0) ? COL_WEAK : COL_STRONG);
        DrawMoveCircle(dl, font, c, r, move, colButton, false, (move != CCA::MOVE_NONE) && !IsUnlocked(move), false, false, 0.0f);

        float x = c.x + r + em * 0.9f;
        float y = p.y + em * 0.45f;
        char sz[96];
        if (move == CCA::MOVE_NONE)
        {
            dl->AddText(font, em * 1.15f, ImVec2(x, y), COL_TEXT, "END  -  the string stops here");
            dl->AddText(ImVec2(x, y + em * 1.6f), COL_DIM, "This button does nothing at this slot; the move before plays out.");
            ImGui::Dummy(ImVec2(width, h + em * 0.3f));
            return;
        };

        std::snprintf(sz, sizeof(sz), "%s  (%s)%s", info.m_pszName, info.m_pszMotion, info.m_bExperimental ? "   [TEST]" : "");
        dl->AddText(font, em * 1.15f, ImVec2(x, y), COL_TEXT, sz);
        MoveSummary(s_iEditorCharacter, move, sz, sizeof(sz));
        if (move == CCA::MOVE_CHARGE)
            std::snprintf(sz, sizeof(sz), "%s", "retail charge: hold B, release = launch 10 (x2 + wave when charged)");
        dl->AddText(ImVec2(x, y + em * 1.5f), COL_DIM, sz);
        dl->AddText(ImVec2(x, y + em * 2.6f), (IsUnlocked(move) ? COL_DIM : COL_LOCK), UnlockText(move));

        // timing bar: active hit envelope, reaction, next-move point
        float bx0 = x, bx1 = p.x + width - em * 4.0f;
        float by0 = p.y + h - em * 2.0f, by1 = by0 + em * 0.6f;
        float dur = info.m_fDuration;
        auto X = [&](float t) { return bx0 + ((bx1 - bx0) * ((dur > 0.0f) ? (t / dur) : 0.0f)); };
        dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx1, by1), IM_COL32(50, 55, 66, 255), 3.0f);
        const MOVEDATA& md = MoveData(s_iEditorCharacter, move);
        if (md.m_nHit > 0)
            dl->AddRectFilled(ImVec2(X(s_aafFirstHit[ValidCharacter(s_iEditorCharacter)][move]), by0),
                              ImVec2(X(md.m_fLastHitEnd), by1), ReactionColor(md.m_reaction), 3.0f);
        if ((nSlot >= 0) && (move != CCA::MOVE_CHARGE))
        {
            float tc = ConnectTime(s_iEditorCharacter, move);
            dl->AddLine(ImVec2(X(tc), by0 - 5.0f), ImVec2(X(tc), by1 + 5.0f), IM_COL32(90, 255, 120, 255), 2.5f);
            std::snprintf(sz, sizeof(sz), "next move from %.2f s", tc);
            ImVec2 ts = ImGui::CalcTextSize(sz);
            float tx = X(tc) - ts.x * 0.5f;
            tx = ((tx + ts.x) > bx1) ? (bx1 - ts.x) : ((tx < bx0) ? bx0 : tx);
            dl->AddText(ImVec2(tx, by1 + 2.0f), IM_COL32(90, 255, 120, 255), sz);
        };
        std::snprintf(sz, sizeof(sz), "%.2f s", dur);
        dl->AddText(ImVec2(bx1 + em * 0.5f, by0 - em * 0.2f), COL_DIM, sz);

        ImGui::Dummy(ImVec2(width, h + em * 0.3f));
    };
}; /* namespace */


/*static*/ void CCustomComboArchitect::DrawBoardImGui(float fHeight)
{
    STATE& st = St();
    CHARACTERSTATE& cs = EditorState(st);
    BOARD& bd = s_board;
    const float em = ImGui::GetFontSize();
    const float t = static_cast<float>(ImGui::GetTime());
    const float pulse = 0.5f + 0.5f * std::sin(t * 5.0f);

    if (!ImGui::BeginChild("comboboard", ImVec2(0.0f, fHeight), ImGuiChildFlags_None))
    {
        ImGui::EndChild();
        return;
    };

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* font = ImGui::GetFont();
    const float width = ImGui::GetContentRegionAvail().x;
    const int32 nLength = cs.m_profile.m_nLength;
    const int32 nColumns = nLength + ((nLength < SLOT_MAX) ? 1 : 0);
    if (bd.m_iSlot >= nColumns)
        bd.m_iSlot = nColumns - 1;

    // ---- status line ----
    {
        const char* pszMode = (!IsPackageEnabled() ? "package not enabled in T2 Mod Manager" :
                               (st.m_bEnabled ? "all playable characters use their own boards" : "retail combo tree (press F5 or Y)"));
        ImGui::TextColored((st.m_bEnabled ? ImVec4(0.45f, 1.0f, 0.55f, 1.0f) : ImVec4(0.75f, 0.75f, 0.80f, 1.0f)),
                           "%s", (st.m_bEnabled ? "CUSTOM COMBOS ON" : "CUSTOM COMBOS OFF"));
        ImGui::SameLine();
        ImGui::TextDisabled("-  %s  -  Combat Overhaul %s", pszMode, CCombatOverhaul::IsEnabled() ? "AFTER" : "BEFORE");
    };

    // ---- the board ----
    const CHAIN& live = st.m_aChain[HumanPlayerNo()];
    const bool bLiveMatchesEditor = (live.m_pChr && (live.m_character == s_iEditorCharacter));
    // the board takes what the palette, card and chips leave (about 21 lines)
    float boardH = MAXF(em * 11.0f, MINF(fHeight - (em * 21.5f), em * 24.0f));
    ImVec2 origin = ImGui::GetCursorScreenPos();
    dl->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + boardH), IM_COL32(16, 19, 25, 240), 8.0f);
    dl->AddRect(origin, ImVec2(origin.x + width, origin.y + boardH), IM_COL32(55, 70, 95, 255), 8.0f, 0, 1.5f);

    float startR = MINF(em * 1.4f, boardH * 0.12f);
    float left = origin.x + em * 1.2f + startR;
    float dx = (width - (left - origin.x) - em * 1.2f) / (static_cast<float>(nColumns) + 0.15f);
    float r = MAXF(em * 0.9f, MINF(dx * 0.30f, boardH * 0.15f));
    float yW = origin.y + boardH * 0.34f;
    float yS = origin.y + boardH * 0.72f;
    float yMid = (yW + yS) * 0.5f;
    auto NodeX = [&](int32 col) { return left + dx * (static_cast<float>(col) + 0.85f); };
    auto NodeY = [&](int32 row) { return ((row == 0) ? yW : yS); };

    // which node of each slot the live string went through
    int32 aLiveRow[SLOT_MAX];
    for (int32 i = 0; i < SLOT_MAX; ++i)
        aLiveRow[i] = -1;
    for (int32 i = 0; bLiveMatchesEditor && (i < live.m_info.m_nHistory) && (i < SLOT_MAX); ++i)
        aLiveRow[i] = ((live.m_info.m_aButton[i] == BUTTON_STRONG) ? 1 : ((live.m_info.m_aButton[i] == BUTTON_WEAK) ? 0 : -1));

    // links: start -> slot 1, slot i -> slot i+1 (both buttons), none out of END
    auto Link = [&](ImVec2 a, ImVec2 b, ImU32 col, float thick)
    {
        float k = (b.x - a.x) * 0.45f;
        dl->AddBezierCubic(a, ImVec2(a.x + k, a.y), ImVec2(b.x - k, b.y), b, col, thick, 24);
    };
    ImVec2 start(left, yMid);
    for (int32 row = 0; row < 2; ++row)
    {
        bool bLive = (aLiveRow[0] == row) && (live.m_info.m_nHistory > 0);
        Link(ImVec2(start.x + startR, start.y), ImVec2(NodeX(0) - r, NodeY(row)),
             (bLive ? COL_LIVE : IM_COL32(120, 130, 155, 150)), (bLive ? 4.0f : 2.0f));
    };
    // links between slots: hover a link to see it, click to cut / restore it
    struct LINKHIT
    {
        int32 m_iCol;
        int32 m_iFrom;
        int32 m_iTo;
    };
    LINKHIT hit = { -1, -1, -1 };
    {
        const ImVec2 mouse = ImGui::GetIO().MousePos;
        bool bMouseOnBoard = ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered() &&
                             (mouse.x >= origin.x) && (mouse.x <= origin.x + width) &&
                             (mouse.y >= origin.y) && (mouse.y <= origin.y + boardH);
        // not over a circle
        for (int32 col = 0; bMouseOnBoard && (col < nLength); ++col)
        {
            for (int32 row = 0; row < 2; ++row)
            {
                float ddx = mouse.x - NodeX(col), ddy = mouse.y - NodeY(row);
                if (((ddx * ddx) + (ddy * ddy)) <= ((r + 4.0f) * (r + 4.0f)))
                    bMouseOnBoard = false;
            };
        };

        float best = em * 0.6f;
        for (int32 col = 0; bMouseOnBoard && ((col + 1) < nLength); ++col)
        {
            for (int32 a = 0; a < 2; ++a)
            {
                if (cs.m_profile.m_aSlot[col][RowButton(a)] == MOVE_NONE)
                    continue;
                for (int32 b = 0; b < 2; ++b)
                {
                    if (cs.m_profile.m_aSlot[col + 1][RowButton(b)] == MOVE_NONE)
                        continue;
                    ImVec2 p1(NodeX(col) + r, NodeY(a)), p4(NodeX(col + 1) - r, NodeY(b));
                    float k = (p4.x - p1.x) * 0.45f;
                    ImVec2 p2(p1.x + k, p1.y), p3(p4.x - k, p4.y);
                    for (int32 i = 0; i <= 24; ++i)
                    {
                        float t = static_cast<float>(i) / 24.0f, u = 1.0f - t;
                        float x = (u * u * u * p1.x) + (3.0f * u * u * t * p2.x) + (3.0f * u * t * t * p3.x) + (t * t * t * p4.x);
                        float y = (u * u * u * p1.y) + (3.0f * u * u * t * p2.y) + (3.0f * u * t * t * p3.y) + (t * t * t * p4.y);
                        float d = std::sqrt(((mouse.x - x) * (mouse.x - x)) + ((mouse.y - y) * (mouse.y - y)));
                        if (d < best)
                        {
                            best = d;
                            hit.m_iCol = col;
                            hit.m_iFrom = a;
                            hit.m_iTo = b;
                        };
                    };
                };
            };
        };

        if (hit.m_iCol >= 0)
        {
            bool bCut = IsLinkCut(hit.m_iCol, RowButton(hit.m_iFrom), RowButton(hit.m_iTo));
            ImGui::SetTooltip("%s (slot %d %s)  >  %s (slot %d %s)\n%s",
                              NodeLabel(cs.m_profile.m_aSlot[hit.m_iCol][RowButton(hit.m_iFrom)]), hit.m_iCol + 1, (hit.m_iFrom ? "S" : "W"),
                              NodeLabel(cs.m_profile.m_aSlot[hit.m_iCol + 1][RowButton(hit.m_iTo)]), hit.m_iCol + 2, (hit.m_iTo ? "S" : "W"),
                              (bCut ? "CUT - the string stops here. Click to restore." : "Click to cut this link (the other links stay)."));
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                SetLinkCut(hit.m_iCol, RowButton(hit.m_iFrom), RowButton(hit.m_iTo), !bCut);
                bd.m_bPadUsed = false;
            };
        };
    };

    for (int32 col = 0; (col + 1) < nLength; ++col)
    {
        for (int32 a = 0; a < 2; ++a)
        {
            if (cs.m_profile.m_aSlot[col][RowButton(a)] == MOVE_NONE)
                continue;
            for (int32 b = 0; b < 2; ++b)
            {
                bool bEnd = (cs.m_profile.m_aSlot[col + 1][RowButton(b)] == MOVE_NONE);
                bool bLive = ((aLiveRow[col] == a) && (aLiveRow[col + 1] == b));
                bool bCut = IsLinkCut(col, RowButton(a), RowButton(b));
                bool bHover = ((hit.m_iCol == col) && (hit.m_iFrom == a) && (hit.m_iTo == b));
                bool bPadLink = (bd.m_bPadUsed && (bd.m_iFocus == FOCUS_LINKS) && (bd.m_iSlot == col) &&
                                 (bd.m_iRow == a) && (bd.m_iLinkTo == b));
                ImVec2 p1(NodeX(col) + r, NodeY(a)), p4(NodeX(col + 1) - r, NodeY(b));

                if (bCut && !bEnd)
                {
                    // dashed red line with a cross in the middle
                    float k = (p4.x - p1.x) * 0.45f;
                    ImVec2 p2(p1.x + k, p1.y), p3(p4.x - k, p4.y);
                    ImVec2 prev = p1, mid = p1;
                    for (int32 i = 1; i <= 24; ++i)
                    {
                        float t = static_cast<float>(i) / 24.0f, u = 1.0f - t;
                        ImVec2 q((u * u * u * p1.x) + (3.0f * u * u * t * p2.x) + (3.0f * u * t * t * p3.x) + (t * t * t * p4.x),
                                 (u * u * u * p1.y) + (3.0f * u * u * t * p2.y) + (3.0f * u * t * t * p3.y) + (t * t * t * p4.y));
                        if (i % 2)
                            dl->AddLine(prev, q, ((bHover || bPadLink) ? COL_TEXT : WithAlpha(COL_LOCK, 200)), 2.0f);
                        if (i == 12)
                            mid = q;
                        prev = q;
                    };
                    float c = em * 0.38f;
                    dl->AddCircleFilled(mid, c * 1.5f, IM_COL32(16, 19, 25, 255), 16);
                    dl->AddLine(ImVec2(mid.x - c, mid.y - c), ImVec2(mid.x + c, mid.y + c), COL_LOCK, 2.5f);
                    dl->AddLine(ImVec2(mid.x - c, mid.y + c), ImVec2(mid.x + c, mid.y - c), COL_LOCK, 2.5f);
                    continue;
                };

                ImU32 colLink = (bLive ? COL_LIVE : (bEnd ? IM_COL32(110, 115, 130, 45) : WithAlpha((b == 0) ? COL_WEAK : COL_STRONG, 95)));
                if ((bHover || bPadLink) && !bEnd)
                    colLink = COL_TEXT;
                Link(p1, p4, colLink, ((bLive || bHover || bPadLink) ? 4.0f : 2.0f));
            };
        };
    };

    // start node and row labels
    dl->AddCircleFilled(start, startR, IM_COL32(32, 60, 110, 255), 40);
    dl->AddCircle(start, startR, IM_COL32(110, 170, 255, 255), 40, 2.5f);
    TextCentered(dl, font, startR * 0.55f, start, COL_TEXT, CharacterShortName(s_iEditorCharacter));
    dl->AddText(font, em * 1.25f, ImVec2(origin.x + em * 0.6f, yW - em * 1.6f), COL_WEAK, "W");
    dl->AddText(ImVec2(origin.x + em * 0.6f, yW - em * 0.35f), WithAlpha(COL_WEAK, 200), "A");
    dl->AddText(font, em * 1.25f, ImVec2(origin.x + em * 0.6f, yS + em * 0.3f), COL_STRONG, "S");
    dl->AddText(ImVec2(origin.x + em * 0.6f, yS + em * 1.55f), WithAlpha(COL_STRONG, 200), "B");

    // nodes
    CCA::MOVE hoverMove = MOVE_NUM;
    int32 hoverSlot = -1;
    for (int32 col = 0; col < nColumns; ++col)
    {
        float x = NodeX(col);
        char sz[32];
        if (col >= nLength)
        {
            // "add a slot" column
            ImVec2 c(x, yMid);
            ImGui::SetCursorScreenPos(ImVec2(x - r, yMid - r));
            ImGui::PushID(1000 + col);
            bool bClick = ImGui::InvisibleButton("add", ImVec2(r * 2.0f, r * 2.0f));
            bool bHover = ImGui::IsItemHovered();
            ImGui::PopID();
            bool bCursor = (bd.m_bPadUsed && (bd.m_iFocus == FOCUS_BOARD) && (bd.m_iSlot == col));
            DashedCircle(dl, c, r * 0.75f, (bHover || bCursor) ? COL_TEXT : COL_EMPTY, 2.0f);
            TextCentered(dl, font, r * 0.9f, ImVec2(c.x, c.y - 1.0f), (bHover || bCursor) ? COL_TEXT : COL_EMPTY, "+");
            TextCentered(dl, font, em * 0.85f, ImVec2(c.x, c.y + r * 0.75f + em * 0.7f), COL_DIM, "add slot");
            if (bCursor)
                dl->AddCircle(c, r * 0.75f + 5.0f + pulse * 2.0f, COL_CURSOR, 40, 3.0f);
            if (bClick)
            {
                SetLength(nLength + 1);
                bd.m_bPadUsed = false;
            };
            continue;
        };

        std::snprintf(sz, sizeof(sz), "SLOT %d", col + 1);
        TextCentered(dl, font, em, ImVec2(x, origin.y + em * 0.9f), COL_DIM, sz);
        if ((col == (nLength - 1)) && (nLength > SLOT_MIN))
        {
            // remove the last slot
            ImVec2 xc(x + r * 0.95f, origin.y + em * 0.9f);
            ImGui::SetCursorScreenPos(ImVec2(xc.x - em * 0.5f, xc.y - em * 0.5f));
            ImGui::PushID(2000 + col);
            if (ImGui::InvisibleButton("remove", ImVec2(em, em)))
                SetLength(nLength - 1);
            bool bHover = ImGui::IsItemHovered();
            ImGui::PopID();
            TextCentered(dl, font, em, xc, (bHover ? COL_LOCK : COL_EMPTY), "x");
            if (bHover)
                ImGui::SetTooltip("Remove slot %d", col + 1);
        };

        for (int32 row = 0; row < 2; ++row)
        {
            BUTTON button = RowButton(row);
            MOVE move = cs.m_profile.m_aSlot[col][button];
            ImVec2 c(x, NodeY(row));

            ImGui::SetCursorScreenPos(ImVec2(c.x - r, c.y - r));
            ImGui::PushID(col * 2 + row);
            bool bClick = ImGui::InvisibleButton("node", ImVec2(r * 2.0f, r * 2.0f));
            bool bHover = ImGui::IsItemHovered();
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
                ClearSlot(col, button);
            if (move != MOVE_NONE)
                DragSource(move);
            MOVE dropped = MOVE_NONE;
            if (DropTarget(dropped))
            {
                AssignSlot(col, button, dropped);
                bd.m_iSlot = col;
                bd.m_iRow = row;
            };
            ImGui::PopID();
            if (bClick)
            {
                bd.m_iSlot = col;
                bd.m_iRow = row;
                bd.m_iFocus = FOCUS_BOARD;
                bd.m_bPadUsed = false;
            };
            if (bHover)
            {
                hoverMove = move;
                hoverSlot = col;
            };

            bool bSelected = ((bd.m_iSlot == col) && (bd.m_iRow == row));
            bool bLive = (aLiveRow[col] == row) && (col < live.m_info.m_nHistory);
            bool bNow = bLive && live.m_info.m_bActive && ((col + 1) == live.m_info.m_nHistory);
            DrawMoveCircle(dl, font, c, r, move, ((row == 0) ? COL_WEAK : COL_STRONG), bLive,
                           (move != MOVE_NONE) && !IsUnlocked(move), bHover, false, (bNow ? pulse : 0.0f));
            if (bSelected)
                dl->AddCircle(c, r + 5.0f + ((bd.m_iFocus == FOCUS_BOARD) ? pulse * 2.0f : 0.0f), COL_CURSOR, 40,
                              ((bd.m_iFocus == FOCUS_BOARD) ? 3.0f : 2.0f));
        };
    };

    // last router decision, bottom of the board
    {
        char sz[192];
        size_t len = 0;
        sz[0] = '\0';
        for (int32 i = 0; bLiveMatchesEditor && (i < live.m_info.m_nHistory); ++i)
        {
            int n = std::snprintf(sz + len, sizeof(sz) - len, "%s%s", (i ? " > " : ""), NodeLabel(live.m_info.m_aMove[i]));
            if (n > 0)
                len += static_cast<size_t>(n);
        };
        if (!bLiveMatchesEditor && live.m_pChr)
            std::snprintf(sz, sizeof(sz), "Editing %s; current fighter is %s.", CharacterName(s_iEditorCharacter), CharacterName(live.m_character));
        else if (!live.m_info.m_nHistory)
            std::snprintf(sz, sizeof(sz), "%s", "Play a string: the path you take lights up here.");
        else if (len < sizeof(sz))
            std::snprintf(sz + len, sizeof(sz) - len, "   -   %s%s", (live.m_bRefused ? "refused: " : ""),
                          (live.m_info.m_bActive && !live.m_bClosed) ? "in progress" : live.m_info.m_szLastResult);
        dl->AddText(ImVec2(origin.x + em * 0.7f, origin.y + boardH - em * 1.35f),
                    (live.m_bRefused ? COL_LOCK : (live.m_info.m_bActive ? COL_LIVE : COL_DIM)), sz);
        const char* pszLegend = "dots: launch / control / wave";
        ImVec2 ls = ImGui::CalcTextSize(pszLegend);
        dl->AddText(ImVec2(origin.x + width - ls.x - em * 0.7f, origin.y + boardH - em * 1.35f), COL_DIM, pszLegend);
    };

    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + boardH + em * 0.5f));

    // ---- palette for the selected node ----
    int32 nSel = ((bd.m_iSlot < nLength) ? bd.m_iSlot : (nLength - 1));
    BUTTON selButton = RowButton(bd.m_iRow);
    MOVE aList[MOVE_NUM];
    int32 nList = PaletteList(nSel, aList, MOVE_NUM);
    {
        ImGui::TextColored((bd.m_iRow == 0) ? ImVec4(0.45f, 0.70f, 1.0f, 1.0f) : ImVec4(1.0f, 0.65f, 0.30f, 1.0f),
                           "SLOT %d  %s", nSel + 1, (bd.m_iRow == 0) ? "WEAK (A)" : "STRONG (B)");
        ImGui::SameLine();
        ImGui::TextDisabled("click a move (or drag it onto any circle)   right-click a circle = clear");

        float step = MINF(em * 5.6f, width / MAXF(1.0f, static_cast<float>(nList)));
        float pr = MINF(em * 2.1f, step * 0.40f);
        ImVec2 p0 = ImGui::GetCursorScreenPos();
        p0.x += MAXF(0.0f, (width - (step * static_cast<float>(nList))) * 0.5f);      // centred
        float py = p0.y + pr + em * 0.5f;
        for (int32 i = 0; i < nList; ++i)
        {
            MOVE move = aList[i];
            ImVec2 c(p0.x + (step * 0.5f) + (step * static_cast<float>(i)), py);
            ImGui::SetCursorScreenPos(ImVec2(c.x - pr, c.y - pr));
            ImGui::PushID(3000 + i);
            bool bClick = ImGui::InvisibleButton("pal", ImVec2(pr * 2.0f, pr * 2.0f));
            bool bHover = ImGui::IsItemHovered();
            DragSource(move);
            ImGui::PopID();
            if (bClick)
            {
                AssignSlot(nSel, selButton, move);
                bd.m_bPadUsed = false;
            };
            if (bHover)
            {
                hoverMove = move;
                hoverSlot = nSel;
            };
            bool bAssigned = (cs.m_profile.m_aSlot[nSel][selButton] == move);
            bool bCursor = (bd.m_bPadUsed && (bd.m_iFocus == FOCUS_PALETTE) && (bd.m_iPalette == i));
            DrawMoveCircle(dl, font, c, pr, move, ((bd.m_iRow == 0) ? COL_WEAK : COL_STRONG), bAssigned,
                           (move != MOVE_NONE) && !IsUnlocked(move), bHover, bCursor, pulse);
            if (bAssigned)
                TextCentered(dl, font, em * 0.8f, ImVec2(c.x, c.y + pr + em * 0.75f), COL_LIVE, "in slot");
        };
        ImGui::SetCursorScreenPos(ImVec2(origin.x, py + pr + em * 1.4f));
    };

    // ---- move card: hovered > pad cursor in the palette > selected node ----
    {
        MOVE cardMove = cs.m_profile.m_aSlot[nSel][selButton];
        int32 cardSlot = nSel;
        if ((bd.m_iFocus == FOCUS_PALETTE) && (bd.m_iPalette < nList))
            cardMove = aList[bd.m_iPalette];
        if (hoverMove != MOVE_NUM)
        {
            cardMove = hoverMove;
            cardSlot = hoverSlot;
        };
        DrawMoveCard(cardMove, cardSlot, width);
    };

    // ---- chips: switch, presets, builds, rules ----
    {
        float x = 0.0f;
        for (int32 i = 0; i < CHIP_NUM; ++i)
        {
            char sz[64];
            ChipLabel(i, sz, sizeof(sz));
            float w = ImGui::CalcTextSize(sz).x + (ImGui::GetStyle().FramePadding.x * 2.0f);
            if ((i > 0) && ((x + ImGui::GetStyle().ItemSpacing.x + w) <= width))
            {
                ImGui::SameLine();
                x += ImGui::GetStyle().ItemSpacing.x;
            }
            else
            {
                x = 0.0f;
            };
            x += w;

            bool bCursor = (bd.m_bPadUsed && (bd.m_iFocus == FOCUS_CHIPS) && (bd.m_iChip == i));
            int32 nPush = 0;
            if (i == CHIP_ENABLE)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, st.m_bEnabled ? ImVec4(0.10f, 0.45f, 0.22f, 1.0f) : ImVec4(0.30f, 0.30f, 0.34f, 1.0f));
                ++nPush;
            };
            if (bCursor)
            {
                ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
                ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 2.0f);
            };
            ImGui::PushID(4000 + i);
            if (ImGui::Button(sz))
            {
                ActivateChip(i, 1);
                bd.m_bPadUsed = false;
            };
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
                ActivateChip(i, -1);
            ImGui::PopID();
            if (bCursor)
            {
                ImGui::PopStyleVar();
                ImGui::PopStyleColor();
            };
            if (nPush)
                ImGui::PopStyleColor(nPush);
        };
    };

    ImGui::Spacing();
    if (bd.m_iFocus == FOCUS_LINKS)
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "LINK MODE: up / down picks the link to slot %d W or S,  A cuts / restores it,  "
                           "left / right moves along,  B or Y back.", bd.m_iSlot + 2);
    else
        ImGui::TextDisabled("Mouse: click a link to cut / restore it.  Pad: D-pad  A pick / place  B back  X clear  Y links  LB/RB tabs.  "
                            "Keys: arrows  Enter  Esc  Backspace  Delete (links).  F3 board, F5 custom combos ON/OFF.");

    ImGui::EndChild();
};

#else

/*static*/ void CCustomComboArchitect::DrawBoardImGui(float /*fHeight*/)
{
};

#endif /* defined(TMNT2_IMGUI) */

#endif /* defined(TMNT2_DEBUG_TOOLS) */
