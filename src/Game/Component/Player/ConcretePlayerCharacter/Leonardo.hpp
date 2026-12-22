#pragma once

#include "Game/Component/Player/PlayerCharacter.hpp"
#include "Game/Component/Player/PlayerStatus.hpp"
#include "Game/Component/Player/ConcretePlayerStatus/PlayerStatusAttack.hpp"
#include "Game/Component/Enemy/ConcreteAIModerator/BaseAI6034.hpp"

class CEnemy;


namespace Leonardo
{
    const RwV3d BANDANA_OFFSET                  = { 0.0f, 0.15f, 0.05f };
    const RwV3d JUMPATTACK_VELOCITY             = { 0.0f, -7.5f, 12.5f };
    const RwV3d CHARGE_ATTACK_LOCAL_POSITION    = { 0.0f, 0.145f, 1.0f };

    namespace MOTIONNAMES
    {
        static const char* ATTACK_JUMP = "JAttack";
    };
    
    class CAttackJump : public CStatus
    {
    public:
        virtual bool IsEnableChangeStatus(PLAYERTYPES::STATUS status) override;
        virtual void OnAttach(void) override;
        virtual void OnDetach(void) override;
        virtual void OnRun(void) override;
    };

    class CAttackAABBC : public PlayerStatus::CAttackAABBC
    {
    public:
        virtual void OnDischargeWave(void) override;
    };

    class CAttackB : public PlayerStatus::CAttackB
    {
    public:
        virtual void OnDischargeWave(MAGIC_GENERIC::STEP step) override;
    };
}; /* namespace Leonardo */


namespace PlayableUltimateShredder
{
    enum STATUS
    {
        STATUS_BOSS_CHARGE = PLAYERTYPES::NORMALMAX,
        STATUS_BOSS_ELECTRIC,
        STATUS_BOSS_JUMP,
        STATUS_BOSS_THROW,
        STATUS_BOSS_MAX,
    };

    class CPlayerSwordTracer final : public Utils6034::ITracer
    {
    public:
        CPlayerSwordTracer(void);
        virtual const RwV3d& GetPosition(void) const override;
        virtual const RwV3d& GetDirection(void) const override;
        virtual void OnUpdate(void) override;
        void Initialize(CPlayerCharacter* pPlayer, int32 boneId);
        void SetOffset(const RwV3d* pOffset);
        void SetDirection(const RwV3d* pDirection);

    private:
        CPlayerCharacter* m_pPlayer;
        int32 m_boneId;
        RwV3d m_offset;
        RwV3d m_localDirection;
        RwV3d m_position;
        RwV3d m_direction;
    };

    class CFastAttackA : public PlayerStatus::CAttackA
    {
    public:
        virtual void OnAttach(void) override;
        virtual void OnDetach(void) override;
    };

    class CTenguAttackAA : public PlayerStatus::CAttackAA
    {
    public:
        virtual void OnAttach(void) override;
        virtual void OnDetach(void) override;
        virtual void OnRun(void) override;

    private:
        bool m_bShot;
    };

    class CChargeRush : public PlayerStatus::CAttackCommon
    {
    public:
        virtual bool IsEnableChangeStatus(PLAYERTYPES::STATUS status) override;
        virtual void OnAttach(void) override;
        virtual void OnDetach(void) override;
        virtual void OnRun(void) override;

    private:
        int32 m_step;
        float m_fMoveTimer;
        RwV3d m_vVelocity;
    };

    class CBossThrow : public PlayerStatus::CAttackCommon
    {
    public:
        virtual bool IsEnableChangeStatus(PLAYERTYPES::STATUS status) override;
        virtual void OnAttach(void) override;
        virtual void OnDetach(void) override;
        virtual void OnRun(void) override;

    private:
        int32 m_step;
        bool m_bSendCatch;
        bool m_bThrowSuccess;
    };

    class CElectricAttack : public PlayerStatus::CAttackCommon
    {
    public:
        virtual bool IsEnableChangeStatus(PLAYERTYPES::STATUS status) override;
        virtual void OnAttach(void) override;
        virtual void OnDetach(void) override;
        virtual void OnRun(void) override;

    private:
        int32 m_shotStep;
        int32 m_bodyEffectStep;
        Utils6034::CBodyElecEffectManager m_bodyElectric;
        Utils6034::CTraceEffect m_aHandElectric[2];
        Utils6034::CBoneTracer m_aHandTracer[2];
        Utils6034::CFixTimer m_bodyEffectTimer;
        Utils6034::CFixTimer m_handEffectTimer;
    };

    class CFJumpAttack : public CStatus
    {
    public:
        virtual bool IsEnableChangeStatus(PLAYERTYPES::STATUS status) override;
        virtual void OnAttach(void) override;
        virtual void OnDetach(void) override;
        virtual void OnRun(void) override;

    private:
        int32 m_step;
        bool m_bImpact;
    };

    class CThunderAttack : public PlayerStatus::CAttackCommon
    {
    public:
        virtual bool IsEnableChangeStatus(PLAYERTYPES::STATUS status) override;
        virtual void OnAttach(void) override;
        virtual void OnDetach(void) override;
        virtual void OnRun(void) override;

    private:
        bool m_bReleased;
        uint32 m_hElectric;
    };
}; /* namespace PlayableUltimateShredder */


class CLeonardo : public CPlayerCharacter
{
public:
    CLeonardo(GAMETYPES::COSTUME costume);
    virtual ~CLeonardo(void);
    virtual void Run(void) override;
    virtual void MessageProc(int32 nMessageID, void* pParam) override;
    virtual void OnMessageAttackResult(CHitCatchData* pCatch) override;

    bool IsShredderVariant(void) const { return m_bShredderVariant; };
    void SetChargeRushDirection(float fDirection);
    void ClearChargeRushDirection(void);
    bool GetChargeRushDirection(float* pDirection) const;
    void SetBossThrowAttack(CHitCatchData* pCatch);
    CCharacter* GetBossThrowTarget(void) const;
    bool SendBossThrowCatch(void);
    bool SendBossThrowLift(void);
    void ReleaseBossThrow(bool bThrow);
    void ClearBossThrow(void);

private:
    bool m_bShredderVariant;
    bool m_bSwordTraceActive;
    bool m_bChargeRushDirection;
    float m_fChargeRushDirection;
    uint32 m_hBossThrowTarget;
    int32 m_iBossThrowDamage;
    int32 m_iBossThrowResult;
    PlayableUltimateShredder::CPlayerSwordTracer m_swordBoneTracer;
    Utils6034::CTraceEffect m_swordTraceEffect;
};
