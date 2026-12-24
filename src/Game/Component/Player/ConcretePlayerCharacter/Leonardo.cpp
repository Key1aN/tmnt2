#include "Leonardo.hpp"

#include "Game/Component/Player/PlayerStateMachine.hpp"
#include "Game/Component/Player/PlayerStatus.hpp"
#include "Game/Component/Module/ModuleManager.hpp"
#include "Game/Component/Module/BandanaModule.hpp"
#include "Game/Component/Module/CircleShadowModule.hpp"
#include "Game/Component/Effect/EffectManager.hpp"
#include "Game/Component/Effect/MagicManager.hpp"
#include "Game/Component/GameMain/GamePlayer.hpp"
#include "Game/Component/GameMain/GameProperty.hpp"
#include "Game/Component/Player/PlayerTracer.hpp"
#include "Game/Component/Enemy/Enemy.hpp"
#include "Game/Component/Enemy/CharacterCompositor.hpp"
#include "Game/Component/Shot/ShotManager.hpp"
#include "Game/System/Model/Model.hpp"
#include "Game/System/Model/ModelManager.hpp"
#include "Game/System/MotionParameter/MotionParameterManager.hpp"
#include "Game/System/Map/WorldMap.hpp"
#include "Game/System/Hit/HitAttackData.hpp"
#include "Game/System/Hit/HitAttackManager.hpp"
#include "Game/System/Hit/HitCatchData.hpp"
#include "Game/System/GameObject/GameObjectManager.hpp"
#include "Game/System/Sound/GameSound.hpp"

#if defined(TARGET_PC)
#include "System/PC/PCCrashReporter.hpp"
#include "System/PC/PCModFeatures.hpp"
#endif /* defined(TARGET_PC) */


namespace Leonardo
{
    DEFINE_ENABLED_STATUS_FOR(CAttackJump, { PLAYERTYPES::STATUS_JUMP,
                                             PLAYERTYPES::STATUS_JUMP_2ND,
                                             PLAYERTYPES::STATUS_JUMP_WALL,
                                             PLAYERTYPES::STATUS_AERIAL,
                                             PLAYERTYPES::STATUS_AERIAL_MOVE });


    void CAttackJump::OnAttach(void)
    {
        Character().ChangeMotion(Leonardo::MOTIONNAMES::ATTACK_JUMP);

        RwV3d vVelocity = Math::VECTOR3_ZERO;
        Character().RotateVectorByDirection(&vVelocity, &Leonardo::JUMPATTACK_VELOCITY);
		Character().SetVelocity(&vVelocity);

        CHARACTERTYPES::FLAG cflag = CHARACTERTYPES::FLAG_FIXED_MODEL_ROTATION
                                   | CHARACTERTYPES::FLAG_CLAMP_VELOCITY_XZ;
        Character().ClearCharacterFlag(cflag);

        CGameSound::PlayAttackSE(m_pPlayerChr);
    };


    void CAttackJump::OnDetach(void)
    {
        ;
    };


    void CAttackJump::OnRun(void)
    {
        const CCharacter::COLLISIONWALLINFO* pWallInfo = Character().GetCollisionWall();
        ASSERT(pWallInfo);

        if (pWallInfo->m_bHit)
        {
            RwV3d vVelocity = Math::VECTOR3_ZERO;
            
            Character().GetVelocity(&vVelocity);
            
            vVelocity.x = 0.0f;
            vVelocity.z = 0.0f;
            
            Character().SetVelocity(&vVelocity);
        };
    };


    //
    // *********************************************************************************
    //


    void CAttackAABBC::OnDischargeWave(void)
    {
        RwV3d vPosition = Math::VECTOR3_ZERO;
        Character().GetBodyPosition(&vPosition);

        RwV3d vPositionLocal = Math::VECTOR3_ZERO;
        Character().RotateVectorByDirection(&vPositionLocal, &Leonardo::CHARGE_ATTACK_LOCAL_POSITION);

        Math::Vec3_Add(&vPosition, &vPosition, &vPositionLocal);
        
        MAGIC_GENERIC::ChargeAttackLeonardo(&vPosition, Character().GetDirection(), m_pPlayerChr, MAGIC_GENERIC::STEP_THREE);
    };


    //
    // *********************************************************************************
    //


    void CAttackB::OnDischargeWave(MAGIC_GENERIC::STEP step)
    {
        RwV3d vPosition = Math::VECTOR3_ZERO;
        Character().GetBodyPosition(&vPosition);

        RwV3d vPositionLocal = Math::VECTOR3_ZERO;
        Character().RotateVectorByDirection(&vPositionLocal, &Leonardo::CHARGE_ATTACK_LOCAL_POSITION);

        Math::Vec3_Add(&vPosition, &vPosition, &vPositionLocal);

        MAGIC_GENERIC::ChargeAttackLeonardo(&vPosition, Character().GetDirection(), m_pPlayerChr, step);
    };
}; /* namespace Leonardo */


namespace PlayableUltimateShredder
{
    static const char* MODEL_NAME = "mega_shredder";
    static const float ATTACK_POWER_SCALE = 0.7f;
    static const float COMBO_MOTION_SPEED = 1.18f;
    static float FindChargeTargetDirection(CPlayerCharacter& chr,
                                           float fReferenceDirection,
                                           float fMaxCorrection)
    {
        RwV3d vMe = Math::VECTOR3_ZERO;
        chr.GetFootPosition(&vMe);
        float fBestScore = 1000000.0f;
        float fBestDirection = fReferenceDirection;
        bool bFound = false;

        for (int32 i = 0; i < CGameProperty::GetEnemyMax(); ++i)
        {
            CEnemy* pEnemy = CGameProperty::GetEnemy(i);
            if (!pEnemy || (pEnemy->GetHP() <= 0) || !pEnemy->Character().IsRunning())
                continue;

            RwV3d vTarget = Math::VECTOR3_ZERO;
            pEnemy->GetPosition(&vTarget);
            const float dx = vTarget.x - vMe.x;
            const float dz = vTarget.z - vMe.z;
            const float fSq = (dx * dx) + (dz * dz);
            if ((fSq > (16.0f * 16.0f)) || (fSq < 0.01f))
                continue;

            const float fDirection = Math::ATan2(dx, dz);
            float fDiff = fDirection - fReferenceDirection;
            while (fDiff > MATH_PI) fDiff -= MATH_PI2;
            while (fDiff < -MATH_PI) fDiff += MATH_PI2;
            if (std::fabs(fDiff) > MATH_DEG2RAD(80.0f))
                continue;

            // Direction matters more than a small distance difference, so a
            // charge does not snap across the player to an unrelated target.
            const float fScore = fSq + (std::fabs(fDiff) * 28.0f);
            if (fScore < fBestScore)
            {
                fBestScore = fScore;
                fBestDirection = fDirection;
                bFound = true;
            };
        };

        if (!bFound)
            return fReferenceDirection;

        float fCorrection = fBestDirection - fReferenceDirection;
        while (fCorrection > MATH_PI) fCorrection -= MATH_PI2;
        while (fCorrection < -MATH_PI) fCorrection += MATH_PI2;
        if (fCorrection > fMaxCorrection) fCorrection = fMaxCorrection;
        if (fCorrection < -fMaxCorrection) fCorrection = -fMaxCorrection;
        return (fReferenceDirection + fCorrection);
    };


    static void FaceChargeTarget(CPlayerCharacter& chr, float fReferenceDirection)
    {
        chr.SetDirection(FindChargeTargetDirection(chr, fReferenceDirection, MATH_PI));
    };


    CPlayerSwordTracer::CPlayerSwordTracer(void)
    : m_pPlayer(nullptr)
    , m_boneId(-1)
    , m_offset(Math::VECTOR3_ZERO)
    , m_localDirection(Math::VECTOR3_AXIS_Z)
    , m_position(Math::VECTOR3_ZERO)
    , m_direction(Math::VECTOR3_AXIS_Z)
    {
        ;
    };


    const RwV3d& CPlayerSwordTracer::GetPosition(void) const
    {
        return m_position;
    };


    const RwV3d& CPlayerSwordTracer::GetDirection(void) const
    {
        return m_direction;
    };


    void CPlayerSwordTracer::OnUpdate(void)
    {
        RwV3d vDisplaced = Math::VECTOR3_ZERO;
        m_pPlayer->GetBonePosition(&vDisplaced, m_boneId, &m_offset);
        RwV3d vPlayerPosition = Math::VECTOR3_ZERO;
        m_pPlayer->GetPosition(&vPlayerPosition);
        Math::Vec3_Add(&m_position, &vPlayerPosition, &vDisplaced);

        RwV3d vBoneCenter = Math::VECTOR3_ZERO;
        RwV3d vBladePoint = Math::VECTOR3_ZERO;
        m_pPlayer->GetBonePosition(&vBoneCenter, m_boneId, &Math::VECTOR3_ZERO);
        m_pPlayer->GetBonePosition(&vBladePoint, m_boneId, &m_localDirection);
        Math::Vec3_Sub(&m_direction, &vBladePoint, &vBoneCenter);
        Math::Vec3_Normalize(&m_direction, &m_direction);
    };


    void CPlayerSwordTracer::Initialize(CPlayerCharacter* pPlayer, int32 boneId)
    {
        m_pPlayer = pPlayer;
        m_boneId = boneId;
    };


    void CPlayerSwordTracer::SetOffset(const RwV3d* pOffset)
    {
        m_offset = *pOffset;
    };


    void CPlayerSwordTracer::SetDirection(const RwV3d* pDirection)
    {
        m_localDirection = *pDirection;
    };

    // Ultimate Shredder (enemy090) already has the player-compatible core
    // motions.  Only states absent from the boss set are aliased here.
    static const CCharacter::MOTIONALIAS MOTION_ALIAS[] =
    {
        { "Run", "Walk" }, { "B", "B1" }, { "RunAttack", "B2" },
        { "Shuriken", "C" }, { "JShuriken", "F2" }, { "JAttack", "F2" },
        { "JDouble", "J2" }, { "JWall", "J2" },
        { "YWall1", "YFrontFuttobi2" }, { "YWall2", "YFrontFuttobi4" },
        { "Piyori", "Idle" }, { "BiriBiri", "YFront" },
        { "NagerarePose", "YFront" }, { "NagerareTag1", "YFront" },
        { "NagerareTag2", "YBack" },
    };


    static bool IsRequested(GAMETYPES::COSTUME costume)
    {
#if defined(TARGET_PC)
        if ((costume != GAMETYPES::COSTUME_SHREDDER) ||
            (!CPCModFeatures::IsPlayableShredderEnabled() &&
             !CPCModFeatures::IsFreeCharacterSelectEnabled()))
            return false;

        bool bModel = CModelManager::IsModelLoaded(MODEL_NAME);
        bool bParameter = CMotionParameterManager::IsCharacterParameterLoaded(MODEL_NAME);
        CPCCrashReporter::Breadcrumb("PLAYABLE_ULTIMATE_SHREDDER requested model=%d parameter=%d",
                                     (bModel ? 1 : 0), (bParameter ? 1 : 0));
        return (bModel && bParameter);
#else /* defined(TARGET_PC) */
        (void)costume;
        return false;
#endif /* defined(TARGET_PC) */
    };


    class CElectricBodyTracer final : public CTracer
    {
    public:
        explicit CElectricBodyTracer(CEnemy* pEnemy)
        : m_hCharacter(pEnemy->Character().Compositor().GetHandle())
        {
            ;
        };

        virtual float GetDirection(void) override
        {
            CGameObject* pObject = CGameObjectManager::GetObject(m_hCharacter);
            return (pObject ? static_cast<CCharacterCompositor*>(pObject)->GetDirection() : 0.0f);
        };

        virtual void GetPosition(RwV3d* pPosition) override
        {
            *pPosition = Math::VECTOR3_ZERO;
            CGameObject* pObject = CGameObjectManager::GetObject(m_hCharacter);
            if (pObject)
            {
                CCharacterCompositor* pCharacter = static_cast<CCharacterCompositor*>(pObject);
                RwV3d* pTargetBone = pCharacter->GetModel()->GetBonePositionFromID(10);
                if (pTargetBone)
                    *pPosition = *pTargetBone;
                else
                    pCharacter->GetBodyPosition(pPosition);
            };
        };

    private:
        uint32 m_hCharacter;
    };


    struct RETAILELECTRICTARGET
    {
        CEnemy* m_pEnemy;
        float   m_fDistance;
    };


    static int32 GetRetailElectricEnemies(CPlayerCharacter* pPlayer,
                                          RETAILELECTRICTARGET* pNearest)
    {
        RwV3d vOrigin = Math::VECTOR3_ZERO;
        pPlayer->GetPosition(&vOrigin);
        int32 count = 0;
        for (int32 i = 0; i < CGameProperty::GetEnemyMax(); ++i)
        {
            CEnemy* pEnemy = CGameProperty::GetEnemy(i);
            if (!pEnemy || (pEnemy->GetHP() <= 0) || !pEnemy->Character().IsRunning())
                continue;

            RwV3d vPosition = Math::VECTOR3_ZERO;
            pEnemy->GetPosition(&vPosition);
            RwV3d vDistance = Math::VECTOR3_ZERO;
            Math::Vec3_Sub(&vDistance, &vPosition, &vOrigin);
            RETAILELECTRICTARGET target = { pEnemy, Math::Vec3_Length(&vDistance) };
            int32 insertAt = count;
            while ((insertAt > 0) &&
                   (pNearest[insertAt - 1].m_fDistance > target.m_fDistance))
            {
                pNearest[insertAt] = pNearest[insertAt - 1];
                --insertAt;
            };
            pNearest[insertAt] = target;
            ++count;
        };
        return count;
    };


    static void AssignRetailElectricTarget(CEnemy** ppTarget,
                                           const RwV3d* pEffectCheckPosition,
                                           CEnemy* pEnemy)
    {
        float fNearestDistance = 10000.0f;
        int32 nearestSlot = -1;
        RwV3d vTargetPosition = Math::VECTOR3_ZERO;
        pEnemy->GetPosition(&vTargetPosition);
        for (int32 i = 0; i < GAMETYPES::PLAYERS_MAX; ++i)
        {
            if (ppTarget[i])
                continue;

            RwV3d vDistance = Math::VECTOR3_ZERO;
            Math::Vec3_Sub(&vDistance, &vTargetPosition, &pEffectCheckPosition[i]);
            const float fDistance = Math::Vec3_Length(&vDistance);
            if (fDistance < fNearestDistance)
            {
                fNearestDistance = fDistance;
                nearestSlot = i;
            };
        };

        if (nearestSlot >= 0)
            ppTarget[nearestSlot] = pEnemy;
    };


    static void BuildRetailElectricTargetList(CPlayerCharacter* pPlayer,
                                              CEnemy** ppTarget)
    {
        RwV3d vFront = Math::VECTOR3_ZERO;
        pPlayer->RotateVectorByDirection(&vFront, &Math::VECTOR3_AXIS_Z);
        RwV3d vLeft = Math::VECTOR3_ZERO;
        Math::Vec3_Cross(&vLeft, &Math::VECTOR3_AXIS_Y, &vFront);
        RwV3d vRight = Math::VECTOR3_ZERO;
        Math::Vec3_Negate(&vRight, &vLeft);

        RwV3d aEffectCheckPosition[GAMETYPES::PLAYERS_MAX];
        Math::Vec3_Add(&aEffectCheckPosition[0], &vFront, &vLeft);
        Math::Vec3_Sub(&aEffectCheckPosition[1], &vLeft, &vFront);
        Math::Vec3_Add(&aEffectCheckPosition[2], &vFront, &vRight);
        Math::Vec3_Sub(&aEffectCheckPosition[3], &vRight, &vFront);
        RwV3d vPlayerPosition = Math::VECTOR3_ZERO;
        pPlayer->GetPosition(&vPlayerPosition);
        for (int32 i = 0; i < GAMETYPES::PLAYERS_MAX; ++i)
        {
            ppTarget[i] = nullptr;
            Math::Vec3_Add(&aEffectCheckPosition[i],
                           &aEffectCheckPosition[i],
                           &vPlayerPosition);
        };

        RETAILELECTRICTARGET aNearest[GAMETYPES::ENEMY_MAX];
        int32 targetCount = GetRetailElectricEnemies(pPlayer, aNearest);
        if (targetCount > GAMETYPES::PLAYERS_MAX)
            targetCount = GAMETYPES::PLAYERS_MAX;
        for (int32 i = 0; i < targetCount; ++i)
            AssignRetailElectricTarget(ppTarget, aEffectCheckPosition, aNearest[i].m_pEnemy);

        // The boss duplicates its last target only when the active target
        // count is odd, producing the original 2/2/4/4 homing distribution.
        if ((targetCount == 1) || (targetCount == 3))
            AssignRetailElectricTarget(ppTarget,
                                       aEffectCheckPosition,
                                       aNearest[targetCount - 1].m_pEnemy);
    };


    static void PlayRetailElectricBall(CPlayerCharacter* pPlayer,
                                       const RwV3d* pPosition,
                                       const RwV3d* pDirection,
                                       CEnemy* pTarget)
    {
        CTracer* pTracer = (pTarget ? static_cast<CTracer*>(new CElectricBodyTracer(pTarget)) : nullptr);
        uint32 hMagic = CMagicManager::Play(MAGICID::GetNameFromID(MAGICID::ID_SHRD_ELBALL),
                                            pPosition, pDirection, pPlayer, pTracer, true);
        CMagicManager::SetSpeed(hMagic, 4.0f);
        CMagicManager::SetLive(hMagic, 3.5f);
        CMagicManager::SetDamage(hMagic, 5);
        CMagicManager::SetChangeStatus(hMagic, CHitAttackData::STATUS_KNOCK);
    };


    static void FireBossElectricVolley(CPlayerCharacter* pPlayer)
    {
        CEnemy* apTarget[GAMETYPES::PLAYERS_MAX];
        BuildRetailElectricTargetList(pPlayer, apTarget);

        RwV3d vPlayerPosition = Math::VECTOR3_ZERO;
        pPlayer->GetPosition(&vPlayerPosition);
        RwV3d vHandDirection = Math::VECTOR3_ZERO;
        pPlayer->GetBonePosition(&vHandDirection, 4, &Math::VECTOR3_ZERO);
        RwV3d vHandPosition = Math::VECTOR3_ZERO;
        Math::Vec3_Add(&vHandPosition, &vPlayerPosition, &vHandDirection);
        vHandDirection.y = 0.0f;

        RwV3d vMagicDirection = Math::VECTOR3_ZERO;
        Math::Vec3_Cross(&vMagicDirection, &vHandDirection, &Math::VECTOR3_AXIS_Y);
        Math::Vec3_Add(&vMagicDirection, &vMagicDirection, &vHandDirection);
        PlayRetailElectricBall(pPlayer, &vHandPosition, &vMagicDirection, apTarget[0]);
        Math::Vec3_Cross(&vMagicDirection, &Math::VECTOR3_AXIS_Y, &vHandDirection);
        Math::Vec3_Add(&vMagicDirection, &vMagicDirection, &vHandDirection);
        PlayRetailElectricBall(pPlayer, &vHandPosition, &vMagicDirection, apTarget[1]);

        vHandDirection = Math::VECTOR3_ZERO;
        pPlayer->GetBonePosition(&vHandDirection, 3, &Math::VECTOR3_ZERO);
        Math::Vec3_Add(&vHandPosition, &vPlayerPosition, &vHandDirection);
        vHandDirection.y = 0.0f;
        Math::Vec3_Cross(&vMagicDirection, &Math::VECTOR3_AXIS_Y, &vHandDirection);
        Math::Vec3_Add(&vMagicDirection, &vMagicDirection, &vHandDirection);
        PlayRetailElectricBall(pPlayer, &vHandPosition, &vMagicDirection, apTarget[2]);
        Math::Vec3_Cross(&vMagicDirection, &vHandDirection, &Math::VECTOR3_AXIS_Y);
        Math::Vec3_Add(&vMagicDirection, &vMagicDirection, &vHandDirection);
        PlayRetailElectricBall(pPlayer, &vHandPosition, &vMagicDirection, apTarget[3]);
    };


    static void FireBossElectricFinish(CPlayerCharacter* pPlayer)
    {
        RwV3d vDirection = Math::VECTOR3_ZERO;
        pPlayer->RotateVectorByDirection(&vDirection, &Math::VECTOR3_AXIS_Z);
        vDirection.y = 0.0f;
        const int32 aBone[] = { 4, 3 };
        for (int32 i = 0; i < COUNT_OF(aBone); ++i)
        {
            RwV3d vPosition = Math::VECTOR3_ZERO;
            pPlayer->GetBonePosition(&vPosition, aBone[i], &Math::VECTOR3_ZERO);
            RwV3d vPlayerPosition = Math::VECTOR3_ZERO;
            pPlayer->GetPosition(&vPlayerPosition);
            Math::Vec3_Add(&vPosition, &vPosition, &vPlayerPosition);
            uint32 hMagic = CMagicManager::Play(MAGICID::GetNameFromID(MAGICID::ID_SHRD_ELBALL),
                                                &vPosition, &vDirection, pPlayer, true);
            CMagicManager::SetScale(hMagic, 4.0f);
            CMagicManager::SetSpeed(hMagic, 23.0f);
            CMagicManager::SetDamage(hMagic, 12);
        };
    };


    static void FireTenguSword(CPlayerCharacter* pPlayer)
    {
        RwV3d vPosition = *pPlayer->GetModel()->GetBonePositionFromID(7);
        const float aSide[] = { 0.0f, -0.24f, 0.24f };
        for (int32 i = 0; i < COUNT_OF(aSide); ++i)
        {
            RwV3d vLocalDirection = { aSide[i], 0.0f, 1.0f };
            Math::Vec3_Normalize(&vLocalDirection, &vLocalDirection);
            RwV3d vDirection = Math::VECTOR3_ZERO;
            pPlayer->RotateVectorByDirection(&vDirection, &vLocalDirection);

            uint32 hMagic = CMagicManager::Play(MAGICID::GetNameFromID(MAGICID::ID_TENGSWORD),
                                                &vPosition, &vDirection, pPlayer, true);
            if (hMagic)
            {
                CMagicManager::SetSpeed(hMagic, 25.0f);
                CMagicManager::SetDamage(hMagic, 12);
            };
        };
        CGameSound::PlayObjectSE(pPlayer, SDCODE_SE(4360));
    };


    static void ReleaseThunder(CPlayerCharacter* pPlayer)
    {
        int32 released = 0;
        const int32 enemyMax = CGameProperty::GetEnemyMax();
        for (int32 i = 0; (i < enemyMax) && (released < 4); ++i)
        {
            CEnemy* pEnemy = CGameProperty::GetEnemy(i);
            if (!pEnemy)
                continue;

            RwV3d vPosition = Math::VECTOR3_ZERO;
            pEnemy->GetPosition(&vPosition);
            uint32 hMagic = CMagicManager::Play(MAGICID::GetNameFromID(MAGICID::ID_THUNDER),
                                                &vPosition, nullptr, pPlayer, true);
            if (hMagic)
            {
                CMagicManager::SetScale(hMagic, 1.5f);
                CMagicManager::SetDamage(hMagic, 18);
                ++released;
            };
        };

        if (!released)
        {
            RwV3d vPosition = Math::VECTOR3_ZERO;
            pPlayer->GetBodyPosition(&vPosition);
            RwV3d vOffset = { 0.0f, 0.0f, 3.0f };
            pPlayer->RotateVectorByDirection(&vOffset, &vOffset);
            Math::Vec3_Add(&vPosition, &vPosition, &vOffset);
            uint32 hMagic = CMagicManager::Play(MAGICID::GetNameFromID(MAGICID::ID_THUNDER),
                                                &vPosition, nullptr, pPlayer, true);
            if (hMagic)
                CMagicManager::SetDamage(hMagic, 18);
        };
    };


    void CFastAttackA::OnAttach(void)
    {
        PlayerStatus::CAttackA::OnAttach();
        Character().SetCharacterFlag(CHARACTERTYPES::FLAG_MOTION_SPEED_CTRL);
        Character().SetMotionSpeed(COMBO_MOTION_SPEED);
    };


    void CFastAttackA::OnDetach(void)
    {
        Character().ClearCharacterFlag(CHARACTERTYPES::FLAG_MOTION_SPEED_CTRL);
        PlayerStatus::CAttackA::OnDetach();
    };


    void CTenguAttackAA::OnAttach(void)
    {
        m_bShot = false;
        PlayerStatus::CAttackAA::OnAttach();
        Character().SetCharacterFlag(CHARACTERTYPES::FLAG_MOTION_SPEED_CTRL);
        Character().SetMotionSpeed(COMBO_MOTION_SPEED);
    };


    void CTenguAttackAA::OnDetach(void)
    {
        Character().ClearCharacterFlag(CHARACTERTYPES::FLAG_MOTION_SPEED_CTRL);
        PlayerStatus::CAttackAA::OnDetach();
    };


    void CTenguAttackAA::OnRun(void)
    {
        const float fRelease = Character().GetMotionEndTime() * 0.45f;
        if (!m_bShot &&
            (Character().TestCharacterFlag(CHARACTERTYPES::FLAG_OCCURED_TIMING) ||
             (Character().GetMotionTime() >= fRelease)))
        {
            FireTenguSword(m_pPlayerChr);
            m_bShot = true;
        };

        PlayerStatus::CAttackCommon::OnRun();
    };


    DEFINE_ENABLED_STATUS_FOR(CChargeRush, { PLAYERTYPES::STATUS_ATTACK_AA,
                                              PLAYERTYPES::STATUS_IDLE,
                                              PLAYERTYPES::STATUS_WALK,
                                              PLAYERTYPES::STATUS_RUN,
                                              PLAYERTYPES::STATUS_GUARD_READY,
                                              PLAYERTYPES::STATUS_GUARD });


    void CChargeRush::OnAttach(void)
    {
        m_step = 0;
        m_fMoveTimer = 0.0f;
        m_vVelocity = Math::VECTOR3_ZERO;
        Character().ResetVelocity();
        Character().ResetAcceleration();
        // Guard deliberately fixes character direction. Clear that lock before
        // applying the captured analog angle; otherwise SetDirection silently
        // rejects the turn and B1/B2 keep Shredder's pre-guard facing.
        Character().ClearCharacterFlag(CHARACTERTYPES::FLAG_FIXED_DIRECTION);
        Character().ChangeMotion("B1", true);
        Character().SetCharacterFlag(CHARACTERTYPES::FLAG_MOTION_SPEED_CTRL);
        Character().SetMotionSpeed(1.12f);
        // A direction held at any time during Guard is authoritative. Smart
        // targeting is only a fallback for a neutral-stick launch and may not
        // overwrite the guard-stick direction.
        float fGuardDirection = 0.0f;
        if (static_cast<CLeonardo&>(Character()).GetChargeRushDirection(&fGuardDirection))
            Character().SetDirection(fGuardDirection);
        else
        {
            FaceChargeTarget(Character(), Character().GetDirection());
            static_cast<CLeonardo&>(Character()).SetChargeRushDirection(Character().GetDirection());
        };
        PlayerStatus::CAttackCommon::OnAttach();

#if defined(TARGET_PC)
        CPCCrashReporter::Breadcrumb("PLAYABLE_ULTIMATE_SHREDDER guard_basic=charge_rush");
#endif /* defined(TARGET_PC) */
    };


    void CChargeRush::OnDetach(void)
    {
        Character().ClearCharacterFlag(CHARACTERTYPES::FLAG_MOTION_SPEED_CTRL);
        Character().ResetVelocity();
        Character().ResetAcceleration();
    };


    void CChargeRush::OnRun(void)
    {
        switch (m_step)
        {
        case 0:
            {
                float fDirection = 0.0f;
                if (static_cast<CLeonardo&>(Character()).GetChargeRushDirection(&fDirection))
                    Character().SetDirection(fDirection);
            }
            if (Character().IsMotionEnd())
            {
                Character().ChangeMotion("B2", true);
                RwV3d vLocal = { 0.0f, 0.0f, 15.0f };
                Character().RotateVectorByDirection(&m_vVelocity, &vLocal);
                m_fMoveTimer = 0.0f;
                ++m_step;
            };
            break;

        case 1:
            m_fMoveTimer += CGameProperty::GetElapsedTime();
            {
                float fDirection = 0.0f;
                if (static_cast<CLeonardo&>(Character()).GetChargeRushDirection(&fDirection))
                {
                    Character().SetDirection(fDirection);
                    RwV3d vLocal = { 0.0f, 0.0f, 15.0f };
                    Character().RotateVectorByDirection(&m_vVelocity, &vLocal);
                };
            }
            if (m_fMoveTimer > 0.08f)
                Character().SetVelocity(&m_vVelocity);
            if (Character().IsMotionEnd())
            {
                RwV3d vLocal = { 0.0f, 0.0f, 20.0f };
                Character().RotateVectorByDirection(&m_vVelocity, &vLocal);
                Character().ChangeMotion("B3", true);
                ++m_step;
            };
            break;

        case 2:
            Character().SetVelocity(&m_vVelocity);
            if (Character().IsMotionEnd())
            {
                Character().ResetVelocity();
                Character().ChangeMotion("B4", true);
                ++m_step;
            };
            break;

        default:
            if (Character().IsMotionEnd())
                StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
            break;
        };
    };


    DEFINE_ENABLED_STATUS_FOR(CBossThrow, { PLAYERTYPES::STATUS_IDLE,
                                            PLAYERTYPES::STATUS_WALK,
                                            PLAYERTYPES::STATUS_RUN,
                                            PLAYERTYPES::STATUS_GUARD_READY,
                                            PLAYERTYPES::STATUS_GUARD });


    void CBossThrow::OnAttach(void)
    {
        m_step = 0;
        m_bSendCatch = false;
        m_bThrowSuccess = false;
        Character().ResetVelocity();
        Character().ResetAcceleration();
        Character().ChangeMotion("Nage1", true);
        static_cast<CLeonardo&>(Character()).ClearBossThrow();
        PlayerStatus::CAttackCommon::OnAttach();
    };


    void CBossThrow::OnDetach(void)
    {
        if (!m_bThrowSuccess && m_bSendCatch)
            static_cast<CLeonardo&>(Character()).ReleaseBossThrow(false);
        static_cast<CLeonardo&>(Character()).ClearBossThrow();
    };


    void CBossThrow::OnRun(void)
    {
        CLeonardo& shredder = static_cast<CLeonardo&>(Character());
        switch (m_step)
        {
        case 0:
            {
                const float fConnect = Character().GetNextChainMotionConnectTime();
                if (Character().GetMotionTime() < fConnect)
                {
                    if (shredder.GetBossThrowTarget())
                    {
                        if (!m_bSendCatch)
                        {
                            if (shredder.SendBossThrowCatch())
                            {
                                m_bSendCatch = true;
                                CGameSound::PlayObjectSE(m_pPlayerChr, SDCODE_SE(4362));
                                CGameSound::PlayObjectSE(m_pPlayerChr, SDCODE_SE(8464));
                            };
                        };
                        if (m_bSendCatch)
                            shredder.SendBossThrowLift();
                    };
                }
                else if (m_bSendCatch)
                {
                    shredder.SendBossThrowLift();
                    Character().ChangeMotion("Nage2", true);
                    m_step = 2;
                }
                else
                {
                    m_step = 1;
                };
            }
            break;

        case 1:
            if (Character().IsMotionEnd())
                StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
            break;

        case 2:
            if (Character().TestCharacterFlag(CHARACTERTYPES::FLAG_OCCURED_TIMING))
            {
                shredder.ReleaseBossThrow(true);
                m_bThrowSuccess = true;
                m_bSendCatch = false;
                ++m_step;
            }
            else
            {
                shredder.SendBossThrowLift();
            };
            break;

        default:
            if (Character().IsMotionEnd())
            {
                Character().SetDirection(Character().GetDirection() - MATH_PI);
                StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
            };
            break;
        };
    };


    DEFINE_ENABLED_STATUS_FOR(CElectricAttack, { PLAYERTYPES::STATUS_ATTACK_AA,
                                                 PLAYERTYPES::STATUS_IDLE,
                                                 PLAYERTYPES::STATUS_WALK,
                                                 PLAYERTYPES::STATUS_RUN,
                                                 PLAYERTYPES::STATUS_GUARD_READY,
                                                 PLAYERTYPES::STATUS_GUARD });


    void CElectricAttack::OnAttach(void)
    {
        m_shotStep = 0;
        m_bodyEffectStep = 0;
        const int32 aHandBone[] = { 4, 3 };
        const RwV3d vHandOffset = { 0.0f, 0.3f, 0.0f };
        for (int32 i = 0; i < COUNT_OF(aHandBone); ++i)
        {
            m_aHandTracer[i].Initialize(m_pPlayerChr, aHandBone[i]);
            m_aHandTracer[i].SetOffset(&vHandOffset);
            m_aHandElectric[i].Initialize(EFFECTID::ID_SHRD_ELEND, &m_aHandTracer[i]);
            m_aHandElectric[i].SetScale(1.2f);
            m_aHandElectric[i].SetResetTime(0.1f);
        };

        m_bodyElectric.SetCharacter(m_pPlayerChr);
        m_bodyElectric.SetUpdateStepTime(0.04f);
        m_bodyElectric.SetDispType(true, true);
        m_bodyElectric.StartUpdate();
        m_bodyEffectTimer.SetAlarmTime(0.39f);
        m_bodyEffectTimer.Start();
        m_handEffectTimer.SetAlarmTime(0.8f);
        m_handEffectTimer.Start();

        Character().ResetVelocity();
        Character().ResetAcceleration();
        Character().ChangeMotion("C", true);
        CGameSound::PlayAttackSE(m_pPlayerChr);
        PlayerStatus::CAttackCommon::OnAttach();

#if defined(TARGET_PC)
        CPCCrashReporter::Breadcrumb("PLAYABLE_ULTIMATE_SHREDDER guard_shuriken=electric");
#endif /* defined(TARGET_PC) */
    };


    void CElectricAttack::OnDetach(void)
    {
        for (int32 i = 0; i < COUNT_OF(m_aHandElectric); ++i)
            m_aHandElectric[i].Stop();
        m_bodyElectric.SwitchAllEffectOn(false);
    };


    void CElectricAttack::OnRun(void)
    {
        m_handEffectTimer.Update();
        if (m_handEffectTimer.IsAlarm())
        {
            for (int32 i = 0; i < COUNT_OF(m_aHandElectric); ++i)
                m_aHandElectric[i].Start();
            m_handEffectTimer.Pause();
        };
        for (int32 i = 0; i < COUNT_OF(m_aHandElectric); ++i)
            m_aHandElectric[i].Update();

        m_bodyEffectTimer.Update();
        if (m_bodyEffectTimer.IsAlarm())
        {
            if (m_bodyEffectStep == 0)
            {
                m_bodyElectric.SetUpdateStepTime(0.248f);
                m_bodyElectric.SetDispType(false, true);
                m_bodyElectric.StartUpdate();
                m_bodyEffectTimer.SetAlarmTime(1.748f);
                ++m_bodyEffectStep;
            }
            else if (m_bodyEffectStep == 1)
            {
                m_bodyElectric.SetUpdateStepTime(0.04f);
                m_bodyElectric.SetDispType(false, false);
                m_bodyElectric.StartUpdate();
                m_bodyEffectTimer.Pause();
                ++m_bodyEffectStep;
            };
        };
        m_bodyElectric.Update();

        if (Character().TestCharacterFlag(CHARACTERTYPES::FLAG_OCCURED_TIMING))
        {
            if (m_shotStep < 2)
                FireBossElectricVolley(m_pPlayerChr);
            else if (m_shotStep == 2)
            {
                FireBossElectricFinish(m_pPlayerChr);
                m_bodyElectric.SetUpdateStepTime(0.045f);
                m_bodyElectric.SetDispType(true, false);
                m_bodyElectric.StartUpdate();
                for (int32 i = 0; i < COUNT_OF(m_aHandElectric); ++i)
                    m_aHandElectric[i].Stop();
            };
            ++m_shotStep;
        };

        PlayerStatus::CAttackCommon::OnRun();
    };


    DEFINE_ENABLED_STATUS_FOR(CFJumpAttack, { PLAYERTYPES::STATUS_JUMP,
                                              PLAYERTYPES::STATUS_JUMP_2ND,
                                              PLAYERTYPES::STATUS_AERIAL,
                                              PLAYERTYPES::STATUS_AERIAL_MOVE });


    void CFJumpAttack::OnAttach(void)
    {
        m_step = 1;
        m_bImpact = false;
        Character().SetPlayerFlag(PLAYERTYPES::FLAG_AERIAL_STATUS);
        Character().ChangeMotion("F2", true);
#if defined(TARGET_PC)
        CPCCrashReporter::Breadcrumb("PLAYABLE_ULTIMATE_SHREDDER special=F_jump");
#endif /* defined(TARGET_PC) */
    };


    void CFJumpAttack::OnDetach(void)
    {
        Character().ResetVelocity();
        Character().ResetAcceleration();
        Character().ClearPlayerFlag(PLAYERTYPES::FLAG_AERIAL_STATUS);
    };


    void CFJumpAttack::OnRun(void)
    {
        switch (m_step)
        {
        case 0:
            if (Character().IsMotionEnd())
            {
                RwV3d vVelocity = { 0.0f, 8.5f, 0.0f };
                Character().SetVelocity(&vVelocity);
                Character().SetPlayerFlag(PLAYERTYPES::FLAG_AERIAL_STATUS);
                Character().ChangeMotion("F2", true);
                ++m_step;
            };
            break;

        case 1:
            {
                RwV3d vVelocity = Math::VECTOR3_ZERO;
                Character().GetVelocity(&vVelocity);
                RwV3d vFoot = Math::VECTOR3_ZERO;
                Character().GetFootPosition(&vFoot);
                float fMapHeight = CWorldMap::GetMapHeight(&vFoot);
                if ((vVelocity.y <= 0.0f) && (vFoot.y <= (fMapHeight + 0.7f)))
                {
                    Character().ResetVelocity();
                    Character().ResetAcceleration();
                    Character().ClearPlayerFlag(PLAYERTYPES::FLAG_AERIAL_STATUS);
                    Character().ChangeMotion("F3", true);
                    ++m_step;
                };
            }
            break;

        default:
            if (!m_bImpact)
            {
                RwV3d vPosition = Math::VECTOR3_ZERO;
                Character().GetFootPosition(&vPosition);
                uint32 hMagic = CMagicManager::Play(MAGICID::GetNameFromID(MAGICID::ID_WINDPRESS),
                                                    &vPosition, nullptr, m_pPlayerChr, true);
                if (hMagic)
                {
                    CMagicManager::SetScale(hMagic, 3.0f);
                    CMagicManager::SetDamage(hMagic, 20);
                };

                // The retail visual's collision is much smaller than its
                // scaled shockwave. Register the authored-size impact too so
                // enemies and destructible boxes inside the visible ring hit.
                RwSphere hitSphere;
                hitSphere.center = vPosition;
                hitSphere.radius = 3.0f;
                CHitAttackData hitAttack;
                hitAttack.SetObject(Character().GetHandle());
                hitAttack.SetObjectPos(&vPosition);
                hitAttack.SetTarget(CHitAttackData::TARGET_ENEMY_GIMMICK);
                hitAttack.SetAntiguard(CHitAttackData::ANTIGUARD_INVALID);
                hitAttack.SetStatus(CHitAttackData::STATUS_FLYAWAY);
                hitAttack.SetFlyawayParameter(7.0f, 6.0f);
                hitAttack.SetPower(20);
                hitAttack.SetShape(CHitAttackData::SHAPE_SPHERE);
                hitAttack.SetSphere(&hitSphere);
                CHitAttackManager::RegistAttack(&hitAttack);
                m_bImpact = true;
            };
            if (Character().IsMotionEnd())
                StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
            break;
        };
    };


    DEFINE_ENABLED_STATUS_FOR(CThunderAttack, { PLAYERTYPES::STATUS_IDLE,
                                                 PLAYERTYPES::STATUS_WALK,
                                                 PLAYERTYPES::STATUS_RUN,
                                                 PLAYERTYPES::STATUS_ATTACK_B_CHARGE });


    void CThunderAttack::OnAttach(void)
    {
        m_bReleased = false;
        m_hElectric = CEffectManager::PlayTrace(EFFECTID::ID_SHRD_ELEC,
                                                new CPlayerTracer(m_pPlayerChr),
                                                &Math::VECTOR3_ZERO);
        if (m_hElectric)
            CEffectManager::SetScale(m_hElectric, 1.6f);
        Character().ResetVelocity();
        Character().ResetAcceleration();
        Character().ChangeMotion("E", true);
        PlayerStatus::CAttackCommon::OnAttach();
    };


    void CThunderAttack::OnDetach(void)
    {
        if (m_hElectric)
        {
            CEffectManager::Finish(m_hElectric);
            m_hElectric = 0;
        };
        Character().ClearCharge();
    };


    void CThunderAttack::OnRun(void)
    {
        const float fReleaseTime = Character().GetMotionEndTime() * 0.55f;
        if (!m_bReleased &&
            (Character().TestCharacterFlag(CHARACTERTYPES::FLAG_OCCURED_TIMING) ||
             (Character().GetMotionTime() >= fReleaseTime)))
        {
            ReleaseThunder(m_pPlayerChr);
            m_bReleased = true;
#if defined(TARGET_PC)
            CPCCrashReporter::Breadcrumb("PLAYABLE_ULTIMATE_SHREDDER special=thunder");
#endif /* defined(TARGET_PC) */
        };

        PlayerStatus::CAttackCommon::OnRun();
    };
}; /* namespace PlayableUltimateShredder */


CLeonardo::CLeonardo(GAMETYPES::COSTUME costume)
: CPlayerCharacter("leonardo", PLAYERID::ID_LEO, costume)
, m_bShredderVariant(false)
, m_bSwordTraceActive(false)
, m_bChargeRushDirection(false)
, m_fChargeRushDirection(0.0f)
, m_hBossThrowTarget(0)
, m_iBossThrowDamage(0)
, m_iBossThrowResult(static_cast<int32>(CHitCatchData::RESULT_INVALID))
, m_swordBoneTracer()
, m_swordTraceEffect()
{
    const bool bShredderVariant = PlayableUltimateShredder::IsRequested(costume);
    m_bShredderVariant = bShredderVariant;
    //
	//	Model parts:
	//		0 - model
	//		1 - right sword
	//		2 - left sword
    //		3 - bag
    //		4 - bag right sword handle
    //		5 - bag left sowrd handle
    //
    
    CPlayerCharacter::PARAMETER parameter = {};
    parameter.m_chrparameter.m_bToon            = true;
    parameter.m_chrparameter.m_pszModelName     = (bShredderVariant ? PlayableUltimateShredder::MODEL_NAME : "leonardo");
    parameter.m_chrparameter.m_pszMotionSetName = (bShredderVariant ? PlayableUltimateShredder::MODEL_NAME : "leonardo");
    parameter.m_feature.m_fWalkMoveSpeed        = 2.0f;
    parameter.m_feature.m_fLiftWalkMoveSpeed    = 3.6f;
    parameter.m_feature.m_fRunMoveSpeed         = 5.2f;
    parameter.m_feature.m_fDashMoveSpeed        = 16.0f;
    parameter.m_feature.m_fDashTime             = 0.2f;
    parameter.m_feature.m_fJumpInitializeSpeed  = 7.5f;
    parameter.m_feature.m_fAerialMoveSpeed      = 5.2f;
    parameter.m_feature.m_fAerialAcceleration   = 12.0f;
    parameter.m_feature.m_nKnifeAttachBoneID    = 3;

    parameter.m_pStateMachine = new CPlayerStateMachine(
        this,
        (bShredderVariant
            ? static_cast<PLAYERTYPES::STATUS>(PlayableUltimateShredder::STATUS_BOSS_MAX)
            : PLAYERTYPES::STATUS::NORMALMAX));

    CStatus::RegistDefaultForStateMachine(*parameter.m_pStateMachine);

    parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_JUMP,
        (bShredderVariant ? static_cast<CStatus*>(new PlayableUltimateShredder::CFJumpAttack)
                          : static_cast<CStatus*>(new Leonardo::CAttackJump)));
    parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_AABBC,   new Leonardo::CAttackAABBC);
    if (bShredderVariant)
    {
        parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_A,   new PlayableUltimateShredder::CFastAttackA);
        parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_AA,  new PlayableUltimateShredder::CTenguAttackAA);
        parameter.m_pStateMachine->RegistStatus(
            static_cast<PLAYERTYPES::STATUS>(PlayableUltimateShredder::STATUS_BOSS_CHARGE),
            new PlayableUltimateShredder::CChargeRush);
        parameter.m_pStateMachine->RegistStatus(
            static_cast<PLAYERTYPES::STATUS>(PlayableUltimateShredder::STATUS_BOSS_ELECTRIC),
            new PlayableUltimateShredder::CElectricAttack);
        parameter.m_pStateMachine->RegistStatus(
            static_cast<PLAYERTYPES::STATUS>(PlayableUltimateShredder::STATUS_BOSS_THROW),
            new PlayableUltimateShredder::CBossThrow);
    };
    parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_B,
        (bShredderVariant ? static_cast<CStatus*>(new PlayableUltimateShredder::CThunderAttack)
                          : static_cast<CStatus*>(new Leonardo::CAttackB)));

    Initialize(&parameter);

    if (bShredderVariant)
    {
        SetMotionAliasTable(PlayableUltimateShredder::MOTION_ALIAS, COUNT_OF(PlayableUltimateShredder::MOTION_ALIAS));
        SetEnemyAttackDataRemap(true, PlayableUltimateShredder::ATTACK_POWER_SCALE);
        SetChainConnectFallbackRatio(0.28f);

        // Match enemy090's retail sword tracer exactly, including its local
        // offset and blade direction. A point-only bone tracer placed the
        // lightning beside the sword instead of along it.
        const RwV3d vSwordOffset = { -0.3f, 0.1f, 0.0f };
        const RwV3d vSwordDirection = { -0.6f, -0.1f, 0.0f };
        m_swordBoneTracer.Initialize(this, 7);
        m_swordBoneTracer.SetOffset(&vSwordOffset);
        m_swordBoneTracer.SetDirection(&vSwordDirection);
        m_swordBoneTracer.SetEnableDirection(true);
        m_swordTraceEffect.Initialize(EFFECTID::ID_TENGSWORD, &m_swordBoneTracer);
    };

    m_pModuleMan->Include(CCircleShadowModule::New(this, 1.5f, 1.5f, false));

    if ((costume != GAMETYPES::COSTUME_SAMURAI) && !bShredderVariant)
    {
        m_pModuleMan->Include(new CBandanaModule(this,
                                                 m_pModel,
                                                 10,
                                                 &Leonardo::BANDANA_OFFSET,
                                                 CBandanaModule::BANDANACOLOR_BLUE));
    };    
};


CLeonardo::~CLeonardo(void)
{
    if (m_bSwordTraceActive)
        m_swordTraceEffect.Stop();
};


void CLeonardo::Run(void)
{
    CPlayerCharacter::Run();
    if (m_bSwordTraceActive)
        m_swordTraceEffect.Update();
};


void CLeonardo::MessageProc(int32 nMessageID, void* pParam)
{
    if (m_bShredderVariant)
    {
        if ((nMessageID == GAMEOBJECTTYPES::MESSAGEID_SLEEP) && m_bSwordTraceActive)
        {
            m_swordTraceEffect.Stop();
            m_bSwordTraceActive = false;
        }
        else if ((nMessageID == GAMEOBJECTTYPES::MESSAGEID_AWAKE) && !m_bSwordTraceActive)
        {
            m_swordTraceEffect.Start();
            m_bSwordTraceActive = true;
        };
    };

    CPlayerCharacter::MessageProc(nMessageID, pParam);
};


void CLeonardo::OnMessageAttackResult(CHitCatchData* pCatch)
{
    CPlayerCharacter::OnMessageAttackResult(pCatch);

    if (m_bShredderVariant &&
        (GetStatus() == static_cast<PLAYERTYPES::STATUS>(PlayableUltimateShredder::STATUS_BOSS_THROW)))
    {
        SetBossThrowAttack(pCatch);
    };
};


void CLeonardo::SetChargeRushDirection(float fDirection)
{
    m_bChargeRushDirection = true;
    // Preserve the guard-stick direction while allowing only a subtle target
    // correction. This assist is intentionally capped so it cannot recreate
    // the old problem where targeting overrode the player's chosen direction.
    m_fChargeRushDirection = PlayableUltimateShredder::FindChargeTargetDirection(
        *this, fDirection, MATH_DEG2RAD(8.0f));
};


void CLeonardo::ClearChargeRushDirection(void)
{
    m_bChargeRushDirection = false;
};


bool CLeonardo::GetChargeRushDirection(float* pDirection) const
{
    if (!m_bChargeRushDirection || !pDirection)
        return false;
    *pDirection = m_fChargeRushDirection;
    return true;
};


void CLeonardo::SetBossThrowAttack(CHitCatchData* pCatch)
{
    if (!pCatch || m_hBossThrowTarget)
        return;

    const CHitCatchData::RESULT result = pCatch->GetResult();
    if ((result != CHitCatchData::RESULT_THROWFRONT) &&
        (result != CHitCatchData::RESULT_THROWBACK))
        return;

    CGameObject* pObject = pCatch->GetObject();
    if (!pObject || (pObject->GetType() != GAMEOBJECTTYPE::CHARACTER))
        return;

    CCharacter* pTarget = static_cast<CCharacter*>(pObject);
    if (pTarget->GetAttackCharacterType() != CCharacter::TYPE_ENEMY)
        return;

    m_hBossThrowTarget = pObject->GetHandle();
    m_iBossThrowDamage = pCatch->GetAttack()->GetPower();
    m_iBossThrowResult = static_cast<int32>(result);
};


CCharacter* CLeonardo::GetBossThrowTarget(void) const
{
    CGameObject* pObject = CGameObjectManager::GetObject(m_hBossThrowTarget);
    if (!pObject || (pObject->GetType() != GAMEOBJECTTYPE::CHARACTER))
        return nullptr;

    CCharacter* pTarget = static_cast<CCharacter*>(pObject);
    if (pTarget->GetAttackCharacterType() != CCharacter::TYPE_ENEMY)
        return nullptr;
    return pTarget;
};


bool CLeonardo::SendBossThrowCatch(void)
{
    CCharacter* pTarget = GetBossThrowTarget();
    if (!pTarget)
        return false;

    CHitCatchData::RESULT result = static_cast<CHitCatchData::RESULT>(m_iBossThrowResult);
    CGameObjectManager::SendMessage(pTarget, CHARACTERTYPES::MESSAGEID_CATCH, &result);
    pTarget->RequestDamage(m_iBossThrowDamage);
    return true;
};


bool CLeonardo::SendBossThrowLift(void)
{
    CCharacter* pTarget = GetBossThrowTarget();
    if (!pTarget)
        return false;

    const float fMotionNow = GetMotionTime();
    SetMotionTime(fMotionNow + CGameProperty::GetElapsedTime());
    UpdateMatrices();

    CCharacter::MSG_LIFT_INFO liftInfo = {};
    const RwV3d vBoneOffset = { 0.0f, 0.3f, 0.0f };
    GetBonePosition(&liftInfo.m_vPosition, 4, &vBoneOffset);
    RwV3d vPosition = Math::VECTOR3_ZERO;
    GetPosition(&vPosition);
    Math::Vec3_Add(&liftInfo.m_vPosition, &liftInfo.m_vPosition, &vPosition);

    SetMotionTime(fMotionNow);
    UpdateMatrices();

    liftInfo.m_fDirection = GetDirection();
    liftInfo.m_iStatus = PLAYERTYPES::STATUS_LIFT;
    CGameObjectManager::SendMessage(pTarget, CHARACTERTYPES::MESSAGEID_LIFT, &liftInfo);
    return true;
};


void CLeonardo::ReleaseBossThrow(bool bThrow)
{
    CCharacter* pTarget = GetBossThrowTarget();
    if (!pTarget)
    {
        ClearBossThrow();
        return;
    };

    RwV3d vThrow = Math::VECTOR3_ZERO;
    if (bThrow)
    {
        // Ultimate Shredder sends -15 directly to a player. Enemy
        // CThrownFrontStatusObserver multiplies incoming XZ velocity by 20,
        // so -0.75 produces the same effective retail release speed of -15.
        const RwV3d vLocalThrow = { 0.0f, 0.0f, -0.75f };
        RotateVectorByDirection(&vThrow, &vLocalThrow);
        CGameObjectManager::SendMessage(pTarget, CHARACTERTYPES::MESSAGEID_THROW, &vThrow);
    }
    else
    {
        CGameObjectManager::SendMessage(pTarget, CHARACTERTYPES::MESSAGEID_MISSTHROW, &vThrow);
    };

    ClearBossThrow();
};


void CLeonardo::ClearBossThrow(void)
{
    m_hBossThrowTarget = 0;
    m_iBossThrowDamage = 0;
    m_iBossThrowResult = static_cast<int32>(CHitCatchData::RESULT_INVALID);
};
