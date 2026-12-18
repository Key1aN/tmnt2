#include "RogueNexus.hpp"


bool CRogueNexus::m_bActive = false;
STAGEID::VALUE CRogueNexus::m_aRoute[10] = {};
CRogueNexus::MODIFIER CRogueNexus::m_aModifier[10] = {};


void CRogueNexus::BeginRun(void)
{
    m_bActive = true;
    GenerateRoute();
};


void CRogueNexus::EndRun(void)
{
    m_bActive = false;
};


bool CRogueNexus::IsActive(void)
{
    return m_bActive;
};


STAGEID::VALUE CRogueNexus::GetStage(int32 round)
{
    ASSERT(round >= 0);
    ASSERT(round < COUNT_OF(m_aRoute));

    if ((round < 0) || (round >= COUNT_OF(m_aRoute)))
        return STAGEID::ID_ST60X_D01;

    return m_aRoute[round];
};


CRogueNexus::MODIFIER CRogueNexus::GetModifier(int32 round)
{
    ASSERT(round >= 0);
    ASSERT(round < COUNT_OF(m_aModifier));

    if ((round < 0) || (round >= COUNT_OF(m_aModifier)))
        return MODIFIER_STEADY;

    return m_aModifier[round];
};


float CRogueNexus::GetRecoveryRatio(int32 round)
{
    switch (GetModifier(round))
    {
    case MODIFIER_STEADY:
        return 0.10f;

    case MODIFIER_SECOND_WIND:
        return 0.25f;

    case MODIFIER_ARSENAL:
        return 0.05f;

    case MODIFIER_HIGH_STAKES:
        return 0.0f;

    default:
        ASSERT(false);
        return 0.10f;
    };
};


int32 CRogueNexus::GetShurikenBonus(int32 round)
{
    switch (GetModifier(round))
    {
    case MODIFIER_STEADY:
        return 2;

    case MODIFIER_SECOND_WIND:
        return 0;

    case MODIFIER_ARSENAL:
        return 8;

    case MODIFIER_HIGH_STAKES:
        return 0;

    default:
        ASSERT(false);
        return 0;
    };
};


const wchar* CRogueNexus::GetModifierName(int32 round)
{
    switch (GetModifier(round))
    {
    case MODIFIER_STEADY:
        return UTEXT("STEADY: 10% HEAL + 2 SHURIKEN");

    case MODIFIER_SECOND_WIND:
        return UTEXT("SECOND WIND: 25% HEAL");

    case MODIFIER_ARSENAL:
        return UTEXT("ARSENAL: +8 SHURIKEN, 5% HEAL");

    case MODIFIER_HIGH_STAKES:
        return UTEXT("HIGH STAKES: NO HEAL, RICH LOOT");

    default:
        ASSERT(false);
        return UTEXT("ROGUE NEXUS");
    };
};


bool CRogueNexus::IsStageUsed(STAGEID::VALUE stage)
{
    for (int32 i = 0; i < COUNT_OF(m_aRoute); ++i)
    {
        if (m_aRoute[i] == stage)
            return true;
    };

    return false;
};


STAGEID::VALUE CRogueNexus::PickUnique(const STAGEID::VALUE* stages, int32 count)
{
    ASSERT(stages);
    ASSERT(count > 0);

    for (int32 attempt = 0; attempt < 64; ++attempt)
    {
        STAGEID::VALUE stage = stages[Math::RandRange(0, count)];
        if (!IsStageUsed(stage))
            return stage;
    };

    for (int32 i = 0; i < count; ++i)
    {
        if (!IsStageUsed(stages[i]))
            return stages[i];
    };

    ASSERT(false);
    return stages[0];
};


void CRogueNexus::GenerateRoute(void)
{
    static const STAGEID::VALUE s_aOpening[] =
    {
        STAGEID::ID_ST60X_A01, STAGEID::ID_ST60X_A02, STAGEID::ID_ST60X_A03,
        STAGEID::ID_ST60X_A04, STAGEID::ID_ST60X_A05, STAGEID::ID_ST60X_B01,
        STAGEID::ID_ST60X_B02, STAGEID::ID_ST60X_B03, STAGEID::ID_ST60X_B04,
    };

    static const STAGEID::VALUE s_aMidgame[] =
    {
        STAGEID::ID_ST60X_A06, STAGEID::ID_ST60X_A07, STAGEID::ID_ST60X_A08,
        STAGEID::ID_ST60X_B04, STAGEID::ID_ST60X_B05, STAGEID::ID_ST60X_B06,
        STAGEID::ID_ST60X_B07, STAGEID::ID_ST60X_C01, STAGEID::ID_ST60X_C02,
        STAGEID::ID_ST60X_C03, STAGEID::ID_ST60X_C04,
    };

    static const STAGEID::VALUE s_aEndgame[] =
    {
        STAGEID::ID_ST60X_B07, STAGEID::ID_ST60X_B08, STAGEID::ID_ST60X_B09,
        STAGEID::ID_ST60X_C04, STAGEID::ID_ST60X_C05, STAGEID::ID_ST60X_C06,
        STAGEID::ID_ST60X_C07, STAGEID::ID_ST60X_C08, STAGEID::ID_ST60X_D01,
        STAGEID::ID_ST60X_D02, STAGEID::ID_ST60X_D03, STAGEID::ID_ST60X_D05,
        STAGEID::ID_ST60X_D06,
    };

    static const STAGEID::VALUE s_aFinalBoss[] =
    {
        STAGEID::ID_ST60X_B10, // Leatherhead
        STAGEID::ID_ST60X_C10, // Mega Shredder
        STAGEID::ID_ST60X_D05, // Ultimate Ninja
        STAGEID::ID_ST60X_D08, // Slashuur
        STAGEID::ID_ST60X_D10, // Drako
    };

    std::memset(m_aRoute, 0x00, sizeof(m_aRoute));

    for (int32 round = 0; round < 3; ++round)
        m_aRoute[round] = PickUnique(s_aOpening, COUNT_OF(s_aOpening));

    for (int32 round = 3; round < 6; ++round)
        m_aRoute[round] = PickUnique(s_aMidgame, COUNT_OF(s_aMidgame));

    for (int32 round = 6; round < 9; ++round)
        m_aRoute[round] = PickUnique(s_aEndgame, COUNT_OF(s_aEndgame));

    m_aRoute[9] = PickUnique(s_aFinalBoss, COUNT_OF(s_aFinalBoss));

    MODIFIER previous = MODIFIER_NUM;
    for (int32 round = 0; round < COUNT_OF(m_aModifier); ++round)
    {
        MODIFIER modifier = MODIFIER_STEADY;
        do
        {
            modifier = MODIFIER(Math::RandRange(0, MODIFIER_NUM));
        } while (modifier == previous);

        m_aModifier[round] = modifier;
        previous = modifier;
    };
};
