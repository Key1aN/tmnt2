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
#include "Game/System/Model/Model.hpp"
#include "Game/System/Model/ModelManager.hpp"
#include "Game/System/MotionParameter/MotionParameterManager.hpp"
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


namespace PlayableShredder
{
    static const char* MODEL_NAME = "shredder_boss";
    static const float ATTACK_POWER_SCALE = 0.65f;

    // Shredder has a deliberately small boss motion set.  Keep every player
    // state valid by mapping missing motions to the closest native animation.
    static const CCharacter::MOTIONALIAS MOTION_ALIAS[] =
    {
        { "AA", "A" }, { "AAB", "A" }, { "AAC", "A" },
        { "AABB", "A" }, { "AABC", "A" }, { "AABBB", "A" },
        { "AABBC", "A" }, { "B", "A" }, { "RunAttack", "A" },
        { "Shuriken", "A" }, { "JShuriken", "A" }, { "JAttack", "A" },
        { "J1", "Dash1" }, { "J2", "Dash2" }, { "JDouble", "Dash1" },
        { "JWall", "Dash2" }, { "J3", "Dash2" },
        { "YFrontFuttobi1", "YFront" }, { "YFrontFuttobi2", "YFront" },
        { "YFrontFuttobi3", "Yarare1" }, { "YFrontFuttobi4", "Yarare3" },
        { "YBackFuttobi1", "YBack" }, { "YBackFuttobi2", "YBack" },
        { "YWall1", "Yarare1" }, { "YWall2", "Yarare3" },
        { "Piyori", "Idle" }, { "BiriBiri", "YFront" },
        { "Nage1", "A" }, { "Nage2", "A" }, { "Nage3", "A" },
        { "NageBack", "Dash2" }, { "NageIdle", "Idle" },
        { "NageWalk", "Walk" }, { "NagerarePose", "YFront" },
        { "NagerareTag1", "YFront" }, { "NagerareTag2", "YBack" },
    };


    static bool IsRequested(GAMETYPES::COSTUME costume)
    {
#if defined(TARGET_PC)
        if ((costume != GAMETYPES::COSTUME_SHREDDER) || !CPCModFeatures::IsPlayableShredderEnabled())
            return false;

        bool bModel = CModelManager::IsModelLoaded(MODEL_NAME);
        bool bParameter = CMotionParameterManager::IsCharacterParameterLoaded(MODEL_NAME);
        CPCCrashReporter::Breadcrumb("PLAYABLE_SHREDDER requested model=%d parameter=%d",
                                     (bModel ? 1 : 0), (bParameter ? 1 : 0));
        return (bModel && bParameter);
#else /* defined(TARGET_PC) */
        (void)costume;
        return false;
#endif /* defined(TARGET_PC) */
    };


    static uint32 FireElectricBall(CPlayerCharacter* pPlayer, float fSide)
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
            CMagicManager::SetDamage(hMagic, 8);
        };
        return hMagic;
    };


    void CComboAttackAA::OnRun(void)
    {
        uint32 result = Character().CheckAttackConnect(
            static_cast<PLAYERTYPES::FLAG>(PLAYERTYPES::FLAG_REQUEST_ATTACK_MASK));

        if (result == PLAYERTYPES::FLAG_REQUEST_ATTACK_B)
            StateMachine().ChangeStatus(PLAYERTYPES::STATUS_ATTACK_AAB);
        else if (result == PLAYERTYPES::FLAG_REQUEST_ATTACK_C)
            StateMachine().ChangeStatus(PLAYERTYPES::STATUS_ATTACK_AAC);

        // Shredder's built-in finishers are always available.  Leonardo's
        // crystal-unlock requirements do not apply to this boss variant.
        PlayerStatus::CAttackCommon::OnRun();
    };


    void CComboAttackAAB::OnAttach(void)
    {
        PlayerStatus::CAttackAAB::OnAttach();

        // A-A-B is a close-range advancing claw strike.  Keep the native A
        // attack data, but give the third hit enough movement to read as a
        // separate finisher rather than a third copy of the standing slash.
        RwV3d vLocalVelocity = { 0.0f, 0.0f, 5.5f };
        RwV3d vWorldVelocity = Math::VECTOR3_ZERO;
        Character().RotateVectorByDirection(&vWorldVelocity, &vLocalVelocity);
        Character().SetVelocity(&vWorldVelocity);

#if defined(TARGET_PC)
        CPCCrashReporter::Breadcrumb("PLAYABLE_SHREDDER combo=AAB");
#endif /* defined(TARGET_PC) */
    };


    void CComboAttackAAC::OnAttach(void)
    {
        m_bShot = false;
        PlayerStatus::CAttackAAC::OnAttach();

#if defined(TARGET_PC)
        CPCCrashReporter::Breadcrumb("PLAYABLE_SHREDDER combo=AAC");
#endif /* defined(TARGET_PC) */
    };


    void CComboAttackAAC::OnRun(void)
    {
        float fReleaseTime = Character().GetMotionEndTime() * 0.28f;
        if (!m_bShot &&
            (Character().TestCharacterFlag(CHARACTERTYPES::FLAG_OCCURED_TIMING) ||
             (Character().GetMotionTime() >= fReleaseTime)))
        {
            FireElectricBall(m_pPlayerChr, -0.22f);
            FireElectricBall(m_pPlayerChr,  0.22f);
            m_bShot = true;
        };

        PlayerStatus::CAttackCommon::OnRun();
    };


    void CElectricAttack::OnAttach(void)
    {
        m_bShot = false;
        m_hElectric = CEffectManager::PlayTrace(EFFECTID::ID_SHRD_ELEC,
                                                new CPlayerTracer(m_pPlayerChr),
                                                &Math::VECTOR3_ZERO);
        if (m_hElectric)
            CEffectManager::SetScale(m_hElectric, 1.25f);
        PlayerStatus::CAttackB::OnAttach();
    };


    void CElectricAttack::OnDetach(void)
    {
        if (m_hElectric)
        {
            CEffectManager::Finish(m_hElectric);
            m_hElectric = 0;
        };
        PlayerStatus::CAttackB::OnDetach();
    };


    void CElectricAttack::OnRun(void)
    {
        // The retail boss motion can emit a timing marker before the player
        // releases the charge button.  Guarantee the playable special fires
        // after release even when that marker has already passed.
        float fReleaseTime = Character().GetMotionEndTime() * 0.18f;
        if (!m_bShot &&
            (Character().TestCharacterFlag(CHARACTERTYPES::FLAG_OCCURED_TIMING) ||
             (Character().GetMotionTime() >= fReleaseTime)))
        {
            OnDischargeWave(MAGIC_GENERIC::STEP_ONE);
        };

        PlayerStatus::CAttackB::OnRun();
    };


    void CElectricAttack::OnDischargeWave(MAGIC_GENERIC::STEP step)
    {
        (void)step;
        if (m_bShot)
            return;

        FireElectricBall(m_pPlayerChr, -0.35f);
        FireElectricBall(m_pPlayerChr,  0.35f);
        m_bShot = true;

#if defined(TARGET_PC)
        CPCCrashReporter::Breadcrumb("PLAYABLE_SHREDDER special=electric_ball");
#endif /* defined(TARGET_PC) */
    };
}; /* namespace PlayableShredder */


CLeonardo::CLeonardo(GAMETYPES::COSTUME costume)
: CPlayerCharacter("leonardo", PLAYERID::ID_LEO, costume)
, m_bShredderVariant(false)
{
    const bool bShredderVariant = PlayableShredder::IsRequested(costume);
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
    parameter.m_chrparameter.m_pszModelName     = (bShredderVariant ? PlayableShredder::MODEL_NAME : "leonardo");
    parameter.m_chrparameter.m_pszMotionSetName = (bShredderVariant ? PlayableShredder::MODEL_NAME : "leonardo");
    parameter.m_feature.m_fWalkMoveSpeed        = 2.0f;
    parameter.m_feature.m_fLiftWalkMoveSpeed    = 3.6f;
    parameter.m_feature.m_fRunMoveSpeed         = 5.2f;
    parameter.m_feature.m_fDashMoveSpeed        = 16.0f;
    parameter.m_feature.m_fDashTime             = 0.2f;
    parameter.m_feature.m_fJumpInitializeSpeed  = 7.5f;
    parameter.m_feature.m_fAerialMoveSpeed      = 5.2f;
    parameter.m_feature.m_fAerialAcceleration   = 12.0f;
    parameter.m_feature.m_nKnifeAttachBoneID    = 3;

    parameter.m_pStateMachine = new CPlayerStateMachine(this, PLAYERTYPES::STATUS::NORMALMAX);

    CStatus::RegistDefaultForStateMachine(*parameter.m_pStateMachine);

    parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_JUMP,    new Leonardo::CAttackJump);
    parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_AABBC,   new Leonardo::CAttackAABBC);
    if (bShredderVariant)
    {
        parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_AA,  new PlayableShredder::CComboAttackAA);
        parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_AAB, new PlayableShredder::CComboAttackAAB);
        parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_AAC, new PlayableShredder::CComboAttackAAC);
    };
    parameter.m_pStateMachine->RegistStatus(PLAYERTYPES::STATUS_ATTACK_B,
        (bShredderVariant ? static_cast<CStatus*>(new PlayableShredder::CElectricAttack)
                          : static_cast<CStatus*>(new Leonardo::CAttackB)));

    Initialize(&parameter);

    if (bShredderVariant)
    {
        SetMotionAliasTable(PlayableShredder::MOTION_ALIAS, COUNT_OF(PlayableShredder::MOTION_ALIAS));
        SetEnemyAttackDataRemap(true, PlayableShredder::ATTACK_POWER_SCALE);
        // The boss A motion is roughly two seconds long and has no player
        // chain marker.  An early fallback lets normal A-A-B/A-A-C tapping
        // advance before the following input overwrites the buffered A.
        SetChainConnectFallbackRatio(0.18f);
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
    ;
};


void CLeonardo::ShootingKnife(void)
{
    if (m_bShredderVariant)
    {
        PlayableShredder::FireElectricBall(this, 0.0f);
        if (!TestAttribute(PLAYERTYPES::ATTRIBUTE_INNUMERABLE_KNIFE))
            CGameProperty::Player(GetPlayerNo())->AddShurikenNum(-1);
        return;
    };

    CPlayerCharacter::ShootingKnife();
};
