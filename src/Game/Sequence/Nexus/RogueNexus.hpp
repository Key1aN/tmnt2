#pragma once

#include "Game/Component/GameMain/StageID.hpp"


class CRogueNexus
{
public:
    enum MODIFIER
    {
        MODIFIER_STEADY = 0,
        MODIFIER_SECOND_WIND,
        MODIFIER_ARSENAL,
        MODIFIER_HIGH_STAKES,

        MODIFIER_NUM,
    };

    static void BeginRun(void);
    static void EndRun(void);
    static bool IsActive(void);
    static STAGEID::VALUE GetStage(int32 round);
    static MODIFIER GetModifier(int32 round);
    static float GetRecoveryRatio(int32 round);
    static int32 GetShurikenBonus(int32 round);
    static const wchar* GetModifierName(int32 round);

private:
    static bool IsStageUsed(STAGEID::VALUE stage);
    static STAGEID::VALUE PickUnique(const STAGEID::VALUE* stages, int32 count);
    static void GenerateRoute(void);

private:
    static bool m_bActive;
    static STAGEID::VALUE m_aRoute[10];
    static MODIFIER m_aModifier[10];
};
