#include "RogueNexus.hpp"

#include <cwchar>

#include "Game/Component/Enemy/Enemy.hpp"
#include "Game/Component/Enemy/EnemyCharacter.hpp"
#include "Game/Component/Enemy/EnemyTypes.hpp"
#include "Game/Component/Enemy/CharacterCompositor.hpp"
#include "Game/Component/GameData/GameData.hpp"
#include "Game/Component/GameMain/GameLoader.hpp"
#include "Game/Component/GameMain/GamePlayer.hpp"
#include "Game/Component/GameMain/GameProperty.hpp"
#include "Game/Component/Player/PlayerCharacter.hpp"
#include "Game/System/Character/Character.hpp"
#include "Game/System/GameObject/GameObject.hpp"
#include "Game/System/GameObject/GameObjectManager.hpp"
#include "Game/System/Hit/HitAttackData.hpp"
#include "Game/System/Map/WorldMap.hpp"

bool CRogueNexus::m_bActive = false;
STAGEID::VALUE CRogueNexus::m_aRoute[ROUND_COUNT] = {};
CRogueNexus::MODIFIER CRogueNexus::m_aModifier[ROUND_COUNT] = {};
ENEMYID::VALUE CRogueNexus::m_aaEncounter[ROUND_COUNT][ENCOUNTER_ENEMY_MAX] = {};
int32 CRogueNexus::m_anEncounterCount[ROUND_COUNT] = {};
uint32 CRogueNexus::m_ahSpawnedEnemy[ENCOUNTER_ENEMY_MAX] = {};
int32 CRogueNexus::m_nSpawnedEnemy = 0;
bool CRogueNexus::m_bEncounterSpawned = false;
int32 CRogueNexus::m_anDamageDealt[4] = {};
int32 CRogueNexus::m_nNerfedPlayer = -1;
bool CRogueNexus::m_bBalanceEvaluated = false;
float CRogueNexus::m_fBalancePromptTime = 0.0f;
wchar CRogueNexus::m_wszBalancePrompt[96] = {};

void CRogueNexus::BeginRun(void)
{
    m_bActive = true;
    ResetCurrentEncounter();
    m_nNerfedPlayer = -1;
    m_bBalanceEvaluated = false;
    m_fBalancePromptTime = 0.0f;
    std::memset(m_anDamageDealt, 0, sizeof(m_anDamageDealt));
    std::memset(m_wszBalancePrompt, 0, sizeof(m_wszBalancePrompt));
    GenerateRoute();
    GenerateEncounters();
};

void CRogueNexus::EndRun(void)
{
    m_bActive = false;
    ResetCurrentEncounter();
};

bool CRogueNexus::IsActive(void) { return m_bActive; };

STAGEID::VALUE CRogueNexus::GetStage(int32 round)
{
    ASSERT(round >= 0 && round < ROUND_COUNT);
    return ((round >= 0) && (round < ROUND_COUNT)) ? m_aRoute[round] : STAGEID::ID_ST60X_D01;
};

CRogueNexus::MODIFIER CRogueNexus::GetModifier(int32 round)
{
    ASSERT(round >= 0 && round < ROUND_COUNT);
    return ((round >= 0) && (round < ROUND_COUNT)) ? m_aModifier[round] : MODIFIER_STEADY;
};

float CRogueNexus::GetRecoveryRatio(int32 round)
{
    switch (GetModifier(round))
    {
    case MODIFIER_STEADY: return 0.10f;
    case MODIFIER_SECOND_WIND: return 0.25f;
    case MODIFIER_ARSENAL: return 0.05f;
    case MODIFIER_HIGH_STAKES: return 0.0f;
    default: ASSERT(false); return 0.10f;
    };
};

int32 CRogueNexus::GetShurikenBonus(int32 round)
{
    switch (GetModifier(round))
    {
    case MODIFIER_STEADY: return 2;
    case MODIFIER_SECOND_WIND: return 0;
    case MODIFIER_ARSENAL: return 8;
    case MODIFIER_HIGH_STAKES: return 0;
    default: ASSERT(false); return 0;
    };
};

const wchar* CRogueNexus::GetModifierName(int32 round)
{
    switch (GetModifier(round))
    {
    case MODIFIER_STEADY: return UTEXT("STEADY: 10% HEAL + 2 SHURIKEN");
    case MODIFIER_SECOND_WIND: return UTEXT("SECOND WIND: 25% HEAL");
    case MODIFIER_ARSENAL: return UTEXT("ARSENAL: +8 SHURIKEN, 5% HEAL");
    case MODIFIER_HIGH_STAKES: return UTEXT("HIGH STAKES: NO HEAL, RICH LOOT");
    default: ASSERT(false); return UTEXT("ROGUE NEXUS");
    };
};

bool CRogueNexus::HasCustomEncounter(int32 round)
{
    return m_bActive && (round >= 0) && (round < ROUND_COUNT) && (m_anEncounterCount[round] >= 2);
};

int32 CRogueNexus::GetEncounterEnemyCount(int32 round)
{
    return HasCustomEncounter(round) ? m_anEncounterCount[round] : 0;
};

ENEMYID::VALUE CRogueNexus::GetEncounterEnemy(int32 round, int32 index)
{
    ASSERT(HasCustomEncounter(round));
    ASSERT(index >= 0 && index < m_anEncounterCount[round]);
    return m_aaEncounter[round][index];
};

void CRogueNexus::ResetCurrentEncounter(void)
{
    m_bEncounterSpawned = false;
    m_nSpawnedEnemy = 0;
    std::memset(m_ahSpawnedEnemy, 0, sizeof(m_ahSpawnedEnemy));
};

void CRogueNexus::LoadCurrentEncounter(void)
{
    ResetCurrentEncounter();
    if (!m_bActive)
        return;

    // Retail builds do not contain the loose Common/Enemy/*.list and
    // Common/Effect/List/individual/*.list files used by LoadEnemy().  Nexus
    // stages already contain the compiled models, motions, effects and enemy
    // parameters, so preload the appropriate retail stage archives instead.
    static const struct
    {
        ENEMYID::VALUE m_idEnemy;
        STAGEID::VALUE m_idStage;
    } s_aEnemyResourceStage[] =
    {
        { ENEMYID::ID_BERGOX,                STAGEID::ID_ST60X_B05 },
        { ENEMYID::ID_SPIDER_MONSTER,        STAGEID::ID_ST60X_B05 },
        { ENEMYID::ID_REDURION,              STAGEID::ID_ST60X_B09 },
        { ENEMYID::ID_KING_NAIL,             STAGEID::ID_ST60X_D01 },
        { ENEMYID::ID_GREENPUS,              STAGEID::ID_ST60X_B09 },
        { ENEMYID::ID_RAZORFIST,             STAGEID::ID_ST60X_D01 },
        { ENEMYID::ID_MAD_MUNCHER,           STAGEID::ID_ST60X_B05 },
        { ENEMYID::ID_RYNOKK,                STAGEID::ID_ST60X_B09 },
        { ENEMYID::ID_TRAXIMUS,              STAGEID::ID_ST60X_D03 },
        { ENEMYID::ID_LEATHER_HEAD,          STAGEID::ID_ST60X_B10 },
        { ENEMYID::ID_ELITE_FOOT_A,          STAGEID::ID_ST60X_C07 },
        { ENEMYID::ID_ELITE_FOOT_B,          STAGEID::ID_ST60X_C07 },
        { ENEMYID::ID_ELITE_FOOT_C,          STAGEID::ID_ST60X_C04 },
        { ENEMYID::ID_ELITE_FOOT_D,          STAGEID::ID_ST60X_C02 },
        { ENEMYID::ID_ULTIMATE_NINJA,        STAGEID::ID_ST60X_D05 },
        { ENEMYID::ID_HUN_B,                 STAGEID::ID_ST60X_C06 },
        { ENEMYID::ID_KARAI,                 STAGEID::ID_ST60X_C09 },
        { ENEMYID::ID_MIYAMOTO_USAGI,        STAGEID::ID_ST60X_D09 },
        { ENEMYID::ID_SLASSHUR,              STAGEID::ID_ST60X_D08 },
        { ENEMYID::ID_FEUDAL_JAPAN_SHREDDER, STAGEID::ID_ST38NB },
        { ENEMYID::ID_ULTIMATE_SHREDDER,     STAGEID::ID_ST60X_C10 },
        { ENEMYID::ID_DORAKO,                STAGEID::ID_ST60X_D10 },
        { ENEMYID::ID_SPLINTER,              STAGEID::ID_ST60X_D07 },
    };

    const int32 round = CGameData::PlayParam().GetStageIndex();
    STAGEID::VALUE aLoadedStage[ENCOUNTER_ENEMY_MAX] = {};
    int32 loadedStageCount = 0;
    for (int32 i = 0; i < GetEncounterEnemyCount(round); ++i)
    {
        const ENEMYID::VALUE idEnemy = GetEncounterEnemy(round, i);
        STAGEID::VALUE idResourceStage = STAGEID::ID_NONE;
        for (int32 j = 0; j < COUNT_OF(s_aEnemyResourceStage); ++j)
        {
            if (s_aEnemyResourceStage[j].m_idEnemy == idEnemy)
            {
                idResourceStage = s_aEnemyResourceStage[j].m_idStage;
                break;
            };
        };

        ASSERT(idResourceStage != STAGEID::ID_NONE);
        if ((idResourceStage == STAGEID::ID_NONE) || (idResourceStage == GetStage(round)))
            continue;

        bool alreadyLoaded = false;
        for (int32 j = 0; j < loadedStageCount; ++j)
            alreadyLoaded |= (aLoadedStage[j] == idResourceStage);

        if (!alreadyLoaded)
        {
            CGameLoader::LoadStageEnemyResources(idResourceStage);
            aLoadedStage[loadedStageCount++] = idResourceStage;
        };
    };
};

void CRogueNexus::SpawnCurrentEncounter(void)
{
    ResetCurrentEncounter();
    if (!m_bActive)
        return;

    const int32 round = CGameData::PlayParam().GetStageIndex();
    const int32 count = GetEncounterEnemyCount(round);
    if (count <= 0)
        return;

    RwV3d origin = Math::VECTOR3_ZERO;
    IGamePlayer* pGamePlayer = (CGameProperty::GetPlayerNum() > 0 ? CGameProperty::Player(0) : nullptr);
    CPlayerCharacter* pPlayerChr = (pGamePlayer ? pGamePlayer->GetCurrentCharacter() : nullptr);
    if (pPlayerChr)
        pPlayerChr->GetPosition(&origin);

    const float radius = (count > 4 ? 9.0f : 7.0f);
    for (int32 i = 0; i < count; ++i)
    {
        const float direction = (MATH_PI * 2.0f * static_cast<float>(i)) / static_cast<float>(count);
        RwV3d position = origin;
        position.x += Math::Sin(direction) * radius;
        position.z += Math::Cos(direction) * radius;
        position.y = CWorldMap::GetMapHeight(&position);

        ENEMYTYPES::CREATEINFO createInfo = {};
        createInfo.m_idEnemy = GetEncounterEnemy(round, i);
        createInfo.m_vPosition = position;
        createInfo.m_fDirection = Math::ATan2(origin.x - position.x, origin.z - position.z);
        createInfo.m_status = ENEMYTYPES::STATUS_IDLE;
        createInfo.m_iPattern = 0;
        createInfo.m_fRadius = 30.0f;

        CEnemy* pEnemy = CEnemy::New(&createInfo);
        if (pEnemy)
        {
            pEnemy->Start();
            m_ahSpawnedEnemy[m_nSpawnedEnemy++] = pEnemy->GetHandle();
        };
    };

    m_bEncounterSpawned = true;
};

int32 CRogueNexus::GetSpawnedEnemyCount(void)
{
    return m_nSpawnedEnemy;
};

uint32 CRogueNexus::GetSpawnedEnemyHandle(int32 index)
{
    return ((index >= 0) && (index < m_nSpawnedEnemy)) ? m_ahSpawnedEnemy[index] : 0;
};

bool CRogueNexus::IsEncounterEnemyAlive(uint32 handle)
{
    CGameObject* pObject = (handle ? CGameObjectManager::GetObject(handle) : nullptr);
    if (!pObject || (pObject->GetType() != GAMEOBJECTTYPE::ENEMY))
        return false;
    CEnemy* pEnemy = static_cast<CEnemy*>(pObject);
    return (pEnemy->Character().GetStatus() != ENEMYTYPES::STATUS_DEATH);
};

bool CRogueNexus::CanClearCurrentRound(void)
{
    if (!m_bActive)
        return true;
    const int32 round = CGameData::PlayParam().GetStageIndex();
    if (!HasCustomEncounter(round))
        return true;
    if (!m_bEncounterSpawned)
        return false;
    for (int32 i = 0; i < m_nSpawnedEnemy; ++i)
    {
        if (IsEncounterEnemyAlive(m_ahSpawnedEnemy[i]))
            return false;
    };
    return true;
};

void CRogueNexus::RecordEnemyDamage(CCharacter& rDefender, CHitAttackData& rAttack, int32 damage)
{
    if (!m_bActive || m_bBalanceEvaluated || (damage <= 0) ||
        (rDefender.GetCharacterType() != CCharacter::TYPE_ENEMY) ||
        (CGameData::PlayParam().GetStageIndex() >= 5))
        return;

    CGameObject* pAttacker = rAttack.GetObject();
    if (!pAttacker || (pAttacker->GetType() != GAMEOBJECTTYPE::CHARACTER))
        return;
    CCharacter* pAttackerChr = static_cast<CCharacter*>(pAttacker);
    if (pAttackerChr->GetAttackCharacterType() != CCharacter::TYPE_PLAYER)
        return;
    const int32 playerNo = static_cast<CPlayerCharacter*>(pAttackerChr)->GetPlayerNo();
    if ((playerNo >= 0) && (playerNo < COUNT_OF(m_anDamageDealt)))
    {
        CCharacterCompositor& rEnemy = static_cast<CCharacterCompositor&>(rDefender);
        const int32 appliedDamage = Min(damage, rEnemy.EnemyChr().Feature().m_iHP);
        m_anDamageDealt[playerNo] += appliedDamage;
    };
};

int32 CRogueNexus::ScalePlayerAttackPower(int32 playerNo, int32 power)
{
    return (m_bActive && m_bBalanceEvaluated && (playerNo == m_nNerfedPlayer)) ?
           static_cast<int32>(static_cast<float>(power) * 0.80f) : power;
};

void CRogueNexus::EvaluateDamageBalance(void)
{
    if (!m_bActive || m_bBalanceEvaluated || (CGameData::PlayParam().GetStageIndex() < 5))
        return;
    m_bBalanceEvaluated = true;
    const int32 playerCount = CGameProperty::GetPlayerNum();
    if (playerCount < 2)
        return;

    int32 top = 0;
    int32 second = 1;
    if (m_anDamageDealt[second] > m_anDamageDealt[top])
    {
        top = 1;
        second = 0;
    };
    for (int32 i = 2; i < playerCount; ++i)
    {
        if (m_anDamageDealt[i] > m_anDamageDealt[top])
        {
            second = top;
            top = i;
        }
        else if (m_anDamageDealt[i] > m_anDamageDealt[second])
            second = i;
    };

    const bool threshold = (m_anDamageDealt[second] == 0) ? (m_anDamageDealt[top] > 0) :
                           (m_anDamageDealt[top] * 100 >= m_anDamageDealt[second] * 120);
    if (!threshold)
        return;

    m_nNerfedPlayer = top;
    std::swprintf(m_wszBalancePrompt, COUNT_OF(m_wszBalancePrompt),
                  UTEXT("TEAM BALANCE: PLAYER %d ATTACK -20%%"), top + 1);
    m_fBalancePromptTime = 6.0f;
};

bool CRogueNexus::HasBalancePrompt(void)
{
    return m_bActive && (m_fBalancePromptTime > 0.0f) && (m_wszBalancePrompt[0] != UCHAR('\0'));
};

const wchar* CRogueNexus::GetBalancePrompt(void) { return m_wszBalancePrompt; };

void CRogueNexus::TickBalancePrompt(float dt)
{
    if (m_fBalancePromptTime > 0.0f)
        m_fBalancePromptTime = Max(m_fBalancePromptTime - dt, 0.0f);
};

bool CRogueNexus::IsStageUsed(STAGEID::VALUE stage)
{
    for (int32 i = 0; i < ROUND_COUNT; ++i)
    {
        if (m_aRoute[i] == stage)
            return true;
    };
    return false;
};

STAGEID::VALUE CRogueNexus::PickUnique(const STAGEID::VALUE* stages, int32 count)
{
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
    return stages[0];
};

void CRogueNexus::GenerateRoute(void)
{
    static const STAGEID::VALUE s_aArena[] =
    {
        STAGEID::ID_ST60X_A01, STAGEID::ID_ST60X_A02, STAGEID::ID_ST60X_A03,
        STAGEID::ID_ST60X_A04, STAGEID::ID_ST60X_A05, STAGEID::ID_ST60X_A06,
        STAGEID::ID_ST60X_A07, STAGEID::ID_ST60X_A08, STAGEID::ID_ST60X_B01,
        STAGEID::ID_ST60X_B02, STAGEID::ID_ST60X_B03, STAGEID::ID_ST60X_B04,
        STAGEID::ID_ST60X_B05, STAGEID::ID_ST60X_B06, STAGEID::ID_ST60X_B07,
        STAGEID::ID_ST60X_B08, STAGEID::ID_ST60X_B09, STAGEID::ID_ST60X_C01,
        STAGEID::ID_ST60X_C03, STAGEID::ID_ST60X_C05, STAGEID::ID_ST60X_D01,
        STAGEID::ID_ST60X_D02, STAGEID::ID_ST60X_D06,
    };
    std::memset(m_aRoute, 0, sizeof(m_aRoute));
    for (int32 round = 0; round < ROUND_COUNT; ++round)
        m_aRoute[round] = PickUnique(s_aArena, COUNT_OF(s_aArena));

    MODIFIER previous = MODIFIER_NUM;
    for (int32 round = 0; round < ROUND_COUNT; ++round)
    {
        MODIFIER modifier;
        do modifier = MODIFIER(Math::RandRange(0, MODIFIER_NUM)); while (modifier == previous);
        m_aModifier[round] = modifier;
        previous = modifier;
    };
};

void CRogueNexus::AddEncounterEnemy(int32 round, ENEMYID::VALUE idEnemy)
{
    ASSERT(round >= 0 && round < ROUND_COUNT);
    ASSERT(m_anEncounterCount[round] < ENCOUNTER_ENEMY_MAX);
    m_aaEncounter[round][m_anEncounterCount[round]++] = idEnemy;
};

void CRogueNexus::GenerateEncounters(void)
{
    static const ENEMYID::VALUE s_aBossPool[] =
    {
        ENEMYID::ID_TRAXIMUS, ENEMYID::ID_LEATHER_HEAD, ENEMYID::ID_ELITE_FOOT_A,
        ENEMYID::ID_ELITE_FOOT_B, ENEMYID::ID_ELITE_FOOT_C, ENEMYID::ID_ELITE_FOOT_D,
        ENEMYID::ID_ULTIMATE_NINJA, ENEMYID::ID_HUN_B, ENEMYID::ID_KARAI,
        ENEMYID::ID_MIYAMOTO_USAGI, ENEMYID::ID_SLASSHUR,
        ENEMYID::ID_FEUDAL_JAPAN_SHREDDER, ENEMYID::ID_ULTIMATE_SHREDDER,
        ENEMYID::ID_DORAKO, ENEMYID::ID_SPLINTER,
    };
    std::memset(m_aaEncounter, 0, sizeof(m_aaEncounter));
    std::memset(m_anEncounterCount, 0, sizeof(m_anEncounterCount));

    const int32 retailRound = Math::RandRange(0, 9);
    for (int32 round = 0; round < 9; ++round)
    {
        if (round == retailRound)
            continue;
        const int32 count = (Math::RandRange(0, 5) == 0 ? 3 : 2);
        while (m_anEncounterCount[round] < count)
        {
            ENEMYID::VALUE candidate = s_aBossPool[Math::RandRange(0, COUNT_OF(s_aBossPool))];
            bool duplicate = false;
            for (int32 i = 0; i < m_anEncounterCount[round]; ++i)
                duplicate |= (m_aaEncounter[round][i] == candidate);
            if (!duplicate)
                AddEncounterEnemy(round, candidate);
        };
    };
    SetFinalEncounter(Math::RandRange(0, 8));
};

void CRogueNexus::SetFinalEncounter(int32 finale)
{
    const int32 round = ROUND_COUNT - 1;
    switch (finale)
    {
    case 0:
        AddEncounterEnemy(round, ENEMYID::ID_KARAI);
        AddEncounterEnemy(round, ENEMYID::ID_ULTIMATE_SHREDDER);
        break;
    case 1:
        AddEncounterEnemy(round, ENEMYID::ID_DORAKO);
        AddEncounterEnemy(round, ENEMYID::ID_ULTIMATE_NINJA);
        break;
    case 2:
        AddEncounterEnemy(round, ENEMYID::ID_SPLINTER);
        AddEncounterEnemy(round, ENEMYID::ID_MIYAMOTO_USAGI);
        break;
    case 3:
        AddEncounterEnemy(round, ENEMYID::ID_BERGOX);
        AddEncounterEnemy(round, ENEMYID::ID_SPIDER_MONSTER);
        AddEncounterEnemy(round, ENEMYID::ID_REDURION);
        AddEncounterEnemy(round, ENEMYID::ID_KING_NAIL);
        AddEncounterEnemy(round, ENEMYID::ID_GREENPUS);
        AddEncounterEnemy(round, ENEMYID::ID_RAZORFIST);
        AddEncounterEnemy(round, ENEMYID::ID_MAD_MUNCHER);
        AddEncounterEnemy(round, ENEMYID::ID_RYNOKK);
        break;
    case 4:
        AddEncounterEnemy(round, ENEMYID::ID_HUN_B);
        {
            const int32 first = Math::RandRange(0, 4);
            int32 second = Math::RandRange(0, 3);
            if (second >= first) ++second;
            AddEncounterEnemy(round, ENEMYID::VALUE(ENEMYID::ID_ELITE_FOOT_A + first));
            AddEncounterEnemy(round, ENEMYID::VALUE(ENEMYID::ID_ELITE_FOOT_A + second));
        }
        break;
    case 5:
        AddEncounterEnemy(round, ENEMYID::ID_ELITE_FOOT_A);
        AddEncounterEnemy(round, ENEMYID::ID_ELITE_FOOT_B);
        AddEncounterEnemy(round, ENEMYID::ID_ELITE_FOOT_C);
        AddEncounterEnemy(round, ENEMYID::ID_ELITE_FOOT_D);
        break;
    case 6:
        AddEncounterEnemy(round, ENEMYID::ID_SLASSHUR);
        AddEncounterEnemy(round, ENEMYID::ID_FEUDAL_JAPAN_SHREDDER);
        break;
    default:
        AddEncounterEnemy(round, ENEMYID::ID_LEATHER_HEAD);
        AddEncounterEnemy(round, ENEMYID::ID_TRAXIMUS);
        break;
    };
};
