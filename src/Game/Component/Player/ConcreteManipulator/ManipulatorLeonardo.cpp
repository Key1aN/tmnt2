#include "ManipulatorLeonardo.hpp"

#include "Game/Component/Player/ConcretePlayerCharacter/Leonardo.hpp"

#if defined(TARGET_PC)
#include "System/PC/PCCrashReporter.hpp"
#endif /* defined(TARGET_PC) */


CLeonardoManipulator::CLeonardoManipulator(CPlayerCharacter* pPlayerChr, int32 nControllerNo)
: CManipulator("leo_mp", pPlayerChr, nControllerNo)
, m_bGuardDirection(false)
, m_fGuardDirection(0.0f)
{
    ;
};


CLeonardoManipulator::~CLeonardoManipulator(void)
{
    ;
};


void CLeonardoManipulator::OnInputAnalyzed(void)
{
    if (!IsUltimateShredder())
        return;

    if (m_input.m_guard == GUARD_ON)
        RememberGuardDirection();
    else
        m_bGuardDirection = false;
};


void CLeonardoManipulator::BranchForStatus(PLAYERTYPES::STATUS status)
{
    if (IsUltimateShredder() &&
        (status == static_cast<PLAYERTYPES::STATUS>(PlayableUltimateShredder::STATUS_BOSS_CHARGE)))
    {
        if (m_input.m_move != MOVE_IDLE)
            static_cast<CLeonardo*>(m_pPlayerChr)->SetChargeRushDirection(m_input.m_fDirection);
        return;
    };

    CManipulator::BranchForStatus(status);
};


void CLeonardoManipulator::RunGrounding(void)
{
    if (RunBossMoveChord())
        return;

    // Triangle is the native C Lightning Blobs attack. It bypasses the retail
    // shuriken state entirely, so it costs no shuriken and cannot throw one.
    if (IsUltimateShredder() && (m_input.m_knife == KNIFE_ON))
    {
        StartBossMove(PlayableUltimateShredder::STATUS_BOSS_ELECTRIC);
        return;
    };

    CManipulator::RunGrounding();
};


bool CLeonardoManipulator::RunAerialCommon(void)
{
    KNIFE knife = m_input.m_knife;
    if (IsUltimateShredder())
        m_input.m_knife = KNIFE_OFF;
    const bool result = CManipulator::RunAerialCommon();
    m_input.m_knife = knife;
    return result;
};


void CLeonardoManipulator::RunGuardReady(void)
{
    RememberGuardDirection();
    if (!RunBossMoveChord())
        CManipulator::RunGuardReady();
};


void CLeonardoManipulator::RunGuard(void)
{
    RememberGuardDirection();
    if (!RunBossMoveChord())
        CManipulator::RunGuard();
};


bool CLeonardoManipulator::IsUltimateShredder(void) const
{
    return ((m_pPlayerChr->GetID() == PLAYERID::ID_LEO) &&
            static_cast<const CLeonardo*>(m_pPlayerChr)->IsShredderVariant());
};


void CLeonardoManipulator::RememberGuardDirection(void)
{
    if (IsUltimateShredder() &&
        (m_input.m_guard == GUARD_ON) &&
        (m_input.m_move != MOVE_IDLE))
    {
        m_bGuardDirection = true;
        m_fGuardDirection = m_input.m_fDirection;
    };
};


bool CLeonardoManipulator::StartBossMove(int32 status)
{
    bool bDirection = (m_input.m_move != MOVE_IDLE);
    float fDirection = m_input.m_fDirection;
    if ((status == PlayableUltimateShredder::STATUS_BOSS_CHARGE) &&
        m_bGuardDirection)
    {
        // Guard can suppress movement on the exact button-trigger frame. Use
        // the last live stick direction captured while guard was held so B1
        // starts where the player aimed instead of reusing Shredder's facing.
        bDirection = true;
        fDirection = m_fGuardDirection;
    };

    if ((status == PlayableUltimateShredder::STATUS_BOSS_CHARGE) && !bDirection)
        static_cast<CLeonardo*>(m_pPlayerChr)->ClearChargeRushDirection();

    if (bDirection)
    {
        m_pPlayerChr->SetDirection(fDirection);
        if (status == PlayableUltimateShredder::STATUS_BOSS_CHARGE)
            static_cast<CLeonardo*>(m_pPlayerChr)->SetChargeRushDirection(fDirection);
    };

    PLAYERTYPES::STATUS requested = static_cast<PLAYERTYPES::STATUS>(status);
    PLAYERTYPES::STATUS result = m_pPlayerChr->ChangeStatus(requested);
#if defined(TARGET_PC)
    CPCCrashReporter::Breadcrumb("PLAYABLE_ULTIMATE_SHREDDER guard_move status=%d result=%d", status, static_cast<int32>(result));
#endif /* defined(TARGET_PC) */
    return (result == requested);
};


// Ultimate Shredder boss controls:
// Guard + basic = B charge rush. Guard + heavy is intentionally unassigned.
// Guard + Triangle remains unassigned; unguarded Triangle is C Lightning Blobs.
// Guard + Jump remains the universal guard break and F is airborne Basic.
bool CLeonardoManipulator::RunBossMoveChord(void)
{
    if (!IsUltimateShredder())
        return false;

    if (m_input.m_guard != GUARD_ON)
    {
        m_bGuardDirection = false;
        return false;
    };

    RememberGuardDirection();

    // Nage is intentionally unavailable. Consume Guard + heavy before its
    // overlapping ATTACK_B input can start E Thunder or the retail lift path.
    if (m_input.m_lift == LIFT_ON)
        return true;

    if (m_input.m_attack == ATTACK_A)
        return StartBossMove(PlayableUltimateShredder::STATUS_BOSS_CHARGE);

    if (m_input.m_knife == KNIFE_ON)
        return true;

    return false;
};
