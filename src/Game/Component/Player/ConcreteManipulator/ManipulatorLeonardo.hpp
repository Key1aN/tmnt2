#pragma once

#include "Game/Component/Player/Manipulator.hpp"


class CLeonardoManipulator : public CManipulator
{
public:
    CLeonardoManipulator(CPlayerCharacter* pPlayerChr, int32 nControllerNo);
    virtual ~CLeonardoManipulator(void);
    virtual void OnInputAnalyzed(void) override;
    virtual void BranchForStatus(PLAYERTYPES::STATUS status) override;
    virtual void RunGrounding(void) override;
    virtual bool RunAerialCommon(void) override;
    virtual void RunGuardReady(void) override;
    virtual void RunGuard(void) override;

private:
    bool IsUltimateShredder(void) const;
    void RememberGuardDirection(void);
    bool RunBossMoveChord(void);
    bool StartBossMove(int32 status);

private:
    bool m_bGuardDirection;
    float m_fGuardDirection;
};
