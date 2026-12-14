#pragma once
// Simulated player character: statuses enter like the retail attack statuses
// (OnAttach plays the status' motion; CAttackB keeps the current motion), the
// motion ends -> IDLE (CAttackCommon::OnRun).
#include "Game/Component/Player/PlayerTypes.hpp"
#include "Game/Component/Player/PlayerID.hpp"
#include "Game/Component/Module/AccumulateModule.hpp"
#include <string>
#include <vector>
class CPlayerCharacter
{
public:
    PLAYERTYPES::STATUS m_status = PLAYERTYPES::STATUS_IDLE;
    std::string m_motion = "Idle";
    float m_fMotionTime = 0.0f, m_fStatusTime = 0.0f, m_fMotionSpeed = 1.0f;
    PLAYERID::VALUE m_id = PLAYERID::ID_LEO;
    mutable int32 m_nGetIDCalls = 0;
    int32 m_no = 0;
    std::vector<std::string> m_log;    // motions started
    CAccumulateModule m_accum;

    float Duration(const std::string& m) const;
    static const char* MotionOf(PLAYERTYPES::STATUS s);

    PLAYERTYPES::STATUS GetStatus(void) const { return m_status; }
    PLAYERID::VALUE GetID(void) const { ++m_nGetIDCalls; return m_id; }
    GAMETYPES::COSTUME GetCostume(void) const { return GAMETYPES::COSTUME_NONE; }
    int32 GetPlayerNo(void) const { return m_no; }
    float GetMotionTime(void) const { return m_fMotionTime; }
    float GetStatusDuration(void) const { return m_fStatusTime; }
    bool IsMotionEnd(void) const { return m_fMotionTime >= Duration(m_motion); }
    IModule* GetModule(MODULETYPE::VALUE) const { return const_cast<CAccumulateModule*>(&m_accum); }
    void ChangeMotion(const char* psz, bool bForce = false)
    {
        if (bForce || (m_motion != psz)) { m_motion = psz; m_fMotionTime = 0.0f; m_log.push_back(psz); }
    }
    void Enter(PLAYERTYPES::STATUS s)
    {
        m_status = s; m_fStatusTime = 0.0f; m_fMotionSpeed = 1.0f;
        if (s == PLAYERTYPES::STATUS_ATTACK_B_CHARGE) { ChangeMotion("B"); m_fMotionSpeed = 0.05f; }
        else if (s != PLAYERTYPES::STATUS_ATTACK_B) { const char* m = MotionOf(s); if (m) ChangeMotion(m); }
    }
    void ForceChangeStatus(PLAYERTYPES::STATUS s) { Enter(s); }
    void Step(float dt)
    {
        m_fStatusTime += dt; m_fMotionTime += dt * m_fMotionSpeed;
        bool bAttack = (m_status >= PLAYERTYPES::STATUS_ATTACK_A) && (m_status <= PLAYERTYPES::STATUS_ATTACK_RUN) && (m_status != PLAYERTYPES::STATUS_ATTACK_B_CHARGE);
        if (bAttack && IsMotionEnd()) { m_status = PLAYERTYPES::STATUS_IDLE; m_motion = "Idle"; m_fMotionTime = 0.0f; m_fStatusTime = 0.0f; }
    }
};
