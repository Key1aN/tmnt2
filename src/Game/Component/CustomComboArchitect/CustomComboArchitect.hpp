#pragma once

#if defined(TMNT2_DEBUG_TOOLS)

#include "Game/Component/Player/PlayerTypes.hpp"


class CPlayerCharacter;


//
//  Custom Combo Architect v0.4.0 (Debug Tools builds only).
//
//  A God Hand style combo editor for the ground string: every position of the
//  string (slot) has one move for the Weak button (A) and one for the Strong
//  button (B). Pressing W, S, W, S plays slot 1 Weak, slot 2 Strong, slot 3
//  Weak, slot 4 Strong. Each input advances the string by one slot.
//
//  The moves are each character's own attack statuses (A, AA, AAB,
//  AAC, AABB, AABC, AABBB, AABBC, B, RunAttack). A move is played by entering
//  its retail status, so its motion, hit spheres, damage, knockback, slash
//  trails, voice, charge wave, technical-action events and every Combat
//  Overhaul hook (aim, steering, lock-on, dash cancel) stay exactly retail.
//  Only the routing changes: which status comes next, and when.
//
//  A transition happens at the current move's connect point (the authored
//  chain time from the motion data, or for moves without one the end of
//  their recovery / their last hit), never earlier, so no active hit of the
//  current move is skipped and no two moves' hit windows overlap.
//
//  With the switch OFF (default), or for AI companions and recorded demos,
//  the retail combo tree runs unchanged. Each of the eight playable
//  characters has an independent board and three independent saved builds.
//
class CCustomComboArchitect
{
public:
    enum BUTTON
    {
        BUTTON_NONE = 0,
        BUTTON_WEAK,
        BUTTON_STRONG,
        BUTTON_NUM,
    };

    enum MOVE
    {
        MOVE_NONE = 0,
        MOVE_A,
        MOVE_AA,
        MOVE_AAB,
        MOVE_AAC,
        MOVE_AABB,
        MOVE_AABC,
        MOVE_AABBB,
        MOVE_AABBC,
        MOVE_B,             // uncharged release of the strong attack
        MOVE_RUN,           // RunAttack
        MOVE_CHARGE,        // retail charge (hold B): opener only
        MOVE_NUM,
    };

    enum
    {
        SLOT_MAX = 6,
        SLOT_MIN = 3,
        HISTORY_MAX = SLOT_MAX,
    };

    struct MOVEINFO
    {
        MOVE                m_move;
        const char*         m_pszMotion;    // verified motion identifier (leonardo.lpac)
        const char*         m_pszName;      // readable name, derived from the motion data
        PLAYERTYPES::STATUS m_status;       // retail status that plays it
        float               m_fChainTime;   // authored chain connect time, 0 = none in the data
        float               m_fLastHitEnd;  // end of the last hit sphere (motion seconds)
        float               m_fDuration;    // motion length (motion seconds)
        bool                m_bOpener;      // may be slot 1
        bool                m_bFollowUp;    // may be slot 2+
        bool                m_bExperimental;// source-verified, gameplay not yet confirmed
    };

    struct ROUTEINFO
    {
        int32 m_nHistory;
        MOVE  m_aMove[HISTORY_MAX];
        BUTTON m_aButton[HISTORY_MAX];
        char  m_szLastResult[64];
        bool  m_bActive;
    };

public:
    // settings
    static bool IsEnabled(void);
    static void SetEnabled(bool bEnable);
    static const MOVEINFO& GetMoveInfo(MOVE move);
    static const MOVEINFO& GetMoveInfoForCharacter(int32 character, MOVE move);
    static int32 GetEditorCharacter(void);
    static void SetEditorCharacter(int32 character);

    // queries / hooks (all no-ops while disabled)
    static bool OwnsChain(const CPlayerCharacter& rPlayerChr);                 // PlayerCharacter::CheckAttackConnect
    static void OnManipulatorInput(CPlayerCharacter& rPlayerChr, bool bHuman, int32 iAttack); // 0 none 1 A 2 B 3 C
    static bool TryOpener(CPlayerCharacter& rPlayerChr, int32 iAttack);      // Manipulator::RunGrounding
    static void OnPlayerRun(CPlayerCharacter& rPlayerChr);                     // PlayerCharacter::Run

    // display
    static bool GetHudText(int32 nPlayerNo, char* pszLine1, char* pszLine2, size_t capacity);
    static bool IsHudEnabled(void);
    static float GetBadgeTime(void);

    // Debug Tools page (COMBO EDITOR)
    static int32 GetItemNum(void);
    static bool IsNumericItem(int32 index);
    static const char* GetItemHeader(int32 index);
    static void FormatItem(int32 index, char* pszBuffer, size_t capacity);
    static void GetItemHelp(int32 index, const char*& rpszScope, const char*& rpszDescription);
    static void AdjustItem(int32 index, int32 direction, int32 multiplier);
    static void ResetItem(int32 index);
    static void ResetAll(void);

    // ---- visual Combo Board (v0.2.0) ----
    enum BOARDINPUT
    {
        BOARDINPUT_UP = 0,
        BOARDINPUT_DOWN,
        BOARDINPUT_LEFT,
        BOARDINPUT_RIGHT,
        BOARDINPUT_ACCEPT,      // Enter / A
        BOARDINPUT_BACK,        // Esc / B (only while BoardWantsBack)
        BOARDINPUT_CLEAR,       // Backspace / X
        BOARDINPUT_TOGGLE,      // custom combos ON / OFF
        BOARDINPUT_LINKS,       // Delete / Y: edit the links out of the selected circle
    };

    struct HUDSTATE
    {
        int32  m_nLength;
        MOVE   m_aSlot[SLOT_MAX][BUTTON_NUM];
        bool   m_abLocked[SLOT_MAX][BUTTON_NUM];
        int32  m_nHistory;
        MOVE   m_aMove[HISTORY_MAX];
        BUTTON m_aButton[HISTORY_MAX];
        bool   m_bActive;       // string in progress
        bool   m_bRefused;      // last press was refused (locked, empty, limit...)
        float  m_fAlpha;        // 0..1, fades out after the string ends
        char   m_szResult[64];  // upper case, for the game font
    };

    static void DrawBoardImGui(float fHeight);         // Debug Tools ImGui page body
    static bool BoardInput(BOARDINPUT input);           // pad / keyboard on the COMBO tab
    static bool BoardWantsBack(void);                   // true while the move picker is open
    static bool GetHudState(int32 nPlayerNo, HUDSTATE& rState);
    static int32 GetHudMode(void);                      // 0 off, 1 fade, 2 always
    static const char* GetMoveRole(MOVE move);          // short readable role ("Launcher")
    static void Save(void);                             // TMNT2_combos.ini (profile, rules, builds)

    // test support (deterministic, no game objects): returns the move the
    // router would pick, or MOVE_NONE with the reason in pszReason.
    static MOVE PreviewRoute(int32 nSlot, BUTTON button, MOVE moveCurrent, int32 nRepeat,
                             char* pszReason, size_t capacity, BUTTON buttonCurrent = BUTTON_NONE,
                             int32 character = -1);

    // v0.3.0: cut links. A cut link from slot N (button "from") to slot N+1
    // (button "to") stops the string there; the other links into that slot
    // still work. nFromSlot is 0-based.
    static void SetLinkCut(int32 nFromSlot, BUTTON from, BUTTON to, bool bCut);
    static bool IsLinkCut(int32 nFromSlot, BUTTON from, BUTTON to);
};

#endif /* defined(TMNT2_DEBUG_TOOLS) */
