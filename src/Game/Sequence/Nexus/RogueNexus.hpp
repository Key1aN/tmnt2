#pragma once

#include "Game/Component/GameMain/StageID.hpp"
#include "Game/Component/Enemy/EnemyID.hpp"

class CCharacter;
class CHitAttackData;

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

    enum { ROUND_COUNT = 10, ENCOUNTER_ENEMY_MAX = 8 };

    static void BeginRun(void);
    static void EndRun(void);
    static bool IsActive(void);
    static STAGEID::VALUE GetStage(int32 round);
    static MODIFIER GetModifier(int32 round);
    static float GetRecoveryRatio(int32 round);
    static int32 GetShurikenBonus(int32 round);
    static const wchar* GetModifierName(int32 round);

    static bool HasCustomEncounter(int32 round);
    static int32 GetEncounterEnemyCount(int32 round);
    static ENEMYID::VALUE GetEncounterEnemy(int32 round, int32 index);
    static void ResetCurrentEncounter(void);
    static void LoadCurrentEncounter(void);
    static void SpawnCurrentEncounter(void);
    static int32 GetSpawnedEnemyCount(void);
    static uint32 GetSpawnedEnemyHandle(int32 index);
    static bool CanClearCurrentRound(void);

    static void RecordEnemyDamage(CCharacter& rDefender, CHitAttackData& rAttack, int32 damage);
    static int32 ScalePlayerAttackPower(int32 playerNo, int32 power);
    static void EvaluateDamageBalance(void);
    static bool HasBalancePrompt(void);
    static const wchar* GetBalancePrompt(void);
    static void TickBalancePrompt(float dt);

private:
    static bool IsStageUsed(STAGEID::VALUE stage);
    static STAGEID::VALUE PickUnique(const STAGEID::VALUE* stages, int32 count);
    static void GenerateRoute(void);
    static void GenerateEncounters(void);
    static void SetFinalEncounter(int32 finale);
    static void AddEncounterEnemy(int32 round, ENEMYID::VALUE idEnemy);
    static bool IsEncounterEnemyAlive(uint32 handle);

private:
    static bool m_bActive;
    static STAGEID::VALUE m_aRoute[ROUND_COUNT];
    static MODIFIER m_aModifier[ROUND_COUNT];
    static ENEMYID::VALUE m_aaEncounter[ROUND_COUNT][ENCOUNTER_ENEMY_MAX];
    static int32 m_anEncounterCount[ROUND_COUNT];
    static uint32 m_ahSpawnedEnemy[ENCOUNTER_ENEMY_MAX];
    static int32 m_nSpawnedEnemy;
    static bool m_bEncounterSpawned;
    static int32 m_anDamageDealt[4];
    static int32 m_nNerfedPlayer;
    static bool m_bBalanceEvaluated;
    static float m_fBalancePromptTime;
    static wchar m_wszBalancePrompt[96];
};
