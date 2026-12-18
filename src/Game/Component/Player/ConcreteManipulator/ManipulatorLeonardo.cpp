#include "ManipulatorLeonardo.hpp"

#include "Game/Component/Player/ConcretePlayerCharacter/Leonardo.hpp"

#if defined(TARGET_PC)
#include "System/PC/PCCrashReporter.hpp"
#endif /* defined(TARGET_PC) */


CLeonardoManipulator::CLeonardoManipulator(CPlayerCharacter* pPlayerChr, int32 nControllerNo)
: CManipulator("leo_mp", pPlayerChr, nControllerNo)
{
    ;
};


CLeonardoManipulator::~CLeonardoManipulator(void)
{
    ;
};


void CLeonardoManipulator::BranchForStatus(PLAYERTYPES::STATUS status)
{
    if (IsUltimateShredder())
    {
        static_cast<CLeonardo*>(m_pPlayerChr)->SetChargeSteering(
            (m_input.m_move != MOVE_IDLE), m_input.m_fDirection);
    };

    CManipulator::BranchForStatus(status);
};


void CLeonardoManipulator::RunGrounding(void)
{
    if (!RunBossMoveChord())
        CManipulator::RunGrounding();
};


void CLeonardoManipulator::RunGuardReady(void)
{
    if (!RunBossMoveChord())
        CManipulator::RunGuardReady();
};


void CLeonardoManipulator::RunGuard(void)
{
    if (!RunBossMoveChord())
        CManipulator::RunGuard();
};


bool CLeonardoManipulator::IsUltimateShredder(void) const
{
    return ((m_pPlayerChr->GetID() == PLAYERID::ID_LEO) &&
            static_cast<const CLeonardo*>(m_pPlayerChr)->IsShredderVariant());
};


bool CLeonardoManipulator::StartBossMove(int32 status)
{
    if (m_input.m_move != MOVE_IDLE)
        m_pPlayerChr->SetDirection(m_input.m_fDirection);

    PLAYERTYPES::STATUS requested = static_cast<PLAYERTYPES::STATUS>(status);
    PLAYERTYPES::STATUS result = m_pPlayerChr->ChangeStatus(requested);
#if defined(TARGET_PC)
    CPCCrashReporter::Breadcrumb("PLAYABLE_ULTIMATE_SHREDDER guard_move status=%d result=%d", status, static_cast<int32>(result));
#endif /* defined(TARGET_PC) */
    if ((requested == PLAYERTYPES::STATUS_LIFT) &&
        (result == PLAYERTYPES::STATUS_LIFT_CHALLENGE))
    {
        return true;
    };

    return (result == requested);
};


// Ultimate Shredder boss controls:
// Guard + basic = B charge rush, Guard + Shuriken = C electric orbs,
// Guard + Dash = F leap, and Guard + heavy = the native Nage throw path.
// Guard + Jump is deliberately left to the universal guard break.
bool CLeonardoManipulator::RunBossMoveChord(void)
{
    if (!IsUltimateShredder() || (m_input.m_guard != GUARD_ON))
        return false;

    // Test lift first because Guard + heavy also reports ATTACK_B.
    if (m_input.m_lift == LIFT_ON)
    {
        if (!static_cast<CLeonardo*>(m_pPlayerChr)->IsNageReady())
            return true;
        return StartBossMove(PLAYERTYPES::STATUS_LIFT);
    };

    if (m_input.m_attack == ATTACK_A)
        return StartBossMove(PlayableUltimateShredder::STATUS_BOSS_CHARGE);

    if (m_input.m_knife == KNIFE_ON)
        return StartBossMove(PlayableUltimateShredder::STATUS_BOSS_ELECTRIC);

    if (m_input.m_dash == DASH_ON)
        return StartBossMove(PlayableUltimateShredder::STATUS_BOSS_JUMP);

    return false;
};
