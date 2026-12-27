#pragma once

#include "Game/System/2d/Anim2DBaseSequence.hpp"
#include "Game/Component/GameMain/GameTypes.hpp"


class CDialog;
class CAreaWorkPool;
struct Rt2dBrush;
struct Rt2dObject;
struct RwTexture;


class CNexusMenuSequence final : public CAnim2DSequence
{
private:
    enum NEXUSMENU
    {
        NEXUSMENU_NONE = 0,
        NEXUSMENU_KITTY_OPEN,
        NEXUSMENU_MONSTER_OPEN,
        NEXUSMENU_FOOT_COMBAT,
        NEXUSMENU_BATTLE_NEXUS,
        NEXUSMENU_ROGUE_NEXUS,
        NEXUSMENU_EXIT,
    };

public:
    static CProcess* Instance(void);

    CNexusMenuSequence(void);
    virtual ~CNexusMenuSequence(void);
    virtual bool OnAttach(const void* pParam) override;
    virtual void OnDetach(void) override;
    virtual void OnMove(bool bRet, const void* pReturnValue) override;
    virtual void OnDraw(void) const override;
    virtual void BeginFadeIn(void) override;
    void ReplaceText(void);
    void ReplaceTexture(void);
    void MessageProc(void);
    void PressFlashKeyByNexusState(GAMETYPES::NEXUSID idNexus);

private:
    void InitChaosCarousel(void);
    void ApplyFlashSlotVisual(int32 iFlashSlot, int32 iLogicalTourney);
    void SyncAllCarouselSlots(void);
    void UpdateFrontPrizeText(void);
    void PressFlashKeyRaw(bool bUnlocked);

private:
    NEXUSMENU   m_nexusmenu;
    bool        m_bChaosCarousel;
    bool        m_bSpinning;
    bool        m_bInInfo;
    bool        m_bOpeningInfo;
    bool        m_bClosingInfo;
    bool        m_bJoining;
    int32       m_iFlashSlot;
    int32       m_iLogicalTourney;
    Rt2dBrush*  m_apFlagBrush[4][16];
    int32       m_anFlagBrush[4];
    Rt2dBrush*  m_apLabelBrush[4][16];
    int32       m_anLabelBrush[4];
    Rt2dObject* m_apPrizeObj[4][2];
    RwTexture*  m_apTourneyFlagTex[5];
    RwTexture*  m_apTourneyLabelTex[5];
};
