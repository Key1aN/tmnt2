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
#include "Game/Component/Enemy/EnemyCharacter.hpp"
#include "Game/Component/Enemy/CharacterCompositor.hpp"
#include "Game/Component/Enemy/EnemyTracer.hpp"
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
    static const float NAGE_COOLDOWN = 10.0f;
    static const float NAGE_CATCH_START = 0.4333f;
    static const float NAGE_RELEASE_TIME = 0.5f;
    static const int32 NAGE_DAMAGE = 20;
    static const float SHURIKEN_LIFE = 9.0f;
    static const float SHURIKEN_AIM_RANGE = 35.0f;
    static const float SHURIKEN_AIM_ANGLE = MATH_DEG2RAD(45.0f);


    static CEnemy* FindBossNageTarget(CPlayerCharacter& chr)
    {
        RwV3d* pHand = chr.GetModel()->GetBonePositionFromID(4);
        if (!pHand)
            return nullptr;

        const float fRangeSq = 1.8f * 1.8f;
        float fBestSq = fRangeSq;
        CEnemy* pBest = nullptr;

        for (int32 i = 0; i < CGameProperty::GetEnemyMax(); ++i)
        {
            CEnemy* pEnemy = CGameProperty::GetEnemy(i);
            if (!pEnemy || (pEnemy->GetHP() <= 0) || !pEnemy->Character().IsRunning())
                continue;

            // Ordinary enemies arrive through LiftInfo and the retail catch
            // collision. This authored-timing fallback is reserved for bosses,
            // including bosses which happen to expose a CAUGHT observer but
            // reject the retail throw result in their damage rules.
            if ((pEnemy->GetID() < ENEMYID::BOSSBEGIN) ||
                (pEnemy->GetID() >= ENEMYID::BOSSEND))
                continue;

            RwV3d vTarget = Math::VECTOR3_ZERO;
            pEnemy->Character().GetBodyPosition(&vTarget);
            RwV3d vDistance = Math::VECTOR3_ZERO;
            Math::Vec3_Sub(&vDistance, &vTarget, pHand);
            const float fSq = Math::Vec3_Dot(&vDistance, &vDistance);
            if ((fSq >= fBestSq) || (fSq < 0.01f))
                continue;

            fBestSq = fSq;
            pBest = pEnemy;
        };

        return pBest;
    };


    static bool GetShurikenAimDirection(CPlayerCharacter& chr,
                                         const RwV3d& vOrigin,
                                         RwV3d* pDirection)
    {
        RwV3d vForward = Math::VECTOR3_AXIS_Z;
        chr.RotateVectorByDirection(&vForward, &vForward);

        const float fMinDot = std::cos(SHURIKEN_AIM_ANGLE);
        float fBestScore = 1000000.0f;
        bool bFound = false;

        for (int32 i = 0; i < CGameProperty::GetEnemyMax(); ++i)
        {
            CEnemy* pEnemy = CGameProperty::GetEnemy(i);
            if (!pEnemy || (pEnemy->GetHP() <= 0) || !pEnemy->Character().IsRunning())
                continue;

            RwV3d vTarget = Math::VECTOR3_ZERO;
            pEnemy->Character().GetBodyPosition(&vTarget);

            RwV3d vToTarget = Math::VECTOR3_ZERO;
            Math::Vec3_Sub(&vToTarget, &vTarget, &vOrigin);
            const float fDistance = Math::Vec3_Length(&vToTarget);
            if ((fDistance <= 0.01f) || (fDistance > SHURIKEN_AIM_RANGE))
                continue;

            Math::Vec3_Scale(&vToTarget, &vToTarget, 1.0f / fDistance);
            const float fDot = Math::Vec3_Dot(&vForward, &vToTarget);
            if (fDot < fMinDot)
                continue;

            // Favour what the player is aiming at, then the closer target.
            const float fScore = ((1.0f - fDot) * 40.0f) + (fDistance * 0.025f);
            if (fScore < fBestScore)
            {
                fBestScore = fScore;
                *pDirection = vToTarget;
                bFound = true;
            };
        };

        if (!bFound)
            *pDirection = vForward;
        return bFound;
    };


    static void FaceChargeTarget(CPlayerCharacter& chr, float fReferenceDirection)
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

        if (bFound)
            chr.SetDirection(fBestDirection);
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
        { "Nage3", "Nage2" }, { "NageBack", "Nage2" },
        { "NageIdle", "Idle" }, { "NageWalk", "Walk" },
        { "NagerarePose", "YFront" }, { "NagerareTag1", "YFront" },
        { "NagerareTag2", "YBack" },
    };


    class CPlayerBoneTracer final : public CTracer
    {
    public:
        CPlayerBoneTracer(CPlayerCharacter* pPlayer, int32 boneId)
        : m_pPlayer(pPlayer), m_boneId(boneId) {};
        virtual float GetDirection(void) override { return m_pPlayer->GetDirection(); };
        virtual void GetPosition(RwV3d* pPosition) override
        {
            *pPosition = *m_pPlayer->GetModel()->GetBonePositionFromID(m_boneId);
        };

    private:
        CPlayerCharacter* m_pPlayer;
        int32 m_boneId;
    };


    static bool IsRequested(GAMETYPES::COSTUME costume)
    {
#if defined(TARGET_PC)
        if ((costume != GAMETYPES::COSTUME_SHREDDER) || !CPCModFeatures::IsPlayableShredderEnabled())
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


    static uint32 FireElectricBall(CPlayerCharacter* pPlayer, float fSide, int32 damage = 10)
    {
        RwV3d vPosition = Math::VECTOR3_ZERO;
        pPlayer->GetBodyPosition(&vPosition);

        RwV3d vOffset = { fSide, 0.2f, 0.65f };
        RwV3d vWorldOffset = Math::VECTOR3_ZERO;
        pPlayer->RotateVectorByDirection(&vWorldOffset, &vOffset);
        Math::Vec3_Add(&vPosition, &vPosition, &vWorldOffset);

        RwV3d vDirection = Math::VECTOR3_AXIS_Z;
        pPlayer->RotateVectorByDirection(&vDirection, &vDirection);
        vDirection.y = 0.0f;

        uint32 hMagic = CMagicManager::Play(MAGICID::GetNameFromID(MAGICID::ID_SHRD_ELBALL),
                                            &vPosition, &vDirection, pPlayer, true);
        if (hMagic)
        {
            CMagicManager::SetScale(hMagic, 2.2f);
            CMagicManager::SetSpeed(hMagic, 18.0f);
            CMagicManager::SetDamage(hMagic, damage);
        };
        return hMagic;
    };


    static uint32 FireElectricBallAt(CPlayerCharacter* pPlayer,
                                     const RwV3d& vPosition,
                                     const RwV3d& vDirection,
                                     CTracer* pTarget,
                                     float fSpeed,
                                     float fLive,
                                     int32 damage,
                                     float fScale = 1.0f)
    {
        uint32 hMagic = CMagicManager::Play(MAGICID::GetNameFromID(MAGICID::ID_SHRD_ELBALL),
                                            &vPosition, &vDirection, pPlayer, pTarget, true);
        if (hMagic)
        {
            CMagicManager::SetSpeed(hMagic, fSpeed);
            CMagicManager::SetLive(hMagic, fLive);
            CMagicManager::SetDamage(hMagic, damage);
            CMagicManager::SetChangeStatus(hMagic, CHitAttackData::STATUS_KNOCK);
            CMagicManager::SetScale(hMagic, fScale);
        };
        return hMagic;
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
                static_cast<CCharacterCompositor*>(pObject)->GetBodyPosition(pPosition);
        };

    private:
        uint32 m_hCharacter;
    };


    static CTracer* MakeElectricTarget(int32 targetOffset)
    {
        const int32 enemyMax = CGameProperty::GetEnemyMax();
        if (enemyMax <= 0)
            return nullptr;

        for (int32 step = 0; step < enemyMax; ++step)
        {
            const int32 index = (targetOffset + step) % enemyMax;
            CEnemy* pEnemy = CGameProperty::GetEnemy(index);
            if (pEnemy && (pEnemy->GetHP() > 0) && pEnemy->Character().IsRunning())
                return new CElectricBodyTracer(pEnemy);
        };

        return nullptr;
    };


    // The retail C attack emits four slow homing-looking blobs from both hands
    // on each of its first two timing marks. Preserve that visible spread while
    // keeping the playable instances player-owned for correct damage routing.
    static void FireBossElectricVolley(CPlayerCharacter* pPlayer)
    {
        const RwV3d vForwardLocal = { 0.0f, 0.0f, 1.0f };
        RwV3d vForward = Math::VECTOR3_ZERO;
        pPlayer->RotateVectorByDirection(&vForward, &vForwardLocal);

        RwV3d vLeft = Math::VECTOR3_ZERO;
        Math::Vec3_Cross(&vLeft, &Math::VECTOR3_AXIS_Y, &vForward);

        const int32 aBone[] = { 4, 4, 3, 3 };
        const float aSide[] = { 0.75f, -0.75f, 0.75f, -0.75f };
        for (int32 i = 0; i < COUNT_OF(aBone); ++i)
        {
            RwV3d vPosition = *pPlayer->GetModel()->GetBonePositionFromID(aBone[i]);
            RwV3d vSide = Math::VECTOR3_ZERO;
            Math::Vec3_Scale(&vSide, &vLeft, aSide[i]);
            RwV3d vDirection = Math::VECTOR3_ZERO;
            Math::Vec3_Add(&vDirection, &vForward, &vSide);
            Math::Vec3_Normalize(&vDirection, &vDirection);
            // A slightly larger collision sphere plus a longer lifetime makes
            // the small retail blobs reach and damage the enemy they visibly
            // track instead of expiring or slipping past its feet.
            FireElectricBallAt(pPlayer, vPosition, vDirection, MakeElectricTarget(i), 6.0f, 6.0f, 7, 1.35f);
        };
    };


    static void FireBossElectricFinish(CPlayerCharacter* pPlayer)
    {
        const RwV3d vForwardLocal = { 0.0f, 0.0f, 1.0f };
        RwV3d vForward = Math::VECTOR3_ZERO;
        pPlayer->RotateVectorByDirection(&vForward, &vForwardLocal);
        const int32 aBone[] = { 4, 3 };
        for (int32 i = 0; i < COUNT_OF(aBone); ++i)
        {
            RwV3d vPosition = *pPlayer->GetModel()->GetBonePositionFromID(aBone[i]);
            FireElectricBallAt(pPlayer, vPosition, vForward, nullptr, 23.0f, 3.5f, 12, 4.0f);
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


    DEFINE_ENABLED_STATUS_FOR(CShurikenThrow, { PLAYERTYPES::STATUS_IDLE,
                                                 PLAYERTYPES::STATUS_WALK,
                                                 PLAYERTYPES::STATUS_RUN,
                                                 PLAYERTYPES::STATUS_ATTACK_KNIFE });


    void CShurikenThrow::OnAttach(void)
    {
        m_bShot = false;
        Character().ResetAcceleration();
        Character().ResetVelocity();
        Character().ChangeMotion("C", true);
        Character().SetPlayerFlag(PLAYERTYPES::FLAG_DISABLE_THROW_KNIFE);
    };


    void CShurikenThrow::OnDetach(void)
    {
        Character().ClearPlayerFlag(PLAYERTYPES::FLAG_DISABLE_THROW_KNIFE);
    };


    void CShurikenThrow::OnRun(void)
    {
        const float fRelease = Character().GetMotionEndTime() * 0.2f;
        if (!m_bShot && (Character().GetMotionTime() >= fRelease))
        {
            CGameSound::PlayObjectSE(m_pPlayerChr, SDCODE_SE(0x1020));
            Character().ShootingKnife();
            Character().ClearPlayerFlag(PLAYERTYPES::FLAG_DISABLE_THROW_KNIFE);
            m_bShot = true;
        };

        if (Character().IsMotionEnd())
            StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
    };


    void CShredderLiftChallenge::OnAttach(void)
    {
        m_bBossCaught = false;
        PlayerStatus::CLiftChallenge::OnAttach();
    };


    void CShredderLiftChallenge::OnDetach(void)
    {
        if (m_bBossCaught &&
            (StateMachine().CurrentStatus() != static_cast<PLAYERTYPES::STATUS>(STATUS_BOSS_THROW)))
        {
            static_cast<CLeonardo&>(Character()).ReleaseBossNageTarget(false);
        };
        PlayerStatus::CLiftChallenge::OnDetach();
    };


    void CShredderLiftChallenge::OnRun(void)
    {
        if (Character().LiftInfo().m_bLiftSuccess)
        {
            CGameObject* pObject = CGameObjectManager::GetObject(Character().LiftInfo().m_szLiftObjectName);
            if (!m_bBossCaught && pObject && (pObject->GetType() == GAMEOBJECTTYPE::ENEMY))
            {
                CEnemy* pEnemy = static_cast<CEnemy*>(pObject);
                CLeonardo& shredder = static_cast<CLeonardo&>(Character());
                if (shredder.BeginBossNage(pEnemy))
                {
                    if (pEnemy->Character().StatusSubject().IsContained(ENEMYTYPES::STATUS_CAUGHT))
                    {
                        CHitCatchData::RESULT result = static_cast<CHitCatchData::RESULT>(Character().LiftInfo().m_iStatus);
                        CGameObjectManager::SendMessage(pEnemy, CHARACTERTYPES::MESSAGEID_CATCH, &result);
                    };
                    m_bBossCaught = true;
                    Character().LiftInfo().m_bLiftSuccess = false;
                };
            };
        };

        CLeonardo& shredder = static_cast<CLeonardo&>(Character());
        const float fConnectTime = Character().GetNextChainMotionConnectTime();
        if (!m_bBossCaught &&
            (Character().GetMotionTime() < fConnectTime) &&
            (Character().GetMotionTime() >= NAGE_CATCH_START))
        {
            CEnemy* pBoss = FindBossNageTarget(Character());
            if (pBoss && shredder.BeginBossNage(pBoss))
                m_bBossCaught = true;
        };

        // Bosses without retail CAUGHT/LIFTED states are carried explicitly
        // during Nage1. Nage2 is entered only after this hand carry exists.
        if (m_bBossCaught && !shredder.MoveBossNageTargetToHand())
        {
            m_bBossCaught = false;
            StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
            return;
        };

        if (m_bBossCaught && (Character().GetMotionTime() >= fConnectTime))
        {
            // This is the boss observer's exact Nage1 -> Nage2 chain point.
            m_bBossCaught = false;
            StateMachine().ChangeStatus(static_cast<PLAYERTYPES::STATUS>(STATUS_BOSS_THROW));
            return;
        };

        if (!m_bBossCaught && Character().IsMotionEnd())
            StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
    };


    DEFINE_ENABLED_STATUS_FOR(CBossThrowImpact, { PLAYERTYPES::STATUS_LIFT_CHALLENGE });


    void CBossThrowImpact::OnAttach(void)
    {
        m_bImpact = false;
        Character().ResetAcceleration();
        Character().ResetVelocity();
        Character().ChangeMotion("Nage2", true);
    };


    void CBossThrowImpact::OnDetach(void)
    {
        static_cast<CLeonardo&>(Character()).ReleaseBossNageTarget(false);
    };


    void CBossThrowImpact::OnRun(void)
    {
        CLeonardo& shredder = static_cast<CLeonardo&>(Character());
        CEnemy* pTarget = shredder.GetBossNageTarget();
        if (!pTarget)
        {
            StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
            return;
        };

        if (!m_bImpact && !shredder.MoveBossNageTargetToHand())
        {
            StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
            return;
        };

        if (!m_bImpact &&
            (Character().TestCharacterFlag(CHARACTERTYPES::FLAG_OCCURED_TIMING) ||
             (Character().GetMotionTime() >= NAGE_RELEASE_TIME)))
        {
            shredder.ReleaseBossNageTarget(true);
            m_bImpact = true;
        };

        if (Character().IsMotionEnd())
        {
            if (m_bImpact)
                Character().SetDirection(Character().GetDirection() - MATH_PI);
            StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
        };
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
        Character().ChangeMotion("B1", true);
        Character().SetCharacterFlag(CHARACTERTYPES::FLAG_MOTION_SPEED_CTRL);
        Character().SetMotionSpeed(1.12f);
        // StartBossMove has already applied the guard-time stick direction.
        // Assist toward an enemy near that direction, then commit to it.
        FaceChargeTarget(Character(), Character().GetDirection());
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


    DEFINE_ENABLED_STATUS_FOR(CElectricAttack, { PLAYERTYPES::STATUS_ATTACK_AA,
                                                 PLAYERTYPES::STATUS_IDLE,
                                                 PLAYERTYPES::STATUS_WALK,
                                                 PLAYERTYPES::STATUS_RUN,
                                                 PLAYERTYPES::STATUS_GUARD_READY,
                                                 PLAYERTYPES::STATUS_GUARD });


    void CElectricAttack::OnAttach(void)
    {
        m_shotStep = 0;
        m_ahElectric[0] = CEffectManager::PlayTrace(EFFECTID::ID_SHRD_ELEC,
                                                   new CPlayerTracer(m_pPlayerChr),
                                                   &Math::VECTOR3_ZERO);
        const int32 aHandBone[] = { 4, 3 };
        const RwV3d vHandOffset = { 0.0f, 0.3f, 0.0f };
        for (int32 i = 0; i < COUNT_OF(aHandBone); ++i)
        {
            m_ahElectric[i + 1] = CEffectManager::PlayTrace(EFFECTID::ID_SHRD_ELEND,
                new CPlayerBoneTracer(m_pPlayerChr, aHandBone[i]), &vHandOffset);
            if (m_ahElectric[i + 1])
                CEffectManager::SetScale(m_ahElectric[i + 1], 1.2f);
        };
        Character().ResetVelocity();
        Character().ResetAcceleration();
        Character().ChangeMotion("C", true);
        PlayerStatus::CAttackCommon::OnAttach();

#if defined(TARGET_PC)
        CPCCrashReporter::Breadcrumb("PLAYABLE_ULTIMATE_SHREDDER guard_shuriken=electric");
#endif /* defined(TARGET_PC) */
    };


    void CElectricAttack::OnDetach(void)
    {
        for (int32 i = 0; i < COUNT_OF(m_ahElectric); ++i)
        {
            if (m_ahElectric[i])
                CEffectManager::Finish(m_ahElectric[i]);
            m_ahElectric[i] = 0;
        };
    };


    void CElectricAttack::OnRun(void)
    {
        if (Character().TestCharacterFlag(CHARACTERTYPES::FLAG_OCCURED_TIMING))
        {
            if (m_shotStep < 2)
                FireBossElectricVolley(m_pPlayerChr);
            else if (m_shotStep == 2)
                FireBossElectricFinish(m_pPlayerChr);
            ++m_shotStep;
        };

        PlayerStatus::CAttackCommon::OnRun();
    };


    DEFINE_ENABLED_STATUS_FOR(CFJumpAttack, { PLAYERTYPES::STATUS_IDLE,
                                              PLAYERTYPES::STATUS_WALK,
                                              PLAYERTYPES::STATUS_RUN,
                                              PLAYERTYPES::STATUS_GUARD_READY,
                                              PLAYERTYPES::STATUS_GUARD });


    void CFJumpAttack::OnAttach(void)
    {
        m_step = 0;
        m_bImpact = false;
        Character().ResetVelocity();
        Character().ResetAcceleration();
        Character().ChangeMotion("F1", true);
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
                    CMagicManager::SetScale(hMagic, 3.0f);
                m_bImpact = true;
            };
            if (Character().IsMotionEnd())
                StateMachine().ChangeStatus(PLAYERTYPES::STATUS_IDLE);
            break;
        };
    };


    DEFINE_ENABLED_STATUS_FOR(CThunderAttack, { PLAYERTYPES::STATUS_ATTACK_B_CHARGE });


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
, m_fNageCooldown(0.0f)
, m_hBossNageTarget(0)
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

    parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_JUMP,    new Leonardo::CAttackJump);
    parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_AABBC,   new Leonardo::CAttackAABBC);
    if (bShredderVariant)
    {
        parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_A,   new PlayableUltimateShredder::CFastAttackA);
        parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_AA,  new PlayableUltimateShredder::CTenguAttackAA);
        parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_KNIFE, new PlayableUltimateShredder::CShurikenThrow);
        parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_LIFT_CHALLENGE, new PlayableUltimateShredder::CShredderLiftChallenge);
        parameter.m_pStateMachine->RegistStatus(
            static_cast<PLAYERTYPES::STATUS>(PlayableUltimateShredder::STATUS_BOSS_CHARGE),
            new PlayableUltimateShredder::CChargeRush);
        parameter.m_pStateMachine->RegistStatus(
            static_cast<PLAYERTYPES::STATUS>(PlayableUltimateShredder::STATUS_BOSS_ELECTRIC),
            new PlayableUltimateShredder::CElectricAttack);
        parameter.m_pStateMachine->RegistStatus(
            static_cast<PLAYERTYPES::STATUS>(PlayableUltimateShredder::STATUS_BOSS_JUMP),
            new PlayableUltimateShredder::CFJumpAttack);
        parameter.m_pStateMachine->RegistStatus(
            static_cast<PLAYERTYPES::STATUS>(PlayableUltimateShredder::STATUS_BOSS_THROW),
            new PlayableUltimateShredder::CBossThrowImpact);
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
    ReleaseBossNageTarget(false);
};


void CLeonardo::Run(void)
{
    CPlayerCharacter::Run();
    if (m_fNageCooldown > 0.0f)
        m_fNageCooldown = std::max(0.0f, m_fNageCooldown - CGameProperty::GetElapsedTime());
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
            ReleaseBossNageTarget(false);
        }
        else if ((nMessageID == GAMEOBJECTTYPES::MESSAGEID_AWAKE) && !m_bSwordTraceActive)
        {
            m_swordTraceEffect.Start();
            m_bSwordTraceActive = true;
        };
    };

    CPlayerCharacter::MessageProc(nMessageID, pParam);
};


void CLeonardo::StartNageCooldown(void)
{
    m_fNageCooldown = PlayableUltimateShredder::NAGE_COOLDOWN;
};


bool CLeonardo::BeginBossNage(CEnemy* pEnemy)
{
    if (!pEnemy || !IsNageReady())
        return false;

    m_hBossNageTarget = pEnemy->GetHandle();
    pEnemy->StopAI();
    pEnemy->Character().Compositor().SetCharacterFlag(CHARACTERTYPES::FLAG_CANCEL_GRAVITY);
    pEnemy->Character().Compositor().RequestDamage(PlayableUltimateShredder::NAGE_DAMAGE);
    CGameSound::PlayObjectSE(this, SDCODE_SE(4362));
    CGameSound::PlayObjectSE(this, SDCODE_SE(8464));
    StartNageCooldown();
    return true;
};


bool CLeonardo::MoveBossNageTargetToHand(void)
{
    CEnemy* pEnemy = GetBossNageTarget();
    if (!pEnemy || (pEnemy->GetHP() <= 0))
        return false;

    RwV3d* pHand = GetModel()->GetBonePositionFromID(4);
    if (!pHand)
        return false;

    RwV3d vLift = *pHand;
    vLift.y += 0.3f;
    pEnemy->Character().SetDirection(GetDirection());
    pEnemy->Character().SetPosition(&vLift);
    pEnemy->Character().Compositor().ResetVelocity();
    return true;
};


CEnemy* CLeonardo::GetBossNageTarget(void) const
{
    CGameObject* pObject = CGameObjectManager::GetObject(m_hBossNageTarget);
    if (!pObject || (pObject->GetType() != GAMEOBJECTTYPE::ENEMY))
        return nullptr;
    return static_cast<CEnemy*>(pObject);
};


void CLeonardo::ReleaseBossNageTarget(bool bThrow)
{
    CEnemy* pEnemy = GetBossNageTarget();
    m_hBossNageTarget = 0;
    if (!pEnemy)
        return;

    CCharacterCompositor& target = pEnemy->Character().Compositor();
    target.ClearCharacterFlag(CHARACTERTYPES::FLAG_CANCEL_GRAVITY);
    if (bThrow)
    {
        // Ultimate Shredder's retail throw vector. Nage2 is authored around
        // this local backwards vector, which visually launches the victim
        // forward as the boss completes the turn.
        RwV3d vThrow = { 0.0f, 0.0f, -15.0f };
        RotateVectorByDirection(&vThrow, &vThrow);
        if (pEnemy->Character().StatusSubject().IsContained(ENEMYTYPES::STATUS_THROWN_FRONT))
            CGameObjectManager::SendMessage(pEnemy, CHARACTERTYPES::MESSAGEID_THROW, &vThrow);
        else
            target.SetVelocity(&vThrow);
    }
    else if (pEnemy->Character().StatusSubject().IsContained(ENEMYTYPES::STATUS_THROWN_FRONT))
    {
        RwV3d vRelease = Math::VECTOR3_ZERO;
        CGameObjectManager::SendMessage(pEnemy, CHARACTERTYPES::MESSAGEID_MISSTHROW, &vRelease);
    };
    pEnemy->StartAI();
};


void CLeonardo::ShootingKnife(void)
{
    // Triangle remains the normal shuriken. Boss C is Guard + Triangle and is
    // intercepted by CLeonardoManipulator before this status starts.
    if (!m_bShredderVariant)
    {
        CPlayerCharacter::ShootingKnife();
        return;
    };

    RwV3d vPosition = *GetModel()->GetBonePositionFromID(Feature().m_nKnifeAttachBoneID);
    RwV3d vPlayerPosition = Math::VECTOR3_ZERO;
    GetPosition(&vPlayerPosition);
    RwV3d vLocal = Math::VECTOR3_ZERO;
    Math::Vec3_Sub(&vLocal, &vPosition, &vPlayerPosition);
    const float fY = vLocal.y;
    vLocal.y = 0.0f;
    const float fLength = Math::Vec3_Length(&vLocal);
    if (fLength > 0.6f)
    {
        vLocal.x *= 0.5f / fLength;
        vLocal.z *= 0.5f / fLength;
        vLocal.y = fY;
        Math::Vec3_Add(&vPosition, &vLocal, &vPlayerPosition);
    };

    RwV3d vDirection = Math::VECTOR3_ZERO;
    PlayableUltimateShredder::GetShurikenAimDirection(*this, vPosition, &vDirection);
    CShotManager::Shot(SHOTID::ID_KNIFE_PLAYER,
                       &vPosition,
                       &vDirection,
                       this,
                       MATH_DEG2RAD(8.0f),
                       PlayableUltimateShredder::SHURIKEN_LIFE);

    if (!TestAttribute(PLAYERTYPES::ATTRIBUTE_INNUMERABLE_KNIFE))
        CGameProperty::Player(GetPlayerNo())->AddShurikenNum(-1);
};
