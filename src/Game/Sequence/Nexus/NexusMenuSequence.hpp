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
    void HideFlashCarouselObjects(void) const;
    void UpdateChaosCarousel(void);
    void UpdateFrontPrizeText(void);
    void DrawFiveFlagCarousel(void) const;
    void DrawInfoOverlay(void) const;
    void PressFlashKeyRaw(bool bUnlocked);

private:
    NEXUSMENU   m_nexusmenu;
    bool        m_bChaosCarousel;
    bool        m_bInInfo;
    bool        m_bExiting;
    int32       m_iLogicalTourney;
    float       m_fDisplayAngle;
    float       m_fTargetAngle;
    float       m_fArrowPulse;
    Rt2dObject* m_pPrizeHeaderObj;
    Rt2dObject* m_apPrizeObj[4][2];
    RwTexture*  m_apTourneyFlagTex[5];
    RwTexture*  m_apTourneyLabelTex[5];
    RwTexture*  m_pArrowLeftTex;
    RwTexture*  m_pArrowRightTex;
};
