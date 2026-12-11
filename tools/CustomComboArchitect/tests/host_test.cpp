// Custom Combo Architect host test: runs the real CustomComboArchitect.cpp
// against a simulated Leonardo (stub/Game/Component/Player/PlayerCharacter.hpp)
// at 60 frames per second, in the same order the game runs it each frame:
//   CManipulator::Run  -> CCA::OnManipulatorInput, RunGrounding -> CCA::TryOpener
//   CPlayerCharacter::Run -> state machine (motion time, motion end -> IDLE)
//                         -> CCA::OnPlayerRun (routing at the connect point)
//
// Build: g++ -std=gnu++14 -DTMNT2_DEBUG_TOOLS -include stub/prelude.hpp
//        -Istub -I../../../src host_test.cpp ../../../src/Game/Component/CustomComboArchitect/CustomComboArchitect.cpp
#include "Game/Component/Player/PlayerCharacter.hpp"
#include "Game/Component/CustomComboArchitect/CustomComboArchitect.hpp"
#include "Game/Component/CombatOverhaul/CombatOverhaul.hpp"
#include "Game/Component/GameData/GameData.hpp"
#include "Game/Component/GameMain/GameProperty.hpp"
#include "System/PC/PCModFeatures.hpp"
#include "System/PC/PCFrameStats.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

float CCombatOverhaul::s_fLate = 0.0f;
bool CCombatOverhaul::s_bOn = true;
CRecordStub CGameData::s_rec;
float CGameProperty::s_fTime = 0.0f;
bool CPCModFeatures::s_bAssist = false;
bool CPCModFeatures::s_bPackage = true;
std::vector<std::string> CPCDebugLogFile::s_lines;

typedef CCustomComboArchitect CCA;

// Retail US .anm durations for every playable character.
float CPlayerCharacter::Duration(const std::string& m) const
{
    static const char* names[] = { "A", "AA", "AAB", "AAC", "AABB", "AABC", "AABBB", "AABBC", "B", "RunAttack" };
    static const float d[PLAYERID::ID_MAX][10] = {
        { .5333f,.6000f,.7333f,1.0000f,.7333f,.6667f,.7333f,.7333f,.9000f,.8333f },
        { .5333f,.6000f,.6667f,1.0000f,.8667f,.8667f,.8667f,1.0667f,.7000f,.6333f },
        { .7333f,.9333f,1.0000f,1.4000f,.7000f,.8667f,.6667f,.8667f,1.0000f,.9333f },
        { .5333f,.9333f,.5333f,.9333f,.6667f,1.0667f,.9333f,1.0667f,1.0333f,.7333f },
        { .8000f,.6000f,.6667f,1.0667f,.8000f,.6000f,1.0000f,.8667f,.8000f,.9000f },
        { .6000f,.6667f,.6000f,1.0667f,1.0000f,1.2000f,1.0667f,1.0000f,1.0333f,1.0000f },
        { .5667f,.6000f,.5333f,.8667f,.6667f,.8667f,.8667f,.8667f,1.0333f,1.0000f },
        { .5333f,.6667f,.6667f,.8000f,.7333f,.8000f,1.0000f,1.1333f,1.4000f,.8333f },
    };
    for (int i = 0; i < 10; ++i)
        if (m == names[i])
            return d[m_id][i];
    return 1.0f;
}

const char* CPlayerCharacter::MotionOf(PLAYERTYPES::STATUS s)
{
    switch (s)
    {
    case PLAYERTYPES::STATUS_ATTACK_A: return "A";
    case PLAYERTYPES::STATUS_ATTACK_AA: return "AA";
    case PLAYERTYPES::STATUS_ATTACK_AAB: return "AAB";
    case PLAYERTYPES::STATUS_ATTACK_AAC: return "AAC";
    case PLAYERTYPES::STATUS_ATTACK_AABB: return "AABB";
    case PLAYERTYPES::STATUS_ATTACK_AABC: return "AABC";
    case PLAYERTYPES::STATUS_ATTACK_AABBB: return "AABBB";
    case PLAYERTYPES::STATUS_ATTACK_AABBC: return "AABBC";
    case PLAYERTYPES::STATUS_ATTACK_RUN: return "RunAttack";
    default: return nullptr;
    }
}

static int s_nFail = 0, s_nPass = 0;
static const float DT = 1.0f / 60.0f;

struct PRESS { float t; int attack; float hold; };   // attack 1 A, 2 B, 3 C; hold = B held seconds

// One frame of the game loop for the simulated player.
static void Frame(CPlayerCharacter& chr, int attack, bool bHuman, bool bHoldB)
{
    CCA::OnManipulatorInput(chr, bHuman, attack);

    // Manipulator: RunGrounding from a free status (retail opener / TryOpener)
    PLAYERTYPES::STATUS s = chr.GetStatus();
    bool bFree = (s == PLAYERTYPES::STATUS_IDLE) || (s == PLAYERTYPES::STATUS_WALK) || (s == PLAYERTYPES::STATUS_RUN);
    if (bFree && ((attack == 1) || (attack == 2)))
    {
        if (!CCA::TryOpener(chr, attack))
            chr.Enter((attack == 1) ? PLAYERTYPES::STATUS_ATTACK_A : PLAYERTYPES::STATUS_ATTACK_B_CHARGE);
    }
    // Manipulator: RunAttackBCharge (button released -> B)
    if ((chr.GetStatus() == PLAYERTYPES::STATUS_ATTACK_B_CHARGE) && !bHoldB)
        chr.Enter(PLAYERTYPES::STATUS_ATTACK_B);

    chr.Step(DT);
    CCA::OnPlayerRun(chr);
    CGameProperty::s_fTime += DT;
}

static std::vector<std::string> Run(CPlayerCharacter& chr, std::vector<PRESS> presses, float total, bool bHuman = true)
{
    PLAYERID::VALUE id = chr.m_id;
    chr = CPlayerCharacter();
    chr.m_id = id;
    float t = 0.0f;
    size_t next = 0;
    float holdUntil = -1.0f;
    while (t < total)
    {
        int attack = 0;
        if ((next < presses.size()) && (t + 1e-4f >= presses[next].t))
        {
            attack = presses[next].attack;
            if (presses[next].hold > 0.0f)
                holdUntil = t + presses[next].hold;
            ++next;
        }
        Frame(chr, attack, bHuman, t < holdUntil);
        t += DT;
    }
    return chr.m_log;
}

static std::string Join(const std::vector<std::string>& v)
{
    std::string s;
    for (size_t i = 0; i < v.size(); ++i)
        s += (i ? " " : "") + v[i];
    return s;
}

static void Expect(const char* name, const std::vector<std::string>& got, const char* want)
{
    std::string g = Join(got);
    bool ok = (g == want);
    std::printf("[%s] %-46s got: %-28s want: %s\n", ok ? "PASS" : "FAIL", name, g.c_str(), want);
    (ok ? s_nPass : s_nFail)++;
}

static void ExpectTrue(const char* name, bool b)
{
    std::printf("[%s] %s\n", b ? "PASS" : "FAIL", name);
    (b ? s_nPass : s_nFail)++;
}

// presses spaced so each lands during the previous move, before its connect point
static std::vector<PRESS> Seq(const char* buttons, float spacing = 0.12f)
{
    std::vector<PRESS> v;
    float t = 0.05f;
    for (const char* p = buttons; *p; ++p)
    {
        v.push_back({ t, (*p == 'W') ? 1 : 2, (*p == 'S' && p == buttons) ? 0.05f : 0.0f });
        t += spacing;
    }
    return v;
}

int main()
{
    CPlayerCharacter chr;

    // ---- disabled: nothing is routed (retail tree owns the string) ----
    CCA::SetEnabled(false);
    Expect("OFF: W W W keeps retail (no routing)", Run(chr, Seq("WWW"), 3.0f), "A");
    ExpectTrue("OFF: OwnsChain false", !CCA::OwnsChain(chr));

    // ---- package not enabled in the manager: F5 cannot switch it on ----
    CPCModFeatures::s_bPackage = false;
    CCA::SetEnabled(true);
    ExpectTrue("package off: F5 keeps the retail tree", !CCA::IsEnabled());
    CPCModFeatures::s_bPackage = true;

    CCA::SetEnabled(true);
    CCA::ResetAll();
    CGameData::s_rec.m_secret = { 3, 3, 3, 3 };     // all crystal upgrades

    // ---- Showcase mix: slot moves per button ----
    Expect("W-W-S  = A, AA, AAC", Run(chr, Seq("WWS", 0.18f), 4.0f), "A AA AAC");
    Expect("W-S-W  = A, AAB, AABB", Run(chr, Seq("WSW", 0.18f), 4.0f), "A AAB AABB");
    Expect("S-W-W  = charge B, AA, AABB", Run(chr, { { 0.05f, 2, 0.10f }, { 0.4f, 1, 0 }, { 1.0f, 1, 0 } }, 4.0f), "B AA AABB");
    Expect("S-S-W  = charge B, AAB, AABB", Run(chr, { { 0.05f, 2, 0.10f }, { 0.4f, 2, 0 }, { 1.1f, 1, 0 } }, 4.0f), "B AAB AABB");
    Expect("W-W-W-W = A, AA, AABB, AABBB", Run(chr, Seq("WWWW", 0.2f), 5.0f), "A AA AABB AABBB");
    Expect("W-S-S-S = A, AAB, AAC, AABC", Run(chr, { { 0.05f, 1, 0 }, { 0.2f, 2, 0 }, { 0.5f, 2, 0 }, { 1.2f, 2, 0 } }, 5.0f), "A AAB AAC AABC");

    // ---- string ends after the last slot; next press starts at slot 1 ----
    Expect("5th press after 4 slots is dropped", Run(chr, { { 0.05f, 1, 0 }, { 0.2f, 1, 0 }, { 0.4f, 1, 0 }, { 0.9f, 1, 0 }, { 1.4f, 1, 0 } }, 5.0f), "A AA AABB AABBB");
    Expect("after the string, W starts slot 1 again", Run(chr, { { 0.05f, 1, 0 }, { 0.2f, 1, 0 }, { 1.5f, 1, 0 } }, 4.0f), "A AA A");

    // ---- connect timing: a press is used at the connect point, not earlier ----
    {
        Run(chr, { { 0.05f, 1, 0 }, { 0.06f, 1, 0 } }, 0.20f);
        ExpectTrue("press latched early: still in A at 0.20 s (connect 0.233)", chr.m_motion == "A");
        Run(chr, { { 0.05f, 1, 0 }, { 0.06f, 1, 0 } }, 0.32f);
        ExpectTrue("... and AA has started by 0.32 s", chr.m_motion == "AA");
    }

    // ---- late press: retail (no window) drops it; Overhaul 17 window keeps it ----
    CCombatOverhaul::s_fLate = 0.0f;
    Expect("late W (after connect), no window: dropped", Run(chr, { { 0.0f, 1, 0 }, { 0.30f, 1, 0 } }, 2.0f), "A");
    CCombatOverhaul::s_fLate = 0.30f;
    Expect("late W, Overhaul 17 window 0.30 s: AA", Run(chr, { { 0.0f, 1, 0 }, { 0.30f, 1, 0 } }, 2.0f), "A AA");
    CCombatOverhaul::s_fLate = 0.0f;

    // ---- rapid presses: one press per slot ----
    {
        std::vector<PRESS> mash;
        for (int i = 0; i < 6; ++i)
            mash.push_back({ 0.05f + i * 0.02f, 1, 0 });
        Expect("6 W presses inside A = one follow-up only", Run(chr, mash, 3.0f), "A AA");
    }

    // ---- Strong replaces a kept Weak (retail latch rule) ----
    Expect("W then S inside slot 1: S wins (AAB)", Run(chr, { { 0.05f, 1, 0 }, { 0.10f, 1, 0 }, { 0.12f, 2, 0 } }, 3.0f), "A AAB");

    // ---- A+B chord counts as Strong in a string ----
    Expect("chord (C) in slot 2 = Strong", Run(chr, { { 0.05f, 1, 0 }, { 0.10f, 3, 0 } }, 3.0f), "A AAB");

    // ---- repeat rule ----
    // custom: every Weak slot = A (slot 1 W stays A)
    {
        // slot rows: index 4 + 2*slot (+1 Strong). Cycle slot 2..4 Weak to A.
        for (int s = 1; s < 4; ++s)
        {
            int idx = 4 + s * 2;
            for (int k = 0; k < 20; ++k)
            {
                char b[128];
                CCA::FormatItem(idx, b, sizeof(b));
                if (std::strstr(b, "  A  "))
                    break;
                CCA::AdjustItem(idx, 1, 1);
            }
        }
        Expect("repeat limit 2: A A then 3rd A refused", Run(chr, Seq("WWWW", 0.15f), 4.0f), "A A");
    }
    CCA::ResetAll();

    // ---- crystal locks (retail policy) ----
    CGameData::s_rec.m_secret = { 0, 0, 0, 0 };
    Expect("locked AAC (no attack crystal): string ends", Run(chr, Seq("WWS", 0.18f), 4.0f), "A AA");
    CCA::AdjustItem(4 + 2 * 6, 1, 1);   // ITEM_RULE_CRYSTAL -> sandbox
    Expect("sandbox: AAC plays without the crystal", Run(chr, Seq("WWS", 0.18f), 4.0f), "A AA AAC");
    CCA::ResetAll();
    CGameData::s_rec.m_secret = { 3, 3, 3, 3 };

    // ---- interruption: a hit / dash ends the string ----
    {
        chr = CPlayerCharacter();
        Frame(chr, 1, true, false);                     // A
        for (int i = 0; i < 5; ++i) Frame(chr, 0, true, false);
        Frame(chr, 1, true, false);                     // latch W
        chr.m_status = PLAYERTYPES::STATUS_KNOCK_FRONT; // hit
        chr.m_motion = "YFront"; chr.m_fMotionTime = 0.0f;
        for (int i = 0; i < 30; ++i) Frame(chr, 0, true, false);
        ExpectTrue("hit during A: no AA afterwards", Join(chr.m_log) == "A");
        char l1[128], l2[128];
        CCA::GetHudText(0, l1, l2, sizeof(l1));
        ExpectTrue("router result says interrupted by a hit", std::strstr(l2, "interrupted by a hit") != nullptr);
    }

    // ---- AI companions keep retail; every human playable character routes ----
    Expect("AI-driven Leonardo: not routed", Run(chr, Seq("WWS", 0.18f), 4.0f, false), "A");
    {
        const char* names[PLAYERID::ID_MAX] = { "Leonardo", "Raphael", "Michelangelo", "Donatello", "Slashuur", "Casey", "Karai", "Splinter" };
        for (int id = PLAYERID::ID_START; id < PLAYERID::ID_MAX; ++id)
        {
            chr = CPlayerCharacter();
            chr.m_id = static_cast<PLAYERID::VALUE>(id);
            char testName[96];
            std::snprintf(testName, sizeof(testName), "%s: W-W-S uses own A, AA, AAC", names[id]);
            // Buffer W during A, then press S after this character's own A
            // connect point. Michelangelo's A stays active much longer than
            // Leonardo's, so one universal cadence would test the retail
            // Weak-to-Strong chord override rather than per-character routing.
            const CCA::MOVEINFO& opener = CCA::GetMoveInfoForCharacter(id, CCA::MOVE_A);
            float connect = opener.m_fChainTime;
            if (connect < opener.m_fLastHitEnd)
                connect = opener.m_fLastHitEnd;
            Expect(testName, Run(chr, { { 0.05f, 1, 0 }, { 0.08f, 1, 0 }, { connect + 0.08f, 2, 0 } }, 5.0f), "A AA AAC");
        }

        CPlayerCharacter human, companion;
        companion.m_id = PLAYERID::ID_RAP;
        companion.m_no = human.m_no; // companions can share the owner's slot
        CCA::OnManipulatorInput(human, true, 0);
        CCA::OnManipulatorInput(companion, false, 0);
        ExpectTrue("AI companion cannot steal the human router slot", CCA::OwnsChain(human) && !CCA::OwnsChain(companion));
        chr = CPlayerCharacter();
    }

    // ---- independent per-character boards ----
    {
        CCA::SetEditorCharacter(PLAYERID::ID_RAP);
        CCA::ResetAll();
        const int slot2Strong = 4 + 2 + 1;
        for (int k = 0; k < 20; ++k)
        {
            char b[160];
            CCA::FormatItem(slot2Strong, b, sizeof(b));
            if (std::strstr(b, "  AAC  ")) break;
            CCA::AdjustItem(slot2Strong, 1, 1);
        }
        char reason[64];
        ExpectTrue("Raphael board can be edited independently",
                   CCA::PreviewRoute(1, CCA::BUTTON_STRONG, CCA::MOVE_A, 1, reason, sizeof(reason), CCA::BUTTON_WEAK, PLAYERID::ID_RAP) == CCA::MOVE_AAC);
        ExpectTrue("Leonardo board is unchanged by Raphael edits",
                   CCA::PreviewRoute(1, CCA::BUTTON_STRONG, CCA::MOVE_A, 1, reason, sizeof(reason), CCA::BUTTON_WEAK, PLAYERID::ID_LEO) == CCA::MOVE_AAB);
        char item[128];
        CCA::FormatItem(1, item, sizeof(item));
        ExpectTrue("editor shows the selected character", std::strstr(item, "Raphael") != nullptr);
        CCA::SetEditorCharacter(PLAYERID::ID_LEO);
    }

    // ---- custom opener (slot 1 Weak = AAB) ----
    {
        int idx = 4;   // slot 1 Weak
        for (int k = 0; k < 20; ++k)
        {
            char b[128];
            CCA::FormatItem(idx, b, sizeof(b));
            if (std::strstr(b, "  AAB  "))
                break;
            CCA::AdjustItem(idx, 1, 1);
        }
        Expect("custom opener: W = AAB from idle", Run(chr, Seq("WW", 0.3f), 3.0f), "AAB AA");
        CCA::ResetAll();
    }

    // ---- PreviewRoute (validator) ----
    {
        char r[64];
        ExpectTrue("validator: slot 7 is past the string",
                   CCA::PreviewRoute(6, CCA::BUTTON_WEAK, CCA::MOVE_A, 1, r, sizeof(r)) == CCA::MOVE_NONE);
        ExpectTrue("validator: slot 2 Strong = AAB",
                   CCA::PreviewRoute(1, CCA::BUTTON_STRONG, CCA::MOVE_A, 1, r, sizeof(r)) == CCA::MOVE_AAB);
        ExpectTrue("validator: charge never follows",
                   !CCA::GetMoveInfo(CCA::MOVE_CHARGE).m_bFollowUp);
        // The custom router clamps authored chain points to the last active
        // hit because several non-Leonardo retail chains overlap by design.
        bool bSafe = true;
        for (int character = PLAYERID::ID_START; character < PLAYERID::ID_MAX; ++character)
        {
            for (int m = CCA::MOVE_A; m < CCA::MOVE_CHARGE; ++m)
            {
                const CCA::MOVEINFO& i = CCA::GetMoveInfoForCharacter(character, (CCA::MOVE)m);
                float c = i.m_fChainTime;
                if (c > 0.0f)
                {
                    if (c < i.m_fLastHitEnd) c = i.m_fLastHitEnd;
                }
                else
                {
                    c = i.m_fLastHitEnd + (1.0f / 60.0f);
                    if (i.m_fDuration * 0.9f > c) c = i.m_fDuration * 0.9f;
                    if (c > i.m_fDuration - (1.0f / 60.0f)) c = i.m_fDuration - (1.0f / 60.0f);
                }
                if ((c + 1e-4f < i.m_fLastHitEnd) || (c >= i.m_fDuration))
                    bSafe = false, std::printf("   unsafe connect: character %d %s\n", character, i.m_pszMotion);
            }
        }
        ExpectTrue("all 8 characters: connect points are after the last hit and before motion end", bSafe);
    }

    // ---- turning it off mid-string returns to retail at once ----
    {
        chr = CPlayerCharacter();
        Frame(chr, 1, true, false);
        for (int i = 0; i < 3; ++i) Frame(chr, 0, true, false);
        Frame(chr, 1, true, false);
        CCA::SetEnabled(false);
        for (int i = 0; i < 60; ++i) Frame(chr, 0, true, false);
        ExpectTrue("F5 OFF mid-string: router stops (retail tree takes over)", Join(chr.m_log) == "A" && !CCA::OwnsChain(chr));
    }

    // ---- v0.2.0: Combo Board editing with the pad (no ImGui needed) ----
    {
        CCA::ResetAll();
        CCA::SetEnabled(true);
        // cursor starts at slot 1 Weak; go right to slot 2, down to Strong, pick
        CCA::BoardInput(CCA::BOARDINPUT_RIGHT);
        CCA::BoardInput(CCA::BOARDINPUT_DOWN);
        CCA::BoardInput(CCA::BOARDINPUT_ACCEPT);                // palette opens on the current move (AAB)
        ExpectTrue("board: palette open -> B goes back, not close", CCA::BoardWantsBack());
        CCA::BoardInput(CCA::BOARDINPUT_RIGHT);                 // next move in the list
        CCA::BoardInput(CCA::BOARDINPUT_ACCEPT);                // assign, back to the board, cursor to slot 3
        ExpectTrue("board: back on the board after picking", !CCA::BoardWantsBack());
        char r[64];
        CCA::MOVE m = CCA::PreviewRoute(1, CCA::BUTTON_STRONG, CCA::MOVE_A, 1, r, sizeof(r));
        ExpectTrue("board: slot 2 Strong changed from AAB to the next move (AAC)", m == CCA::MOVE_AAC);
        // X on slot 3 Strong clears it -> the string ends there
        CCA::BoardInput(CCA::BOARDINPUT_CLEAR);
        ExpectTrue("board: X clears slot 3 Strong",
                   CCA::PreviewRoute(2, CCA::BUTTON_STRONG, CCA::MOVE_AAC, 1, r, sizeof(r)) == CCA::MOVE_NONE);
        Expect("board edit plays: W-S-S = A, AAC, end", Run(chr, { { 0.05f, 1, 0 }, { 0.2f, 2, 0 }, { 0.8f, 2, 0 } }, 4.0f), "A AAC");
        // Y toggles custom combos
        CCA::BoardInput(CCA::BOARDINPUT_TOGGLE);
        ExpectTrue("board: Y switches custom combos off", !CCA::IsEnabled());
        CCA::BoardInput(CCA::BOARDINPUT_TOGGLE);
        // the add-slot column: cursor is on slot 3; two steps right = the '+' column
        for (int i = 0; i < 2; ++i) CCA::BoardInput(CCA::BOARDINPUT_RIGHT);
        CCA::BoardInput(CCA::BOARDINPUT_ACCEPT);
        CCA::HUDSTATE hud;
        CCA::GetHudState(0, hud);
        ExpectTrue("board: A on '+' adds a slot (5 slots)", hud.m_nLength == 5);
    }

    // ---- builds and the settings file ----
    {
        // chips row: down from the Strong row -> chips; chip 3 = Save build 1
        CCA::BoardInput(CCA::BOARDINPUT_DOWN);
        CCA::BoardInput(CCA::BOARDINPUT_RIGHT);
        CCA::BoardInput(CCA::BOARDINPUT_RIGHT);
        CCA::BoardInput(CCA::BOARDINPUT_RIGHT);
        CCA::BoardInput(CCA::BOARDINPUT_ACCEPT);
        FILE* fp = std::fopen("TMNT2_combos.ini", "rb");
        char buf[4096] = "";
        size_t n = fp ? std::fread(buf, 1, sizeof(buf) - 1, fp) : 0;
        buf[n] = 0;
        if (fp) std::fclose(fp);
        ExpectTrue("settings file writes all character profiles and Leonardo build1",
                   std::strstr(buf, "profile_leo=5;A,CHARGE;AA,AAC;AABB,NONE;AABBB,AABC;NONE,NONE;NONE,NONE") &&
                   std::strstr(buf, "build1_leo=5;A,CHARGE;AA,AAC") &&
                   std::strstr(buf, "profile_rap=") && std::strstr(buf, "profile_mic=") &&
                   std::strstr(buf, "profile_don=") && std::strstr(buf, "profile_sla=") &&
                   std::strstr(buf, "profile_cas=") && std::strstr(buf, "profile_kar=") && std::strstr(buf, "profile_spl="));
        CCA::ResetAll();
        char item[160];
        CCA::FormatItem(2, item, sizeof(item));
        ExpectTrue("reset -> Showcase preset", std::strstr(item, "Showcase") != nullptr);
        CCA::AdjustItem(2, 1, 1);    // preset: Classic
        CCA::AdjustItem(2, 1, 1);    // preset: Build 1 (saved), Build 2/3 empty are skipped
        CCA::FormatItem(2, item, sizeof(item));
        ExpectTrue("preset cycle reaches the saved Build 1", std::strstr(item, "Build 1") != nullptr);
        Expect("Build 1 plays its own string: W-S = A, AAC", Run(chr, { { 0.05f, 1, 0 }, { 0.2f, 2, 0 } }, 3.0f), "A AAC");
        CCA::AdjustItem(2, 1, 1);
        CCA::FormatItem(2, item, sizeof(item));
        ExpectTrue("... and wraps to Showcase (empty builds skipped)", std::strstr(item, "Showcase") != nullptr);
        CCA::ResetAll();
    }

    // ---- HUD state and names ----
    {
        Run(chr, Seq("WWS", 0.18f), 4.0f);
        CCA::HUDSTATE hud;
        int32 nIdReads = chr.m_nGetIDCalls;
        bool bShown = CCA::GetHudState(0, hud);
        ExpectTrue("HUD: stage-transition-safe (does not dereference retained player)",
                   chr.m_nGetIDCalls == nIdReads);
        ExpectTrue("HUD: string W-W-S recorded (3 moves, ended)", bShown && hud.m_nHistory == 3 && !hud.m_bActive &&
                   hud.m_aMove[2] == CCA::MOVE_AAC && hud.m_aButton[2] == CCA::BUTTON_STRONG);
        CGameProperty::s_fTime += 5.0f;
        bShown = CCA::GetHudState(0, hud);
        ExpectTrue("HUD (fade mode): hidden 5 s after the string", !bShown);
        ExpectTrue("names: AAB Triple, AAC Blow, AABB Quadruple, AABC Stun, AABBB Aerial, AABBC Charge",
                   !std::strcmp(CCA::GetMoveRole(CCA::MOVE_AAB), "Triple") && !std::strcmp(CCA::GetMoveRole(CCA::MOVE_AAC), "Blow") &&
                   !std::strcmp(CCA::GetMoveRole(CCA::MOVE_AABB), "Quadruple") && !std::strcmp(CCA::GetMoveRole(CCA::MOVE_AABC), "Stun") &&
                   !std::strcmp(CCA::GetMoveRole(CCA::MOVE_AABBB), "Aerial") && !std::strcmp(CCA::GetMoveRole(CCA::MOVE_AABBC), "Charge"));
    }

    // ---- v0.3.0: cut links (your example: cut Blow > Stun, keep the other link into Stun) ----
    {
        CCA::ResetAll();
        CCA::SetEnabled(true);
        CGameData::s_rec.m_secret = { 3, 3, 3, 3 };
        // Showcase: slot 3 W = Quadruple (AABB), slot 3 S = Blow (AAC), slot 4 S = Stun (AABC)
        Expect("before: W-S-S-S = A, AAB, AAC, AABC", Run(chr, { { 0.05f, 1, 0 }, { 0.2f, 2, 0 }, { 0.5f, 2, 0 }, { 1.2f, 2, 0 } }, 5.0f), "A AAB AAC AABC");
        CCA::SetLinkCut(2, CCA::BUTTON_STRONG, CCA::BUTTON_STRONG, true);       // slot 3 S -> slot 4 S
        Expect("cut Blow > Stun: W-S-S-S stops after Blow", Run(chr, { { 0.05f, 1, 0 }, { 0.2f, 2, 0 }, { 0.5f, 2, 0 }, { 1.2f, 2, 0 } }, 5.0f), "A AAB AAC");
        char l1[128], l2[128];
        CCA::GetHudText(0, l1, l2, sizeof(l1));
        ExpectTrue("router says: link cut: Blow > Stun", std::strstr(l2, "link cut: Blow > Stun") != nullptr);
        Expect("other link into Stun intact: W-S-W-S = A, AAB, AABB, AABC", Run(chr, { { 0.05f, 1, 0 }, { 0.2f, 2, 0 }, { 0.5f, 1, 0 }, { 0.9f, 2, 0 } }, 5.0f), "A AAB AABB AABC");
        Expect("Blow > slot 4 Weak still works: W-S-S-W = A, AAB, AAC, AABBB", Run(chr, { { 0.05f, 1, 0 }, { 0.2f, 2, 0 }, { 0.5f, 2, 0 }, { 1.2f, 1, 0 } }, 5.0f), "A AAB AAC AABBB");

        FILE* fp = std::fopen("TMNT2_combos.ini", "rb");
        char buf[1024] = "";
        size_t n = fp ? std::fread(buf, 1, sizeof(buf) - 1, fp) : 0;
        buf[n] = 0;
        if (fp) std::fclose(fp);
        ExpectTrue("cut saved in the profile line (|0,0,8,...)", std::strstr(buf, "|0,0,8,0,0,0") != nullptr);

        // pad: Reset puts the cursor on slot 1 W; right, right, down = slot 3 S;
        // Y = link mode (starts on the link to the same row: slot 4 S); A toggles
        CCA::ResetAll();
        CCA::SetLinkCut(2, CCA::BUTTON_STRONG, CCA::BUTTON_STRONG, true);
        CCA::BoardInput(CCA::BOARDINPUT_RIGHT);
        CCA::BoardInput(CCA::BOARDINPUT_RIGHT);
        CCA::BoardInput(CCA::BOARDINPUT_DOWN);
        CCA::BoardInput(CCA::BOARDINPUT_LINKS);
        ExpectTrue("pad: Y opens link mode (B goes back)", CCA::BoardWantsBack());
        CCA::BoardInput(CCA::BOARDINPUT_ACCEPT);
        ExpectTrue("pad: A restores the cut link Blow > Stun", !CCA::IsLinkCut(2, CCA::BUTTON_STRONG, CCA::BUTTON_STRONG));
        CCA::BoardInput(CCA::BOARDINPUT_UP);
        CCA::BoardInput(CCA::BOARDINPUT_ACCEPT);
        ExpectTrue("pad: up + A cuts Blow > slot 4 W instead", CCA::IsLinkCut(2, CCA::BUTTON_STRONG, CCA::BUTTON_WEAK));
        CCA::BoardInput(CCA::BOARDINPUT_ACCEPT);
        CCA::BoardInput(CCA::BOARDINPUT_BACK);
        ExpectTrue("pad: B leaves link mode", !CCA::BoardWantsBack());
        CCA::SetLinkCut(2, CCA::BUTTON_STRONG, CCA::BUTTON_STRONG, false);
        ExpectTrue("restore: link back", !CCA::IsLinkCut(2, CCA::BUTTON_STRONG, CCA::BUTTON_STRONG));
        Expect("restored: W-S-S-S = A, AAB, AAC, AABC again", Run(chr, { { 0.05f, 1, 0 }, { 0.2f, 2, 0 }, { 0.5f, 2, 0 }, { 1.2f, 2, 0 } }, 5.0f), "A AAB AAC AABC");
        CCA::ResetAll();
    }

    // ---- the router log records each decision ----
    {
        bool bRoute = false, bRefused = false, bOpen = false;
        for (auto& l : CPCDebugLogFile::s_lines)
        {
            bRoute |= (l.find("ROUTE") != std::string::npos) && (l.find("slot 2 W: AA (from A at 0.23") != std::string::npos);
            bRefused |= (l.find("REFUSED") != std::string::npos) && (l.find("locked") != std::string::npos);
            bOpen |= (l.find("OPEN") != std::string::npos);
        }
        ExpectTrue("router log: OPEN / ROUTE (A at 0.23x -> AA) / REFUSED (locked) lines", bRoute && bRefused && bOpen);
        if (getenv("CCA_VERBOSE"))
            for (auto& l : CPCDebugLogFile::s_lines) std::printf("   log| %s\n", l.c_str());
    }

    std::printf("\n%d passed, %d failed\n", s_nPass, s_nFail);
    return s_nFail ? 1 : 0;
}
