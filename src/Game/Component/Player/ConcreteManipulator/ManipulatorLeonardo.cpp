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
    return (result == requested);
};


// Ultimate Shredder boss controls:
// Guard + basic = B charge rush, Guard + Shuriken = C electric orbs,
// Guard + Jump = F leap. Guard + heavy deliberately stays on the retail
// player grab/throw path, which uses the boss's native Nage1/Nage2 motions.
bool CLeonardoManipulator::RunBossMoveChord(void)
{
    if (!IsUltimateShredder() || (m_input.m_guard != GUARD_ON))
        return false;

    if (m_input.m_attack == ATTACK_A)
        return StartBossMove(PlayableUltimateShredder::STATUS_BOSS_CHARGE);

    if (m_input.m_knife == KNIFE_ON)
        return StartBossMove(PlayableUltimateShredder::STATUS_BOSS_ELECTRIC);

    if (m_input.m_jump == JUMP_ON)
        return StartBossMove(PlayableUltimateShredder::STATUS_BOSS_JUMP);

    // Guard + heavy is m_lift and must continue through RunGuardCommon().
    return false;
};
