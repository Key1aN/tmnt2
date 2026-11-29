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

#include <cstdio>
#include <cstring>


namespace
{
    typedef CCustomComboArchitect CCA;

    //
    //  Leonardo move library.
    //
    //  Every number below was read from the retail US data (TMNT.DAT ->
    //  player/leonardo/leonardo.lpac -> leonardo.chr motion parameters and the
    //  .anm durations; leonardo_EXa / _EXb carry identical data). Chain time =
    //  the motion's authored chain "end" (the retail connect instant, see
    //  CChainMotionParameter); 0 means the motion has no chain block, i.e. it
    //  is a retail finisher. Last hit end = the latest hit-sphere end time.
    //
    //  Readable names only describe the data (hit count, reaction, power).
    //
    static const CCA::MOVEINFO s_aMove[CCA::MOVE_NUM] =
    {
        //  move              motion        readable name (from data)       status                                chain    lastHit  length  open   follow exper.
        { CCA::MOVE_NONE,    "-",          "(empty)",                      PLAYERTYPES::STATUS_INVALID,          0.0f,    0.0f,    0.0f,   false, false, false },
        { CCA::MOVE_A,       "A",          "1 hit, knock, power 5",        PLAYERTYPES::STATUS_ATTACK_A,         0.2333f, 0.2000f, 0.5333f, true, true,  false },
        { CCA::MOVE_AA,      "AA",         "1 hit, knock, power 5",        PLAYERTYPES::STATUS_ATTACK_AA,        0.2000f, 0.2000f, 0.6000f, true, true,  false },
        { CCA::MOVE_AAB,     "AAB",        "2 hits, knock, 5+5",           PLAYERTYPES::STATUS_ATTACK_AAB,       0.4333f, 0.4333f, 0.7333f, true, true,  false },
        { CCA::MOVE_AAC,     "AAC",        "2 hits, launch, 5+10",         PLAYERTYPES::STATUS_ATTACK_AAC,       0.0f,    0.5000f, 1.0000f, true, true,  false },
        { CCA::MOVE_AABB,    "AABB",       "1 hit, knock, power 15",       PLAYERTYPES::STATUS_ATTACK_AABB,      0.4667f, 0.4000f, 0.7333f, true, true,  false },
        { CCA::MOVE_AABC,    "AABC",       "1 hit, stun 4 s, power 10",    PLAYERTYPES::STATUS_ATTACK_AABC,      0.0f,    0.4333f, 0.6667f, true, true,  false },
        { CCA::MOVE_AABBB,   "AABBB",      "4 hits, knock, 3+3+3+6",       PLAYERTYPES::STATUS_ATTACK_AABBB,     0.0f,    0.6667f, 0.7333f, true, true,  false },
        { CCA::MOVE_AABBC,   "AABBC",      "1 hit + charge wave, 5",       PLAYERTYPES::STATUS_ATTACK_AABBC,     0.0f,    0.4333f, 0.7333f, true, true,  false },
        { CCA::MOVE_B,       "B",          "uncharged, launch, power 10",  PLAYERTYPES::STATUS_ATTACK_B,         0.0f,    0.4000f, 0.9000f, true, true,  true  },
        { CCA::MOVE_RUN,     "RunAttack",  "2 hits, launch, 4+6",          PLAYERTYPES::STATUS_ATTACK_RUN,       0.0f,    0.4333f, 0.8333f, true, true,  true  },
        { CCA::MOVE_CHARGE,  "B (hold)",   "retail charge attack",         PLAYERTYPES::STATUS_ATTACK_B_CHARGE,  0.0f,    0.4000f, 0.9000f, true, false, false },
    };


    enum PRESET
    {
        PRESET_SHOWCASE = 0,
        PRESET_CLASSIC,
        PRESET_CUSTOM,
        PRESET_NUM,
    };

    static const char* s_apszPreset[PRESET_NUM] = { "Showcase mix", "Classic path (A A B B B)", "Custom" };

    struct PRESETDATA
    {
        int32 m_nLength;
        CCA::MOVE m_aSlot[CCA::SLOT_MAX][CCA::BUTTON_NUM];   // [slot][button], BUTTON_NONE column unused
    };

    static const PRESETDATA s_aPresetData[PRESET_CUSTOM] =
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
        bool                m_bHuman;
        bool                m_bActive;
        bool                m_bClosed;
        int32               m_nSlot;
        CCA::MOVE           m_move;
        PLAYERTYPES::STATUS m_status;
        int32               m_nRepeat;
        CCA::BUTTON         m_latched;
        CCA::ROUTEINFO      m_info;
    };


    struct STATE
    {
        bool      m_bEnabled;
        int32     m_iPreset;
        PRESETDATA m_profile;
        bool      m_bSandbox;           // false = crystal unlocks as retail
        int32     m_iRecovery;
        int32     m_nMaxRepeat;         // same move in a row; SLOT_MAX = no limit
        bool      m_bExperimental;
        bool      m_bHud;
        float     m_fBadgeStart;
        CHAIN     m_aChain[GAMETYPES::PLAYERS_MAX];
    };


    static STATE s_cca;
    static bool s_bInit = false;


    static void ApplyPreset(STATE& st, int32 iPreset)
    {
        if ((iPreset < 0) || (iPreset >= PRESET_CUSTOM))
            return;

        st.m_iPreset = iPreset;
        st.m_profile = s_aPresetData[iPreset];
    };


    static void ResetChain(CHAIN& c, const char* pszResult)
    {
        bool bHuman = c.m_bHuman;
        const CPlayerCharacter* pChr = c.m_pChr;
        CCA::ROUTEINFO info = c.m_info;

        std::memset(&c, 0, sizeof(c));
        c.m_bHuman = bHuman;
        c.m_pChr = pChr;
        c.m_move = CCA::MOVE_NONE;
        c.m_status = PLAYERTYPES::STATUS_INVALID;
        c.m_latched = CCA::BUTTON_NONE;

        // keep the finished string on screen until the next one starts
        c.m_info = info;
        c.m_info.m_bActive = false;
        if (pszResult)
            std::snprintf(c.m_info.m_szLastResult, sizeof(c.m_info.m_szLastResult), "%s", pszResult);
    };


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
            s_cca.m_bHud = true;
            s_cca.m_fBadgeStart = -1000.0f;
            ApplyPreset(s_cca, PRESET_SHOWCASE);
            for (CHAIN& c : s_cca.m_aChain)
                ResetChain(c, nullptr);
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


    static float ConnectTime(CCA::MOVE move)
    {
        const CCA::MOVEINFO& info = s_aMove[move];
        if (info.m_fChainTime > 0.0f)
            return info.m_fChainTime;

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

        if (rPlayerChr.GetID() != PLAYERID::ID_LEO)
            return false;

        int32 no = rPlayerChr.GetPlayerNo();
        if ((no < 0) || (no >= GAMETYPES::PLAYERS_MAX))
            return false;

        return St().m_aChain[no].m_bHuman;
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
            ResetChain(c, pszReason);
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
        CCA::MOVE next = CCA::PreviewRoute(c.m_nSlot + 1, button, c.m_move, c.m_nRepeat, szReason, sizeof(szReason));
        if (next == CCA::MOVE_NONE)
        {
            c.m_bClosed = true;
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


/*static*/ const CCustomComboArchitect::MOVEINFO& CCustomComboArchitect::GetMoveInfo(MOVE move)
{
    if ((move < 0) || (move >= MOVE_NUM))
        move = MOVE_NONE;
    return s_aMove[move];
};


/*static*/ CCustomComboArchitect::MOVE
CCustomComboArchitect::PreviewRoute(int32 nSlot, BUTTON button, MOVE moveCurrent, int32 nRepeat,
                                    char* pszReason, size_t capacity)
{
    STATE& st = St();

    if ((button != BUTTON_WEAK) && (button != BUTTON_STRONG))
    {
        std::snprintf(pszReason, capacity, "%s", "no button");
        return MOVE_NONE;
    };

    if ((nSlot < 0) || (nSlot >= st.m_profile.m_nLength))
    {
        std::snprintf(pszReason, capacity, "end of string (%d slots)", st.m_profile.m_nLength);
        return MOVE_NONE;
    };

    MOVE move = st.m_profile.m_aSlot[nSlot][button];
    const MOVEINFO& info = GetMoveInfo(move);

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

    pChain->m_bHuman = bHuman;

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
    MOVE move = St().m_profile.m_aSlot[0][button];

    // the retail opener for that button: let the retail code play it
    if ((move == MOVE_NONE) ||
        ((button == BUTTON_WEAK) && (move == MOVE_A)) ||
        ((button == BUTTON_STRONG) && (move == MOVE_CHARGE)))
    {
        return false;
    };

    CHAIN* pChain = ChainOf(rPlayerChr);
    char szReason[64];
    if (PreviewRoute(0, button, MOVE_NONE, 0, szReason, sizeof(szReason)) == MOVE_NONE)
    {
        // a locked / hidden opener falls back to the retail button
        if (pChain)
            std::snprintf(pChain->m_info.m_szLastResult, sizeof(pChain->m_info.m_szLastResult), "%s", szReason);
        return false;
    };

    PlayMove(rPlayerChr, move);
    if (pChain)
    {
        pChain->m_pChr = &rPlayerChr;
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
    float fConnect = ConnectTime(c.m_move);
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
        std::snprintf(c.m_info.m_szLastResult, sizeof(c.m_info.m_szLastResult), "no press by slot %d connect point", c.m_nSlot + 1);
        LogLine(rPlayerChr, "CLOSED", c.m_info.m_szLastResult);
        ComboLog().Flush();
    };
};


/*static*/ bool CCustomComboArchitect::GetHudText(int32 nPlayerNo, char* pszLine1, char* pszLine2, size_t capacity)
{
    STATE& st = St();
    if (!st.m_bEnabled || !st.m_bHud)
        return false;

    if ((nPlayerNo < 0) || (nPlayerNo >= GAMETYPES::PLAYERS_MAX))
        nPlayerNo = HumanPlayerNo();

    const CHAIN& c = st.m_aChain[nPlayerNo];
    char szString[96];
    FormatString(c, szString, sizeof(szString));

    std::snprintf(pszLine1, capacity, "CUSTOM COMBO %s  %s", (c.m_info.m_bActive ? "|" : "-"), szString);
    std::snprintf(pszLine2, capacity, "%s", c.m_info.m_szLastResult[0] ? c.m_info.m_szLastResult : "press A / B (Leonardo)");
    return true;
};


/*static*/ bool CCustomComboArchitect::IsHudEnabled(void)
{
    return (St().m_bEnabled && St().m_bHud);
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
    case ITEM_ENABLE:        return "CUSTOM COMBO ARCHITECT v0.1.0 (LEONARDO)";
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

    // Label and value are separated by two or more spaces and a switch value
    // is exactly ON / OFF: the Debug Tools menu relies on both.
    if (index == ITEM_ENABLE)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Custom combos (F5)", st.m_bEnabled ? "ON" : "OFF");
    }
    else if (index == ITEM_CHARACTER)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Character", "Leonardo (others: retail)");
    }
    else if (index == ITEM_PRESET)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Preset", s_apszPreset[st.m_iPreset]);
    }
    else if (index == ITEM_LENGTH)
    {
        std::snprintf(pszBuffer, capacity, "%-29s  %d slots", "String length", st.m_profile.m_nLength);
    }
    else if ((index >= ITEM_SLOT_FIRST) && (index <= ITEM_SLOT_LAST))
    {
        int32 nSlot = (index - ITEM_SLOT_FIRST) / 2;
        BUTTON button = (((index - ITEM_SLOT_FIRST) % 2) ? BUTTON_STRONG : BUTTON_WEAK);
        MOVE move = st.m_profile.m_aSlot[nSlot][button];
        const MOVEINFO& info = s_aMove[move];

        char szLabel[40];
        std::snprintf(szLabel, sizeof(szLabel), "Slot %d %s", nSlot + 1, (button == BUTTON_WEAK) ? "Weak" : "Strong");

        if (nSlot >= st.m_profile.m_nLength)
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
            std::snprintf(pszBuffer, capacity, "%-29s  %s  %s%s", szLabel, info.m_pszMotion, info.m_pszName, pszTag);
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
        std::snprintf(pszBuffer, capacity, "%-29s  %s", "Combo HUD", st.m_bHud ? "ON" : "OFF");
    }
    else if (index == ITEM_STATUS_MODE)
    {
        const char* pszMode = (st.m_bEnabled ? "CUSTOM ROUTER (Leonardo)" : "RETAIL COMBO TREE");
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
        rpszScope = "LIVE - LEONARDO - HUMAN PLAYER";
        rpszDescription = "ON: Leonardo's ground string follows the slots below. Each press of Weak (A) or Strong (B) plays that slot's move and moves to the next slot, so W S W S plays slot 1 Weak, slot 2 Strong, slot 3 Weak, slot 4 Strong. The moves are Leonardo's own attacks with their retail hits, damage and effects. OFF: the retail combo tree. F5 switches at any time. Independent of F6 (Combat Overhaul).";
    }
    else if (index == ITEM_CHARACTER)
    {
        rpszScope = "PROTOTYPE";
        rpszDescription = "Only Leonardo uses custom strings in this version. Every other character, AI companions and recorded demos keep the retail combo tree.";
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
        rpszDescription = "The move this button plays at this position. Names are the motion identifiers in Leonardo's data; the text after them is read from the same data (hits, reaction, base power before upgrades). '-' ends the string on that button. Slot 1 Strong 'B (hold)' keeps the retail charge attack. [LOCKED] = needs the crystal upgrade (see Crystal unlocks). [TEST] = verified in the source, not yet in play.";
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
        rpszDescription = "What routes Leonardo's attacks right now, the last string played (W / S and the move per slot) and why the last string ended or which move the router chose.";
    }
    else if (index == ITEM_RESET_DEFAULT)
    {
        rpszScope = "LIVE";
        rpszDescription = "Puts the Showcase mix back and the rules to their defaults. Keeps custom combos ON or OFF.";
    }
    else if (index == ITEM_RESTORE_RETAIL)
    {
        rpszScope = "LIVE";
        rpszDescription = "Switches custom combos OFF: Leonardo uses the retail combo tree again (with Combat Overhaul AFTER its own rules still apply; F6 switches those).";
    };
};


/*static*/ void CCustomComboArchitect::AdjustItem(int32 index, int32 direction, int32 multiplier)
{
    STATE& st = St();
    int32 step = ((direction < 0) ? -1 : 1);
    (void)multiplier;

    if (index == ITEM_ENABLE)
    {
        SetEnabled(!st.m_bEnabled);
    }
    else if (index == ITEM_PRESET)
    {
        int32 p = st.m_iPreset + step;
        if (p < 0)
            p = PRESET_CUSTOM - 1;
        if (p >= PRESET_CUSTOM)
            p = 0;
        ApplyPreset(st, p);
    }
    else if (index == ITEM_LENGTH)
    {
        int32 n = st.m_profile.m_nLength + step;
        if (n < SLOT_MIN)
            n = SLOT_MIN;
        if (n > SLOT_MAX)
            n = SLOT_MAX;
        st.m_profile.m_nLength = n;
        st.m_iPreset = PRESET_CUSTOM;
    }
    else if ((index >= ITEM_SLOT_FIRST) && (index <= ITEM_SLOT_LAST))
    {
        int32 nSlot = (index - ITEM_SLOT_FIRST) / 2;
        BUTTON button = (((index - ITEM_SLOT_FIRST) % 2) ? BUTTON_STRONG : BUTTON_WEAK);
        st.m_profile.m_aSlot[nSlot][button] = CycleMove(nSlot, st.m_profile.m_aSlot[nSlot][button], step);
        st.m_iPreset = PRESET_CUSTOM;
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
                    MOVE& m = st.m_profile.m_aSlot[s][b];
                    if (s_aMove[m].m_bExperimental)
                        m = ((s > 0) ? MOVE_NONE : ((b == BUTTON_WEAK) ? MOVE_A : MOVE_CHARGE));
                };
            };
        };
    }
    else if (index == ITEM_HUD)
    {
        st.m_bHud = !st.m_bHud;
    }
    else if (index == ITEM_RESET_DEFAULT)
    {
        ResetAll();
    }
    else if (index == ITEM_RESTORE_RETAIL)
    {
        SetEnabled(false);
    };
};


/*static*/ void CCustomComboArchitect::ResetItem(int32 index)
{
    STATE& st = St();

    if (index == ITEM_PRESET)
    {
        ApplyPreset(st, PRESET_SHOWCASE);
    }
    else if (index == ITEM_LENGTH)
    {
        st.m_profile.m_nLength = s_aPresetData[PRESET_SHOWCASE].m_nLength;
        st.m_iPreset = PRESET_CUSTOM;
    }
    else if ((index >= ITEM_SLOT_FIRST) && (index <= ITEM_SLOT_LAST))
    {
        int32 nSlot = (index - ITEM_SLOT_FIRST) / 2;
        int32 b = (((index - ITEM_SLOT_FIRST) % 2) ? BUTTON_STRONG : BUTTON_WEAK);
        st.m_profile.m_aSlot[nSlot][b] = s_aPresetData[PRESET_SHOWCASE].m_aSlot[nSlot][b];
        st.m_iPreset = PRESET_CUSTOM;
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
        st.m_bHud = true;
    };
};


/*static*/ void CCustomComboArchitect::ResetAll(void)
{
    STATE& st = St();
    ApplyPreset(st, PRESET_SHOWCASE);
    st.m_bSandbox = false;
    st.m_iRecovery = RECOVERY_FULL;
    st.m_nMaxRepeat = 2;
    st.m_bExperimental = false;
    st.m_bHud = true;
};

#endif /* defined(TMNT2_DEBUG_TOOLS) */
