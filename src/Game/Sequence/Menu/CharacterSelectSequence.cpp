#include "CharacterSelectSequence.hpp"

#if defined(TARGET_PC)
#include "System/PC/PCModFeatures.hpp"
#endif /* defined(TARGET_PC) */

#include "Game/Component/GameData/GameData.hpp"
#include "Game/Component/GameMain/GameTypes.hpp"
#include "Game/Component/Player/PlayerID.hpp"
#include "Game/System/2d/Animation2D.hpp"
#include "Game/System/2d/GameFont.hpp"
#include "Game/System/DataLoader/DataLoader.hpp"
#include "Game/System/Misc/ControllerMisc.hpp"
#include "Game/System/Misc/ScreenFade.hpp"
#include "Game/System/Misc/RenderStateManager.hpp"
#include "Game/System/Misc/Timeout.hpp"
#include "Game/System/Sound/GameSound.hpp"
#include "Game/System/Text/GameText.hpp"
#include "Game/System/Texture/TextureManager.hpp"
#include "Game/ProcessList.hpp"
#include "System/Common/Controller.hpp"
#include "System/Common/Sprite.hpp"
#include "System/Common/Screen.hpp"
#include "System/Common/System2D.hpp"
#include "System/Common/RenderState.hpp"
#include "System/Common/TextData.hpp"


class CPlayerSelectWorkPool
{
private:
    struct PLAYERINFO
    {
        enum STATE
        {
            STATE_INACTIVE = 0,
            STATE_ACTIVE,
        };

        enum ANIMDIR
        {
            ANIMDIR_NONE = 0,
            ANIMDIR_LEFT,
            ANIMDIR_RIGHT,
        };

        STATE   m_state;
        int32   m_iCursor;
        ANIMDIR m_CursorAnimDir;
        int32   m_iCursorDisplay;
        int32   m_iCharacterMax;
        int32   m_iCharacterNum;
        int32   m_iPlayerNo;
        int32   m_iController;
        PLAYERID::VALUE     m_aStackPlayerID[GAMETYPES::ROSTER_MAX];
        GAMETYPES::COSTUME  m_aStackCostume[GAMETYPES::ROSTER_MAX];

        float   m_fAnimPressStartCnt;
        float   m_fAnimPressStartDuration;
        bool    m_bAnimPressStartHold;
        bool    m_bAnimPressStartAlphaIn;

        float m_fAnimWakuSelCnt;
        float m_fAnimWakuSelDuration;
        bool  m_bAnimWakuSelAlphaIn;

        float m_fAnimCursorCnt;
        float m_fAnimCursorDuration;
        bool  m_bAnimCursorAlphaIn;

        float   m_fAnimCharChangeCnt;
        float   m_fAnimCharChangeDuration;
        // 0 = main roster, 1 = retail secret roster, 2 = Shredder (Leo only).
        int32   m_iAlternative;
    };

    struct CHARACTERINFO
    {
        int32   m_iLockPlayer;
        bool    m_bLocked;
        bool    m_bEnable;
    };

public:
    CPlayerSelectWorkPool(void);
    virtual ~CPlayerSelectWorkPool(void);
    void Attach(void);
    void Detach(void);
    void Move(void);    
    void Draw(void);
    void DrawBg(int32 iPlayerNo, bool bCheckLock);
    void DrawChr(int32 iPlayerNo);
    void DrawWaku(int32 iPlayerNo);
    void DrawIcon(int32 iPlayerNo);
    void DrawCursor(int32 iPlayerNo);
    void DrawNames(int32 iPlayerNo);
    void DrawWakuSelect(int32 iPlayerNo);
    void DrawIconEx(int32 iPlayerNo);
    void DrawPressStart(int32 iPlayerNo);
    void DrawPlayerLabels(int32 iPlayerNo);
    void DrawDecideCheck(void);
    void Setting(void);
    bool PushStackCharacter(int32 iPlayerNo);
    bool PopStackCharacter(int32 iPlayerNo);
    void UnselectCharacterSearch(int32 iPlayerNo);
    bool Decide(void);
    void LimitCheck(void);
    PLAYERID::VALUE GetCharacterID(int32 iCursor) const;
    int32 GetCharacterIndex(PLAYERID::VALUE PlayerID) const;
    PLAYERINFO* GetPlayerInfo(int32 iPlayerNo);
    int32 GetRealCursor(int32 iPlayerNo) const;
    int32 GetVisualCursor(int32 iPlayerNo) const;
    bool IsShredderSelected(int32 iPlayerNo) const;
    bool IsCharacterTaken(int32 iCursor, int32 iAlternative) const;
    bool IsColumnFullyTaken(int32 iCursor) const;
    bool IsCurrentSelectionTaken(int32 iPlayerNo) const;
    bool IsAlternativeEnabled(int32 iCursor, int32 iAlternative) const;
    void CycleAlternative(int32 iPlayerNo, int32 iDirection);
    int32 GetMaxFreeRosterCount(void) const;
    bool AreAllActivePlayersReady(void) const;
    int32 GetTotalCharNum(void) const;
    bool IsCostumeTaken(int32 i, GAMETYPES::COSTUME Costume) const;
    bool DecideCheck(void) const;
    bool IsDecideCheck(void) const;
    bool ReturnCheck(void) const;
    bool IsReturnCheck(void) const;
    void UpdatePressStartAnim(int32 iPlayerNo);
    void UpdateChrChangeAnim(int32 iPlayerNo);
    void UpdateWakuSelAnim(int32 iPlayerNo);
    void UpdateCursorSelAnim(int32 iPlayerNo);

private:
    float               m_fTimer;
    bool                m_bDecideCheck;
    bool                m_bReturnCheck;
    bool                m_bManualDecide;
    CSprite             m_sprite;
    PLAYERINFO          m_aPlayerInfo[GAMETYPES::PLAYERS_MAX];
    CHARACTERINFO       m_aCharacterInfo[PLAYERID::ID_MAX];
    GAMETYPES::COSTUME  m_aCostumeSelect[GAMETYPES::PLAYERS_MAX];    
    RwTexture*          m_pTextureWaku;
    RwTexture*          m_pTextureBg[5];
    RwTexture*          m_pTextureChr[9];
    RwTexture*          m_pTextureIconSelect;
    RwTexture*          m_pTextureIcon[4];
    RwTexture*          m_pTextureTurnNone;
    RwTexture*          m_pTextureTurn[4];    
    RwTexture*          m_pTextureName[8];    
    RwTexture*          m_pTexturePressStart;
    RwTexture*          m_pTextureStartP[4];    
    RwTexture*          m_pTextureP[4];
    RwTexture*          m_pTextureWindow;
    RwTexture*          m_pTextureCursorLeft;
    RwTexture*          m_pTextureCursorRight;
    RwTexture*          m_pTextureCursorUpDown;
    RwTexture*          m_pTextureCostumeSam;
    RwTexture*          m_pTextureCostumeNex;
    int32               m_nChrMax;
    bool                m_bTextureLoad;
};


CPlayerSelectWorkPool::CPlayerSelectWorkPool(void)
: m_fTimer(0.0f)
, m_bDecideCheck(false)
, m_bReturnCheck(false)
, m_bManualDecide(false)
, m_bTextureLoad(false)
, m_nChrMax(0)
{
    for (int32 i = 0; i < COUNT_OF(m_aCharacterInfo); ++i)
    {
        m_aCharacterInfo[i].m_bLocked = false;
        m_aCharacterInfo[i].m_bEnable = PLAYERID::IsEnabled(PLAYERID::VALUE(i));
#if defined(TARGET_PC)
        if (CPCModFeatures::IsFreeCharacterSelectEnabled())
            m_aCharacterInfo[i].m_bEnable = true;
#endif /* defined(TARGET_PC) */
        m_aCharacterInfo[i].m_iLockPlayer = -1;

        m_nChrMax = Clamp(++m_nChrMax, 0, 4);
    };

    for (int32 i = 0; i < COUNT_OF(m_aPlayerInfo); ++i)
    {
        PLAYERINFO* pPlayerInfo = &m_aPlayerInfo[i];

        std::memset(pPlayerInfo, 0x00, sizeof(*pPlayerInfo));
        
        if (i >= CController::Max())
            pPlayerInfo->m_iController = -1;
        else
            pPlayerInfo->m_iController = i;

        pPlayerInfo->m_iCursor = i;
        pPlayerInfo->m_iCursorDisplay = i;
        pPlayerInfo->m_iCharacterMax = GAMETYPES::PLAYERS_MAX;
        pPlayerInfo->m_iPlayerNo = i;

        for (int32 j = 0; j < COUNT_OF(PLAYERINFO::m_aStackCostume); ++j)
            pPlayerInfo->m_aStackCostume[j] = GAMETYPES::COSTUME_NONE;        
    }; 
};


CPlayerSelectWorkPool::~CPlayerSelectWorkPool(void)
{
    ;
};


void CPlayerSelectWorkPool::Attach(void)
{
    m_bTextureLoad = false;
    m_bDecideCheck = false;
    m_bReturnCheck = false;
    m_bManualDecide = false;
    m_fTimer = 0.0f;
};


void CPlayerSelectWorkPool::Detach(void)
{
    ;
};


void CPlayerSelectWorkPool::Move(void)
{
    m_bDecideCheck = DecideCheck();
    m_bReturnCheck = ReturnCheck();
    m_fTimer += CScreen::TimerStride();
    
    for (int32 i = 0; i < COUNT_OF(m_aPlayerInfo); ++i)
    {
        PLAYERINFO* pPlayerInfo = &m_aPlayerInfo[i];
        int32 iController = pPlayerInfo->m_iController;

        if (iController == -1)
            continue;

        if (CController::IsLocked(iController))
            pPlayerInfo->m_state = PLAYERINFO::STATE_ACTIVE;
        else
            pPlayerInfo->m_state = PLAYERINFO::STATE_INACTIVE;

        UpdatePressStartAnim(i);
        
        if (pPlayerInfo->m_state != PLAYERINFO::STATE_ACTIVE)
            continue;

        UpdateChrChangeAnim(i);
        UpdateWakuSelAnim(i);
        UpdateCursorSelAnim(i);

        if (CController::GetDigitalTrigger(iController, CController::DIGITAL_OK))
        {
            if (!m_bDecideCheck && PushStackCharacter(i))
            {
#if defined(TARGET_PC)
                if (!CPCModFeatures::IsFreeCharacterSelectEnabled())
                    UnselectCharacterSearch(i);
#else /* defined(TARGET_PC) */
                UnselectCharacterSearch(i);
#endif /* defined(TARGET_PC) */
                CGameSound::PlaySE(SDCODE_SE(4098));
            };
        }
        else if (CController::GetDigitalTrigger(iController, CController::DIGITAL_START))
        {
#if defined(TARGET_PC)
            if (CPCModFeatures::IsFreeCharacterSelectEnabled() &&
                !m_bDecideCheck &&
                AreAllActivePlayersReady())
            {
                m_bManualDecide = true;
                CGameSound::PlaySE(SDCODE_SE(4098));
            };
#endif /* defined(TARGET_PC) */
        }
        else if (CController::GetDigitalTrigger(iController, CController::DIGITAL_CANCEL))
        {
#if defined(TARGET_PC)
            if (CPCModFeatures::IsFreeCharacterSelectEnabled() &&
                m_bDecideCheck &&
                m_bManualDecide)
            {
                m_bManualDecide = false;
                CGameSound::PlaySE(SDCODE_SE(4097));
            }
            else
#endif /* defined(TARGET_PC) */
            {
                m_bManualDecide = false;
                PopStackCharacter(i);
                CGameSound::PlaySE(SDCODE_SE(4097));
            };
        }
        else if (CController::GetDigitalTrigger(iController, CController::DIGITAL_LLEFT))
        {
            CGameSound::PlaySE(SDCODE_SE(4100));
            pPlayerInfo->m_CursorAnimDir = PLAYERINFO::ANIMDIR_LEFT;
            pPlayerInfo->m_fAnimCharChangeCnt = 0.0f;
            pPlayerInfo->m_iCursorDisplay = pPlayerInfo->m_iCursor;
            if (pPlayerInfo->m_iAlternative > 1)
                pPlayerInfo->m_iAlternative = 0;

            do
            {
                pPlayerInfo->m_iCursor = InvClamp(--pPlayerInfo->m_iCursor, 0, COUNT_OF(m_aPlayerInfo) - 1);
            } while (!m_aCharacterInfo[ GetRealCursor(i) ].m_bEnable);
        }
        else if (CController::GetDigitalTrigger(iController, CController::DIGITAL_LRIGHT))
        {
            CGameSound::PlaySE(SDCODE_SE(4100));
            pPlayerInfo->m_CursorAnimDir = PLAYERINFO::ANIMDIR_RIGHT;
            pPlayerInfo->m_fAnimCharChangeCnt = 0.0f;
            pPlayerInfo->m_iCursorDisplay = pPlayerInfo->m_iCursor;
            if (pPlayerInfo->m_iAlternative > 1)
                pPlayerInfo->m_iAlternative = 0;

            do
            {
                pPlayerInfo->m_iCursor = InvClamp(++pPlayerInfo->m_iCursor, 0, COUNT_OF(m_aPlayerInfo) - 1);
            } while (!m_aCharacterInfo[ GetRealCursor(i) ].m_bEnable);
        }
        else if (CController::GetDigitalTrigger(iController, CController::DIGITAL_LUP))
        {
            CycleAlternative(i, -1);
        }
        else if (CController::GetDigitalTrigger(iController, CController::DIGITAL_LDOWN))
        {
            CycleAlternative(i, 1);
        };

        // Costume availability is checked on the real (secret-aware) cursor so the
        // Karai boss-model variant (R1 on Karai) resolves to the right character.
        const int32 iCostumeCursor = GetRealCursor(i);

        if (CController::GetDigital(iController, CController::DIGITAL_L1))
        {
            if (IsCostumeTaken(iCostumeCursor, GAMETYPES::COSTUME_NEXUS))
                m_aCostumeSelect[iController] = GAMETYPES::COSTUME_NEXUS;
        }
        else if (CController::GetDigital(iController, CController::DIGITAL_R1))
        {
            if (IsCostumeTaken(iCostumeCursor, GAMETYPES::COSTUME_SAMURAI))
                m_aCostumeSelect[iController] = GAMETYPES::COSTUME_SAMURAI;
        }
        else
        {
            m_aCostumeSelect[iController] = GAMETYPES::COSTUME_NONE;
        };
    };
};


void CPlayerSelectWorkPool::Draw(void)
{
    if (!m_bTextureLoad)
        return;

    CSprite::PushRenderStates();

    for (int32 i = 0; i < COUNT_OF(m_aPlayerInfo); ++i)
    {
        bool bConnected = false;

        if (i < CController::Max())
            bConnected = (CController::GetState(i) == CController::STATE_CONNECT);

        if (bConnected)
        {
            if (m_aPlayerInfo[i].m_state == PLAYERINFO::STATE_ACTIVE)
            {
                DrawBg(i, false);
                DrawChr(i);
                DrawBg(i, true);
                DrawWaku(i);
                DrawIcon(i);
                DrawNames(i);
                DrawWakuSelect(i);
                DrawCursor(i);
                DrawIconEx(i);
                DrawPlayerLabels(i);
            }
            else
            {
                DrawBg(i, false);
                DrawWaku(i);
                DrawPressStart(i);
            };
        }
        else
        {
            DrawBg(i, false);
            DrawWaku(i);
        };
    };

#ifdef TMNT2_BUILD_EU
    CGameFont::SetHeightScaled(2.0f);
    CGameFont::SetRGBA(255, 255, 255, 255);

    const wchar* pwszText = CGameText::GetText(GAMETEXT_EU_HELP_1);
    if (CGameFont::GetStringWidth(pwszText) >= 500.0f)
    {
        Rt2dBBox bbox;
        bbox.x = -272.0f;
        bbox.y = -230.0f;
        bbox.w =  500.0f;
        bbox.h =   60.0f;

        CGameFont::Flow(pwszText, &bbox);
    }
    else
    {
        CGameFont::Show(pwszText, -272.0f, 190.0f);
    };
#endif /* TMNT2_BUILD_EU */

    if (IsDecideCheck())
        DrawDecideCheck();

    CSprite::PopRenderStates();
};


void CPlayerSelectWorkPool::DrawBg(int32 iPlayerNo, bool bCheckLock)
{
    PLAYERINFO* pPlayerInfo = &m_aPlayerInfo[iPlayerNo];

    if (pPlayerInfo->m_state == PLAYERINFO::STATE_ACTIVE)
    {
        if (bCheckLock)
        {
#if defined(TARGET_PC)
            const bool bLocked = CPCModFeatures::IsFreeCharacterSelectEnabled()
                ? IsCurrentSelectionTaken(iPlayerNo)
                : m_aCharacterInfo[pPlayerInfo->m_iCursor].m_bLocked;
#else /* defined(TARGET_PC) */
            const bool bLocked = m_aCharacterInfo[pPlayerInfo->m_iCursor].m_bLocked;
#endif /* defined(TARGET_PC) */
            if (!bLocked)
                return;

            m_sprite.SetTexture(m_pTextureBg[0]);
            m_sprite.SetRGBA(55, 55, 55, 200);
        }
        else
        {
            m_sprite.SetTexture(m_pTextureBg[pPlayerInfo->m_iCursor + 1]);
            m_sprite.SetRGBA(255, 255, 255, 255);
        };
    }
    else
    {
        m_sprite.SetTexture(m_pTextureBg[0]);
        m_sprite.SetRGBA(255, 255, 255, 255);
    };
    
    m_sprite.ResetUV();
    m_sprite.SetOffset(0.5f, 0.5f);
    m_sprite.Move(-205.0f + (iPlayerNo * 140.0f), 1.0f);
    m_sprite.Resize(128.0f, 512.0f);
    m_sprite.Draw();
};


void CPlayerSelectWorkPool::DrawChr(int32 iPlayerNo)
{
    PLAYERINFO* pPlayerInfo = &m_aPlayerInfo[iPlayerNo];

    const int32 iVisualMain = GetVisualCursor(iPlayerNo);
    const int32 iVisualMainDisplay = pPlayerInfo->m_iCursorDisplay +
                                     (pPlayerInfo->m_iAlternative == 1 ? 4 : 0);
    const int32 iVisualSub = (IsShredderSelected(iPlayerNo) ? 4 :
                              (pPlayerInfo->m_iCursor + (pPlayerInfo->m_iAlternative ? 0 : 4)));
    
    float fAnimCnt = pPlayerInfo->m_fAnimCharChangeCnt;
    float fAnimDuration = pPlayerInfo->m_fAnimCharChangeDuration;

    uint8 AlphaBasisOut = Math::LinearTweenAutoRet(255.0f, -255.0f, fAnimCnt, fAnimDuration);
    uint8 AlphaBasisOutSub = Math::LinearTweenAutoRet(127.0f, -127.0f, fAnimCnt, fAnimDuration);
    uint8 AlphaBasisIn = Math::LinearTweenAutoRet(0.0f, 255.0f, fAnimCnt, fAnimDuration);
    uint8 AlphaBasisInSub = Math::LinearTweenAutoRet(0.0f, 127.0f, fAnimCnt, fAnimDuration);

    float fPosX = (-205.0f + (iPlayerNo * 140.0f));
    float fPosY = 21.0f;
    float fSubOffset = 10.0f;
    float move = 0.0f;

    if (pPlayerInfo->m_CursorAnimDir == PLAYERINFO::ANIMDIR_RIGHT)
        move = 10.0f;
    else
        move = -10.0f;

    float fPosOut = Math::LinearTween(fPosX, move, fAnimCnt, fAnimDuration);    
    float fPosIn = Math::LinearTween(fPosX + -move, move, fAnimCnt, fAnimDuration);

    m_sprite.ResetUV();
    m_sprite.Resize(128.0f, 256.0f);
    m_sprite.SetOffset(0.5f, 0.5f);

    if (AlphaBasisOut && AlphaBasisOutSub)
    {
        m_sprite.SetTexture(m_pTextureChr[pPlayerInfo->m_iCursorDisplay +
                            (pPlayerInfo->m_iAlternative ? 0 : 4)]);
        m_sprite.ResetUV();
        m_sprite.SetRGBA(0, 0, 0, AlphaBasisOutSub);
        m_sprite.Move(fPosOut - fSubOffset, fPosY);
        m_sprite.Draw();

        m_sprite.SetTexture(m_pTextureChr[iVisualMainDisplay]);
        if (iVisualMainDisplay == 8)
            m_sprite.SetUV(0.36f, 0.20f, 0.68f, 0.84f);
        else
            m_sprite.ResetUV();
        m_sprite.SetRGBA(255, 255, 255, AlphaBasisOut);
        m_sprite.Move(fPosOut, fPosY);
        m_sprite.Draw();
    };

    if (AlphaBasisIn && AlphaBasisInSub)
    {
        m_sprite.SetTexture(m_pTextureChr[iVisualSub]);
        m_sprite.ResetUV();
        m_sprite.SetRGBA(0, 0, 0, AlphaBasisInSub);
        m_sprite.Move(fPosIn - fSubOffset, fPosY);
        m_sprite.Draw();

        m_sprite.SetTexture(m_pTextureChr[iVisualMain]);
        if (iVisualMain == 8)
            m_sprite.SetUV(0.36f, 0.20f, 0.68f, 0.84f);
        else
            m_sprite.ResetUV();
        m_sprite.SetRGBA(255, 255, 255, AlphaBasisIn);
        m_sprite.Move(fPosIn, fPosY);
        m_sprite.Draw();
    };    
};


void CPlayerSelectWorkPool::DrawWaku(int32 iPlayerNo)
{
    m_sprite.ResetUV();
    m_sprite.SetTexture(m_pTextureWaku);
    m_sprite.SetOffset(0.5f, 0.5f);
    m_sprite.SetRGBA(255, 255, 255, 255);
    m_sprite.Move(-205.0f + (iPlayerNo * 140.0f), 1.0f);
    m_sprite.Resize(256.0f, 512.0f);
    m_sprite.Draw();
};


void CPlayerSelectWorkPool::DrawIcon(int32 iPlayerNo)
{
    m_sprite.ResetUV();
    
    for (int32 i = 0; i < 4; ++i)
    {
        m_sprite.SetTexture(m_pTextureIcon[i]);
        m_sprite.SetOffset(0.5f, 0.5f);

#if defined(TARGET_PC)
        if (CPCModFeatures::IsFreeCharacterSelectEnabled())
        {
            if (IsColumnFullyTaken(i))
                m_sprite.SetRGBA(55, 55, 55, 255);
            else
                m_sprite.SetRGBA(255, 255, 255, 255);
        }
        else
#endif /* defined(TARGET_PC) */
        {
            if (m_aCharacterInfo[i].m_bLocked)
                m_sprite.SetRGBA(55, 55, 55, 255);
            else
                m_sprite.SetRGBA(255, 255, 255, 255);

            int32 iOffset = (m_aPlayerInfo[iPlayerNo].m_iAlternative == 1 ? 4 : 0);
            if (!m_aCharacterInfo[i + iOffset].m_bEnable)
                m_sprite.SetRGBA(55, 55, 55, 255);
        };

        m_sprite.Move((-213.0f + (iPlayerNo * 140.0f)) + i * 16.0f, -113.0f);
        m_sprite.Resize(16.0f, 16.0f);
        m_sprite.Draw();
    };

    m_sprite.SetTexture(m_pTextureIconSelect);
    m_sprite.SetOffset(0.5f, 0.5f);
    m_sprite.SetRGBA(200, 200, 200, 255);
    m_sprite.Resize(16.0f, 16.0f);
    m_sprite.Move(
        (-213.0f + (iPlayerNo * 140.0f)) + m_aPlayerInfo[iPlayerNo].m_iCursor * 16.0f,
        -113.0f
    );
    m_sprite.Draw();
};


void CPlayerSelectWorkPool::DrawCursor(int32 iPlayerNo)
{
    PLAYERINFO* pPlayerInfo = GetPlayerInfo(iPlayerNo);

    float fAnimCnt = pPlayerInfo->m_fAnimCursorCnt;
    float fAnimDuration = pPlayerInfo->m_fAnimCursorDuration;

    float fStart = (pPlayerInfo->m_bAnimCursorAlphaIn ? 0.0f : 255.0f);
    float fChange = (pPlayerInfo->m_bAnimCursorAlphaIn ? 255.0f : -255.0f);
    uint8 animAlphaBasis = Math::LinearTweenAutoRet(fStart, fChange, fAnimCnt, fAnimDuration);

    const float fHorOffset = 55.0f;
    int32 iCursor = pPlayerInfo->m_iCursor;

    for (int32 i = 0; i < 4; ++i)
    {
        if (i > 2)
        {
            RENDERSTATE_PUSH(rwRENDERSTATEZWRITEENABLE, false);
            RENDERSTATE_PUSH(rwRENDERSTATESRCBLEND, rwBLENDSRCALPHA);
            RENDERSTATE_PUSH(rwRENDERSTATEDESTBLEND, rwBLENDONE);
        };
        
        m_sprite.ResetUV();
        m_sprite.SetOffset(0.5f, 0.5f);
        m_sprite.SetRGBA(255, 255, 255, (i > 2 ? animAlphaBasis : 255));
        m_sprite.Resize(32.0f, 32.0f);
        
        m_sprite.SetTexture(m_pTextureCursorLeft);
        m_sprite.Move((-205.0f + (iPlayerNo * 140.0f)) - fHorOffset, 15.0f);
        m_sprite.Draw();

        m_sprite.SetTexture(m_pTextureCursorRight);
        m_sprite.Move((-205.0f + (iPlayerNo * 140.0f)) + fHorOffset, 15.0f);
        m_sprite.Draw();

        if (i > 2)
        {
            RENDERSTATE_POP(rwRENDERSTATEZWRITEENABLE);
            RENDERSTATE_POP(rwRENDERSTATESRCBLEND);
            RENDERSTATE_POP(rwRENDERSTATEDESTBLEND);
        };
    };

    ASSERT(iCursor >= 0);
    ASSERT(iCursor < (COUNT_OF(m_aCharacterInfo) / 2));

    if (!IsAlternativeEnabled(iCursor, 1) && !IsAlternativeEnabled(iCursor, 2))
        return;

    for (int32 i = 0; i < 4; ++i)
    {
        if (i > 2)
        {
            RENDERSTATE_PUSH(rwRENDERSTATEZWRITEENABLE, false);
            RENDERSTATE_PUSH(rwRENDERSTATESRCBLEND, rwBLENDSRCALPHA);
            RENDERSTATE_PUSH(rwRENDERSTATEDESTBLEND, rwBLENDONE);
        };
        
        m_sprite.ResetUV();
        m_sprite.SetRGBA(255, 255, 255, (i > 2 ? animAlphaBasis : 255));
        m_sprite.SetTexture(m_pTextureCursorUpDown);
        m_sprite.Resize(16.0f, 16.0f);
        m_sprite.SetOffset(0.5f, 0.5f);

        m_sprite.SetUV(0.0f, 0.0f, 0.5f, 1.0f);
        m_sprite.Move(-205.0f + (iPlayerNo * 140.0f), 3.0f);
        m_sprite.Draw();

        m_sprite.SetUV(0.5f, 0.0f, 1.0f, 1.0f);
        m_sprite.Move(-205.0f + (iPlayerNo * 140.0f), 33.0f);
        m_sprite.Draw();

        if (i > 2)
        {
            RENDERSTATE_POP(rwRENDERSTATEZWRITEENABLE);
            RENDERSTATE_POP(rwRENDERSTATESRCBLEND);
            RENDERSTATE_POP(rwRENDERSTATEDESTBLEND);
        };
    };
};


void CPlayerSelectWorkPool::DrawNames(int32 iPlayerNo)
{
    if (IsShredderSelected(iPlayerNo))
    {
        const wchar* pwszName = UTEXT("SHREDDER");
        CGameFont::SetHeightScaled(1.5f);
        CGameFont::SetRGBA(255, 255, 255, 255);
        CGameFont::Show(pwszName,
                        -205.0f + (iPlayerNo * 140.0f) - (CGameFont::GetStringWidth(pwszName) * 0.5f),
                        18.0f);
        return;
    };

    m_sprite.ResetUV();
    m_sprite.SetTexture(m_pTextureName[GetRealCursor(iPlayerNo)]);
    m_sprite.SetOffset(0.5f, 0.5f);
    m_sprite.SetRGBA(255, 255, 255, 255);
    m_sprite.Resize(128.0f, 16.0f);
    m_sprite.Move(-205.0f + (iPlayerNo * 140.0f), 18.0f);
    m_sprite.Draw();
};


void CPlayerSelectWorkPool::DrawWakuSelect(int32 iPlayerNo)
{
    PLAYERINFO* pPlayerInfo = GetPlayerInfo(iPlayerNo);

#if defined(TARGET_PC)
    if (CPCModFeatures::IsFreeCharacterSelectEnabled())
    {
        static const char* s_apszShortName[PLAYERID::ID_MAX] =
        {
            "LEO", "RAP", "MIC", "DON", "SLA", "CAS", "KAR", "SPL",
        };
        static const RwRGBA s_aShortColor[PLAYERID::ID_MAX] =
        {
            {  80, 170, 255, 255 }, // LEO
            { 255,  90,  90, 255 }, // RAP
            { 255, 185,  60, 255 }, // MIC
            { 195, 120, 255, 255 }, // DON
            { 150, 220, 255, 255 }, // SLA
            { 230, 230, 240, 255 }, // CAS
            { 255, 150, 210, 255 }, // KAR
            { 220, 195, 150, 255 }, // SPL
        };

        const float cardX = -205.0f + (iPlayerNo * 140.0f);
        const int32 maxRoster = GetMaxFreeRosterCount();

        // Compact dark backing strip so the 9-slot roster is crisp on top of every card
        m_sprite.ResetUV();
        m_sprite.SetTextureEmpty();
        m_sprite.SetOffset(0.5f, 0.5f);
        m_sprite.SetRGBA(8, 16, 20, 205);
        m_sprite.Move(cardX, 98.0f);
        m_sprite.Resize(112.0f, 118.0f);
        m_sprite.Draw();

        char szBuf[32];
        std::snprintf(szBuf, sizeof(szBuf), "TEAM %d/%d", pPlayerInfo->m_iCharacterNum, maxRoster);
        CGameFont::SetHeightScaled(0.95f);
        CGameFont::SetRGBA(110, 240, 255, 255);
        CGameFont::Show(szBuf, cardX - (CGameFont::GetStringWidth(szBuf) * 0.5f), 42.0f);

        for (int32 slot = 0; slot < GAMETYPES::ROSTER_MAX; ++slot)
        {
            const int32 col = slot % 2;
            const int32 row = slot / 2;
            const float tx = cardX + (col == 0 ? -50.0f : 4.0f);
            const float ty = 58.0f + (row * 16.0f);

            CGameFont::SetHeightScaled(0.85f);
            if (slot < pPlayerInfo->m_iCharacterNum)
            {
                const PLAYERID::VALUE pid = pPlayerInfo->m_aStackPlayerID[slot];
                const bool bShred = (pPlayerInfo->m_aStackCostume[slot] == GAMETYPES::COSTUME_SHREDDER);
                const char* pszShort = bShred ? "SHR" : ((pid >= 0 && pid < PLAYERID::ID_MAX) ? s_apszShortName[pid] : "???");
                RwRGBA colText = bShred
                    ? RwRGBA{ 255, 110, 110, 255 }
                    : ((pid >= 0 && pid < PLAYERID::ID_MAX) ? s_aShortColor[pid] : RwRGBA{ 255, 255, 255, 255 });
                if (slot == 0)
                    colText = { 120, 255, 120, 255 };

                std::snprintf(szBuf, sizeof(szBuf), "%d.%s", slot + 1, pszShort);
                CGameFont::SetRGBA(colText);
                CGameFont::Show(szBuf, tx, ty);
            }
            else
            {
                std::snprintf(szBuf, sizeof(szBuf), "%d.---", slot + 1);
                CGameFont::SetRGBA(105, 115, 120, 210);
                CGameFont::Show(szBuf, tx, ty);
            };
        };

        CGameFont::SetHeightScaled(0.85f);
        if (AreAllActivePlayersReady())
        {
            uint8 pulse = static_cast<uint8>(170.0f + 85.0f * Math::Sin(m_fTimer * 6.0f));
            CGameFont::SetRGBA(110, 255, 110, pulse);
            const char* pszGo = "START: GO!";
            CGameFont::Show(pszGo, cardX - (CGameFont::GetStringWidth(pszGo) * 0.5f), 140.0f);
        }
        else
        {
            CGameFont::SetRGBA(210, 210, 120, 230);
            const char* pszHint = "PICK 1-9";
            CGameFont::Show(pszHint, cardX - (CGameFont::GetStringWidth(pszHint) * 0.5f), 140.0f);
        };
        return;
    };
#endif /* defined(TARGET_PC) */

    static const RwV2d s_aTurnAnchors[GAMETYPES::PLAYERS_MAX] =
    {
        { -214.0f,  50.0f   },
        { -201.0f,  83.0f   },
        { -215.0f, 110.0f   },
        { -207.0f, 139.0f   },
    };

    float fAnimCnt = pPlayerInfo->m_fAnimWakuSelCnt;
    float fAnimDuration = pPlayerInfo->m_fAnimWakuSelDuration;

    float fStart = (pPlayerInfo->m_bAnimWakuSelAlphaIn ? 0.0f : 255.0f);
    float fChange = (pPlayerInfo->m_bAnimWakuSelAlphaIn ? 255.0f : -255.0f);
    uint8 animAlphaBasis = Math::LinearTweenAutoRet(fStart, fChange, fAnimCnt, fAnimDuration);

    m_sprite.ResetUV();
    m_sprite.SetTexture(m_pTextureTurnNone);
    m_sprite.Resize(128.0f, 64.0f);
    m_sprite.SetOffset(0.5f, 0.5f);
    
    if ((pPlayerInfo->m_iCharacterNum < pPlayerInfo->m_iCharacterMax) &&
        (GetTotalCharNum() < COUNT_OF(m_aPlayerInfo)))
    {
        m_sprite.SetRGBA(255, 255, 255, 255);
        m_sprite.SetTexture(m_pTextureTurnNone);
        m_sprite.SetUV(
            0.0f,
            (pPlayerInfo->m_iCharacterNum * 64.0f) * (1.0f / 256.0f),
            1.0f,
            ((pPlayerInfo->m_iCharacterNum * 64.0f) + 64.0f) * (1.0f / 256.0f)
        );
        m_sprite.Move(
            s_aTurnAnchors[pPlayerInfo->m_iCharacterNum].x + (iPlayerNo * 140.0f),
            s_aTurnAnchors[pPlayerInfo->m_iCharacterNum].y
        );
        m_sprite.Draw();

        RENDERSTATE_PUSH(rwRENDERSTATEZWRITEENABLE, false);
        RENDERSTATE_PUSH(rwRENDERSTATESRCBLEND, rwBLENDSRCALPHA);
        RENDERSTATE_PUSH(rwRENDERSTATEDESTBLEND, rwBLENDONE);

        m_sprite.SetRGBA(255, 255, 255, animAlphaBasis);
        m_sprite.Draw();

        RENDERSTATE_POP(rwRENDERSTATEZWRITEENABLE);
        RENDERSTATE_POP(rwRENDERSTATESRCBLEND);
        RENDERSTATE_POP(rwRENDERSTATEDESTBLEND);
    };

    for (int32 i = 0; i < pPlayerInfo->m_iCharacterNum; ++i)
    {
        float fTextureOffset = 0.0f;
        int32 iCharacterNo = GetCharacterIndex(pPlayerInfo->m_aStackPlayerID[i]);
        
        if (iCharacterNo >= 4)
        {
            iCharacterNo -= 4;
            fTextureOffset = 256.0f;
        };

        m_sprite.ResetUV();
        m_sprite.SetTexture(m_pTextureTurn[iCharacterNo]);
        m_sprite.SetRGBA(255, 255, 255, 255);
        m_sprite.SetUV(
            0.0f,
            ((i * 64.0f) + fTextureOffset) * (1.0f / 512.0f),
            1.0f,
            (((i * 64.0f) + fTextureOffset) + 64.0f) * (1.0f / 512.0f)
        );
        m_sprite.Move(
            s_aTurnAnchors[i].x + (iPlayerNo * 140.0f),
            s_aTurnAnchors[i].y
        );
        m_sprite.Draw();
    };
};


void CPlayerSelectWorkPool::DrawIconEx(int32 iPlayerNo)
{
    static const float fVerOffset = 35.0f;
    static const float fHorOffset = 22.5f;

#if defined(TARGET_PC)
    const bool bLocked = CPCModFeatures::IsFreeCharacterSelectEnabled()
        ? IsCurrentSelectionTaken(iPlayerNo)
        : m_aCharacterInfo[m_aPlayerInfo[iPlayerNo].m_iCursor].m_bLocked;
#else /* defined(TARGET_PC) */
    const bool bLocked = m_aCharacterInfo[m_aPlayerInfo[iPlayerNo].m_iCursor].m_bLocked;
#endif /* defined(TARGET_PC) */
    if (bLocked)
        return;

    int32 iCursor = GetRealCursor(iPlayerNo);

    if (IsShredderSelected(iPlayerNo))
        return;

    if ((iCursor >= 4) && !IsCostumeTaken(iCursor, GAMETYPES::COSTUME_SAMURAI))
        return;

    m_sprite.ResetUV();
    m_sprite.SetOffset(0.5f, 0.5f);
    m_sprite.Resize(32.0f, 32.0f);

    if (IsCostumeTaken(iCursor, GAMETYPES::COSTUME_NEXUS))
    {
        m_sprite.SetTexture(m_pTextureCostumeNex);
        m_sprite.Move((-228.0f + (iPlayerNo * 140.0f)), -14.0f);
        if (m_aCostumeSelect[iPlayerNo] == GAMETYPES::COSTUME_NEXUS)
            m_sprite.SetRGBA(255, 255, 255, 255);
        else
            m_sprite.SetRGBA(0, 0, 0, 255);
        m_sprite.Draw();
    };

    if (IsCostumeTaken(iCursor, GAMETYPES::COSTUME_SAMURAI))
    {
        m_sprite.SetTexture(m_pTextureCostumeSam);
        m_sprite.Move((-185.0f + (iPlayerNo * 140.0f)), -14.0f);
        if (m_aCostumeSelect[iPlayerNo] == GAMETYPES::COSTUME_SAMURAI)
            m_sprite.SetRGBA(255, 255, 255, 255);
        else
            m_sprite.SetRGBA(0, 0, 0, 255);
        m_sprite.Draw();
    };    
};


void CPlayerSelectWorkPool::DrawPressStart(int32 iPlayerNo)
{    
    float fPressStartWH = 128.0f;
    uint8 animAlphaBasis = 255;

    PLAYERINFO* pPlayerInfo = GetPlayerInfo(iPlayerNo);

    float fAnimCnt = pPlayerInfo->m_fAnimPressStartCnt;
    float fAnimDuration = pPlayerInfo->m_fAnimPressStartDuration;

    if (pPlayerInfo->m_bAnimPressStartHold)
    {
        float fStart = (pPlayerInfo->m_bAnimPressStartAlphaIn ? 0.0f : 255.0f);
        float fChange = (pPlayerInfo->m_bAnimPressStartAlphaIn ? 255.0f : -255.0f);
        animAlphaBasis = Math::LinearTweenAutoRet(fStart, fChange, fAnimCnt, fAnimDuration);
    }
    else
    {
        fPressStartWH = Math::LinearTweenAutoRet(256.0f, -128.0f, fAnimCnt, fAnimDuration);
    };

    m_sprite.SetTexture(m_pTexturePressStart);
    m_sprite.SetOffset(0.5f, 0.5f);
    m_sprite.SetRGBA(255, 255, 255, 255);
    m_sprite.Move(-205.0f + (iPlayerNo * 140.0f), -53.0f);
    m_sprite.Resize(fPressStartWH, fPressStartWH);
    m_sprite.Draw();

    if (pPlayerInfo->m_bAnimPressStartHold)
    {
        RENDERSTATE_PUSH(rwRENDERSTATEZWRITEENABLE, false);
        RENDERSTATE_PUSH(rwRENDERSTATESRCBLEND, rwBLENDSRCALPHA);
        RENDERSTATE_PUSH(rwRENDERSTATEDESTBLEND, rwBLENDONE);

        m_sprite.SetRGBA(255, 255, 255, animAlphaBasis);
        m_sprite.Draw();

        RENDERSTATE_POP(rwRENDERSTATEZWRITEENABLE);
        RENDERSTATE_POP(rwRENDERSTATESRCBLEND);
        RENDERSTATE_POP(rwRENDERSTATEDESTBLEND);
    };

    m_sprite.SetTexture(m_pTextureStartP[iPlayerNo]);
    m_sprite.SetOffset(0.5f, 0.5f);
    m_sprite.SetRGBA(255, 255, 255, 255);
    m_sprite.Move(-205.0f + (iPlayerNo * 140.0f), 16.0f);
    m_sprite.Resize(128.0f, 64.0f);
    m_sprite.Draw();
};


void CPlayerSelectWorkPool::DrawPlayerLabels(int32 iPlayerNo)
{
    m_sprite.ResetUV();
    m_sprite.SetOffset(0.5f, 0.5f);
    m_sprite.SetRGBA(255, 255, 255, 255);
    m_sprite.SetTexture(m_pTextureP[iPlayerNo]);
    m_sprite.Move(-248.0f + (iPlayerNo * 140.0f), -132.0f);
    m_sprite.Resize(64.0f, 32.0f);
    m_sprite.Draw();
};


void CPlayerSelectWorkPool::DrawDecideCheck(void)
{
    m_sprite.ResetUV();
    m_sprite.SetTexture(m_pTextureWindow);
    m_sprite.SetOffset(0.5f, 0.5f);
    m_sprite.Move(0.0f, -60.0f);
    m_sprite.SetRGBA(255, 255, 255, 255);
    m_sprite.Resize(CSprite::m_fVirtualScreenW, 128.0f);
    m_sprite.Draw();

    CGameFont::SetRGBA(255, 255, 255, 255);

    CGameFont::SetHeightScaled(2.5f);
    CGameFont::Show(CGameText::GetText(GAMETEXT_CHRSEL_SURE), -220.0f, -80.0f);

    CGameFont::SetHeightScaled(2.0f);

#ifdef TMNT2_BUILD_EU    
    CGameFont::Show(CGameText::GetText(GAMETEXT_EU_HELP_1), -200.0f, -50.0f);    
#else /* TMNT2_BUILD_EU */
    wchar wszBuffer[256];
    wszBuffer[0] = UCHAR('\0');

    const wchar* pwszOk = CGameText::GetText(GAMETEXT_MENU_HELP);
    const wchar* pwszCancel = CGameText::GetText(GAMETEXT_HELP_FUNC_BACK);

    CTextData::StrCpy(wszBuffer, pwszOk);
    CTextData::StrCat(wszBuffer, UTEXT("   "));
    CTextData::StrCat(wszBuffer, pwszCancel);

    CGameFont::Show(wszBuffer, -200.0f, -50.0f);
#endif /* TMNT2_BUILD_EU */
};


void CPlayerSelectWorkPool::Setting(void)
{
    if (m_bTextureLoad)
        return;
    
    CTextureManager::SetCurrentTextureSet("charselect");
    
    m_pTextureWaku          = CTextureManager::GetRwTexture("chsel_waku");
    m_pTextureBg[0]         = CTextureManager::GetRwTexture("chsel_chbg_none");
    m_pTextureBg[1]         = CTextureManager::GetRwTexture("chsel_chbg_leo");
    m_pTextureBg[2]         = CTextureManager::GetRwTexture("chsel_chbg_rap");
    m_pTextureBg[3]         = CTextureManager::GetRwTexture("chsel_chbg_mic");
    m_pTextureBg[4]         = CTextureManager::GetRwTexture("chsel_chbg_don");
    m_pTextureChr[0]        = CTextureManager::GetRwTexture("chsel_chara_leo");
    m_pTextureChr[1]        = CTextureManager::GetRwTexture("chsel_chara_rap");
    m_pTextureChr[2]        = CTextureManager::GetRwTexture("chsel_chara_mic");
    m_pTextureChr[3]        = CTextureManager::GetRwTexture("chsel_chara_don");
    m_pTextureChr[4]        = CTextureManager::GetRwTexture("chsel_chara_sla");
    m_pTextureChr[5]        = CTextureManager::GetRwTexture("chsel_chara_cas");
    m_pTextureChr[6]        = CTextureManager::GetRwTexture("chsel_chara_kar");
    m_pTextureChr[7]        = CTextureManager::GetRwTexture("chsel_chara_spl");
    m_pTextureChr[8]        = CTextureManager::GetRwTexture("db_en_sh_05");
    m_pTextureIconSelect    = CTextureManager::GetRwTexture("chsel_icon_select");
    m_pTextureIcon[0]       = CTextureManager::GetRwTexture("chsel_icon_leo");
    m_pTextureIcon[1]       = CTextureManager::GetRwTexture("chsel_icon_rap");
    m_pTextureIcon[2]       = CTextureManager::GetRwTexture("chsel_icon_mic");
    m_pTextureIcon[3]       = CTextureManager::GetRwTexture("chsel_icon_don");
    m_pTextureTurnNone      = CTextureManager::GetRwTexture("chsel_turn_none");
    m_pTextureTurn[0]       = CTextureManager::GetRwTexture("chsel_turn_leo");
    m_pTextureTurn[1]       = CTextureManager::GetRwTexture("chsel_turn_rap");
    m_pTextureTurn[2]       = CTextureManager::GetRwTexture("chsel_turn_mic");
    m_pTextureTurn[3]       = CTextureManager::GetRwTexture("chsel_turn_don");
    m_pTextureName[0]       = CTextureManager::GetRwTexture("chsel_name_leo");
    m_pTextureName[1]       = CTextureManager::GetRwTexture("chsel_name_rap");
    m_pTextureName[2]       = CTextureManager::GetRwTexture("chsel_name_mic");
    m_pTextureName[3]       = CTextureManager::GetRwTexture("chsel_name_don");
    m_pTextureName[4]       = CTextureManager::GetRwTexture("chsel_name_sla");
    m_pTextureName[5]       = CTextureManager::GetRwTexture("chsel_name_cas");
    m_pTextureName[6]       = CTextureManager::GetRwTexture("chsel_name_kar");
    m_pTextureName[7]       = CTextureManager::GetRwTexture("chsel_name_spl");    
    m_pTexturePressStart    = CTextureManager::GetRwTexture("chsel_pressstart_ps");
    m_pTextureStartP[0]     = CTextureManager::GetRwTexture("chsel_start_p1");
    m_pTextureStartP[1]     = CTextureManager::GetRwTexture("chsel_start_p2");
    m_pTextureStartP[2]     = CTextureManager::GetRwTexture("chsel_start_p3");
    m_pTextureStartP[3]     = CTextureManager::GetRwTexture("chsel_start_p4");
    m_pTextureP[0]          = CTextureManager::GetRwTexture("chsel_p1");
    m_pTextureP[1]          = CTextureManager::GetRwTexture("chsel_p2");
    m_pTextureP[2]          = CTextureManager::GetRwTexture("chsel_p3");
    m_pTextureP[3]          = CTextureManager::GetRwTexture("chsel_p4");
    m_pTextureWindow        = CTextureManager::GetRwTexture("chsel_window");
    m_pTextureCursorLeft    = CTextureManager::GetRwTexture("chsel_ya_l");
    m_pTextureCursorRight   = CTextureManager::GetRwTexture("chsel_ya_r");
    m_pTextureCursorUpDown  = CTextureManager::GetRwTexture("chsel_ya_ud");
    m_pTextureCostumeSam    = CTextureManager::GetRwTexture("chsel_cos_sam");
    m_pTextureCostumeNex    = CTextureManager::GetRwTexture("chsel_cis_nex");

    m_bTextureLoad = true;
};


bool CPlayerSelectWorkPool::PushStackCharacter(int32 iPlayerNo)
{
    ASSERT(iPlayerNo >= 0);
    ASSERT(iPlayerNo < COUNT_OF(m_aPlayerInfo));

    PLAYERINFO* pPlayerInfo = &m_aPlayerInfo[iPlayerNo];
    int32 iCursor = pPlayerInfo->m_iCursor;

#if defined(TARGET_PC)
    const bool freeSelect = CPCModFeatures::IsFreeCharacterSelectEnabled();
#else /* defined(TARGET_PC) */
    const bool freeSelect = false;
#endif /* defined(TARGET_PC) */

    if (freeSelect ? IsCurrentSelectionTaken(iPlayerNo) : m_aCharacterInfo[iCursor].m_bLocked)
        return false;

    if (pPlayerInfo->m_iCharacterNum >= pPlayerInfo->m_iCharacterMax)
        return false;

    if (freeSelect && (GetTotalCharNum() >= GetMaxFreeRosterCount()))
        return false;

    if (!freeSelect && (pPlayerInfo->m_iCharacterMax == 2))
    {
        for (int32 i = 0; i < COUNT_OF(m_aPlayerInfo); ++i)
        {
            if ((pPlayerInfo->m_iCharacterNum == 1) && (m_aPlayerInfo[i].m_iCharacterNum == 2))
                return false;
        };
    };

    if (!freeSelect)
    {
        m_aCharacterInfo[iCursor].m_iLockPlayer = iPlayerNo;
        m_aCharacterInfo[iCursor].m_bLocked = true;
    };

    const int32 iCostumeCursor = GetRealCursor(iPlayerNo);
    if (IsShredderSelected(iPlayerNo))
        pPlayerInfo->m_aStackCostume[pPlayerInfo->m_iCharacterNum] = GAMETYPES::COSTUME_SHREDDER;
    else if (IsCostumeTaken(iCostumeCursor, m_aCostumeSelect[iPlayerNo]))
        pPlayerInfo->m_aStackCostume[pPlayerInfo->m_iCharacterNum] = m_aCostumeSelect[iPlayerNo];
        
    if (IsShredderSelected(iPlayerNo))
        pPlayerInfo->m_aStackPlayerID[pPlayerInfo->m_iCharacterNum++] = PLAYERID::ID_LEO;
    else
    {
        iCursor += (pPlayerInfo->m_iAlternative == 1 ? 4 : 0);
        pPlayerInfo->m_aStackPlayerID[pPlayerInfo->m_iCharacterNum++] = GetCharacterID(iCursor);
    };

    
    return true;
};


bool CPlayerSelectWorkPool::PopStackCharacter(int32 iPlayerNo)
{
    ASSERT(iPlayerNo >= 0);
    ASSERT(iPlayerNo < COUNT_OF(m_aPlayerInfo));

    PLAYERINFO* pPlayerInfo = &m_aPlayerInfo[iPlayerNo];

    if (pPlayerInfo->m_iCharacterNum > 0)
    {
        int32 iChrIndex = GetCharacterIndex(pPlayerInfo->m_aStackPlayerID[pPlayerInfo->m_iCharacterNum - 1]);
        
        --pPlayerInfo->m_iCharacterNum;
        pPlayerInfo->m_aStackPlayerID[pPlayerInfo->m_iCharacterNum] = PLAYERID::ID_MAX;
        pPlayerInfo->m_aStackCostume[pPlayerInfo->m_iCharacterNum] = GAMETYPES::COSTUME_NONE;
        
        if (iChrIndex >= 4)
            iChrIndex -= 4;

        bool freeSelect = false;
#if defined(TARGET_PC)
        freeSelect = CPCModFeatures::IsFreeCharacterSelectEnabled();
#endif /* defined(TARGET_PC) */
        if ((iChrIndex >= 0) && !freeSelect)
        {
            m_aCharacterInfo[iChrIndex].m_bLocked = false;
            m_aCharacterInfo[iChrIndex].m_iLockPlayer = -1;
        };

        return true;
    };

    return false;
};


void CPlayerSelectWorkPool::UnselectCharacterSearch(int32 iPlayerNo)
{
    PLAYERINFO* pPlayerInfo = &m_aPlayerInfo[iPlayerNo];

    if (GetTotalCharNum() >= GAMETYPES::PLAYERS_MAX)
        return;

    if (pPlayerInfo->m_iCharacterNum >= pPlayerInfo->m_iCharacterMax)
        return;

    pPlayerInfo->m_iCursorDisplay = pPlayerInfo->m_iCursor;
    if (pPlayerInfo->m_iAlternative > 1)
        pPlayerInfo->m_iAlternative = 0;
    
    int32 i = 0;
    do
    {
        pPlayerInfo->m_iCursor = InvClamp(++pPlayerInfo->m_iCursor, 0, COUNT_OF(m_aPlayerInfo) - 1);
        pPlayerInfo->m_CursorAnimDir = PLAYERINFO::ANIMDIR_RIGHT;
        pPlayerInfo->m_fAnimCharChangeCnt = 0.0f;

        bool bEnable = m_aCharacterInfo[GetRealCursor(iPlayerNo)].m_bEnable;
        bool bLocked = m_aCharacterInfo[pPlayerInfo->m_iCursor].m_bLocked;

        if (bEnable && !bLocked)
            break;
    } while (++i < 4);
};


bool CPlayerSelectWorkPool::Decide(void)
{
    CGameData::PlayParam().ClearPlayer();

    for (int32 i = 0; i < COUNT_OF(m_aPlayerInfo); ++i)
    {
        PLAYERINFO* pPlayerInfo = &m_aPlayerInfo[i];
        
        for (int32 j = 0; j < pPlayerInfo->m_iCharacterNum; ++j)
        {
            CGameData::PlayParam().AddPlayerCharacter(pPlayerInfo->m_iPlayerNo,
                                                      pPlayerInfo->m_aStackPlayerID[j],
                                                      pPlayerInfo->m_aStackCostume[j]);
        };
    };

    CGameData::Attribute().SetVirtualPad(CController::CONTROLLER_LOCKED_ON_VIRTUAL);

    return true;
};


void CPlayerSelectWorkPool::LimitCheck(void)
{
    int32 iLockedCounter = 0;

    for (int32 i = 0; i < CController::Max(); ++i)
    {
        if (CController::IsLocked(i))
            ++iLockedCounter;
    };

    iLockedCounter = Clamp(iLockedCounter, 0, static_cast<int32>(GAMETYPES::PLAYERS_MAX));

    int32 iSelectMax = GAMETYPES::PLAYERS_MAX;
#if defined(TARGET_PC)
    if (CPCModFeatures::IsFreeCharacterSelectEnabled())
    {
        int32 maxRoster = GetMaxFreeRosterCount();
        iSelectMax = (iLockedCounter > 0) ? (maxRoster - (iLockedCounter - 1)) : maxRoster;
        if (iSelectMax < 1)
            iSelectMax = 1;
    }
    else
#endif /* defined(TARGET_PC) */
    if (iLockedCounter)
        iSelectMax = (GAMETYPES::PLAYERS_MAX - (iLockedCounter - 1));

    for (int32 i = 0; i < COUNT_OF(m_aPlayerInfo); ++i)
    {
        while (m_aPlayerInfo[i].m_iCharacterNum > iSelectMax)
            PopStackCharacter(i);

        m_aPlayerInfo[i].m_iCharacterMax = iSelectMax;
    };
};


PLAYERID::VALUE CPlayerSelectWorkPool::GetCharacterID(int32 iCursor) const
{
    ASSERT(iCursor >= 0);
    ASSERT(iCursor < PLAYERID::ID_MAX);

    return static_cast<PLAYERID::VALUE>(iCursor);
};


int32 CPlayerSelectWorkPool::GetCharacterIndex(PLAYERID::VALUE playerId) const
{
    ASSERT(playerId >= 0);
    ASSERT(playerId < PLAYERID::ID_MAX);

    return static_cast<int32>(playerId);
};


CPlayerSelectWorkPool::PLAYERINFO* CPlayerSelectWorkPool::GetPlayerInfo(int32 iPlayerNo)
{
    ASSERT(iPlayerNo >= 0);
    ASSERT(iPlayerNo < COUNT_OF(m_aPlayerInfo));

    return &m_aPlayerInfo[iPlayerNo];
};


int32 CPlayerSelectWorkPool::GetRealCursor(int32 iPlayerNo) const
{
    ASSERT(iPlayerNo >= 0);
    ASSERT(iPlayerNo < COUNT_OF(m_aPlayerInfo));

    return (m_aPlayerInfo[iPlayerNo].m_iCursor +
            (m_aPlayerInfo[iPlayerNo].m_iAlternative == 1 ? 4 : 0));
};


int32 CPlayerSelectWorkPool::GetVisualCursor(int32 iPlayerNo) const
{
    if (IsShredderSelected(iPlayerNo))
        return 8;

    return GetRealCursor(iPlayerNo);
};


bool CPlayerSelectWorkPool::IsShredderSelected(int32 iPlayerNo) const
{
#if defined(TARGET_PC)
    return ((m_aPlayerInfo[iPlayerNo].m_iCursor == 0) &&
            (m_aPlayerInfo[iPlayerNo].m_iAlternative == 2) &&
            (CPCModFeatures::IsPlayableShredderEnabled() ||
             CPCModFeatures::IsFreeCharacterSelectEnabled()));
#else /* defined(TARGET_PC) */
    (void)iPlayerNo;
    return false;
#endif /* defined(TARGET_PC) */
};


bool CPlayerSelectWorkPool::IsCharacterTaken(int32 iCursor, int32 iAlternative) const
{
    const bool selectingShredder = (iCursor == 0) && (iAlternative == 2) && IsAlternativeEnabled(0, 2);
    const PLAYERID::VALUE selectedId = (selectingShredder ? PLAYERID::ID_LEO :
                                        GetCharacterID(iCursor + (iAlternative == 1 ? 4 : 0)));

    for (int32 i = 0; i < COUNT_OF(m_aPlayerInfo); ++i)
    {
        const PLAYERINFO& info = m_aPlayerInfo[i];
        for (int32 j = 0; j < info.m_iCharacterNum; ++j)
        {
            if (info.m_aStackPlayerID[j] != selectedId)
                continue;

            const bool existingShredder = (info.m_aStackCostume[j] == GAMETYPES::COSTUME_SHREDDER);
            if (selectingShredder == existingShredder)
                return true;
        };
    };

    return false;
};


bool CPlayerSelectWorkPool::IsColumnFullyTaken(int32 iCursor) const
{
    for (int32 alt = 0; alt <= 2; ++alt)
    {
        if (IsAlternativeEnabled(iCursor, alt) && !IsCharacterTaken(iCursor, alt))
            return false;
    };

    return true;
};


bool CPlayerSelectWorkPool::IsCurrentSelectionTaken(int32 iPlayerNo) const
{
    return IsCharacterTaken(m_aPlayerInfo[iPlayerNo].m_iCursor,
                            m_aPlayerInfo[iPlayerNo].m_iAlternative);
};


bool CPlayerSelectWorkPool::IsAlternativeEnabled(int32 iCursor, int32 iAlternative) const
{
    if (iAlternative == 0)
        return true;

    if (iAlternative == 1)
#if defined(TARGET_PC)
        return (CPCModFeatures::IsFreeCharacterSelectEnabled() ||
                m_aCharacterInfo[iCursor + 4].m_bEnable);
#else /* defined(TARGET_PC) */
        return m_aCharacterInfo[iCursor + 4].m_bEnable;
#endif /* defined(TARGET_PC) */

#if defined(TARGET_PC)
    return ((iCursor == 0) && (iAlternative == 2) &&
            (CPCModFeatures::IsPlayableShredderEnabled() ||
             CPCModFeatures::IsFreeCharacterSelectEnabled()));
#else /* defined(TARGET_PC) */
    return false;
#endif /* defined(TARGET_PC) */
};


void CPlayerSelectWorkPool::CycleAlternative(int32 iPlayerNo, int32 iDirection)
{
    PLAYERINFO* pPlayerInfo = GetPlayerInfo(iPlayerNo);
    const int32 iCount = IsAlternativeEnabled(pPlayerInfo->m_iCursor, 2) ? 3 : 2;
    int32 iAlternative = pPlayerInfo->m_iAlternative;

    for (int32 i = 0; i < iCount; ++i)
    {
        iAlternative = (iAlternative + iDirection + iCount) % iCount;
        if (IsAlternativeEnabled(pPlayerInfo->m_iCursor, iAlternative))
        {
            pPlayerInfo->m_iAlternative = iAlternative;
            CGameSound::PlaySE(SDCODE_SE(4100));
            return;
        };
    };
};


int32 CPlayerSelectWorkPool::GetMaxFreeRosterCount(void) const
{
    int32 count = 0;
    for (int32 c = 0; c < 4; ++c)
    {
        for (int32 alt = 0; alt <= 2; ++alt)
        {
            if (IsAlternativeEnabled(c, alt))
                ++count;
        };
    };
    return (count > GAMETYPES::ROSTER_MAX) ? GAMETYPES::ROSTER_MAX : count;
};


bool CPlayerSelectWorkPool::AreAllActivePlayersReady(void) const
{
    int32 activeCount = 0;
    for (int32 i = 0; i < COUNT_OF(m_aPlayerInfo); ++i)
    {
        if (m_aPlayerInfo[i].m_state == PLAYERINFO::STATE_ACTIVE)
        {
            ++activeCount;
            if (m_aPlayerInfo[i].m_iCharacterNum < 1)
                return false;
        };
    };
    return (activeCount > 0) && (GetTotalCharNum() >= 1);
};


int32 CPlayerSelectWorkPool::GetTotalCharNum(void) const
{
    int32 iResult = 0;
    
    for (int32 i = 0; i < COUNT_OF(m_aPlayerInfo); ++i)
        iResult += m_aPlayerInfo[i].m_iCharacterNum;

    return iResult;
};


bool CPlayerSelectWorkPool::IsCostumeTaken(int32 iCursor, GAMETYPES::COSTUME Costume) const
{
    SECRETID::VALUE secretId = SECRETID::ID_NONE;

    switch (Costume)
    {
    case GAMETYPES::COSTUME_SAMURAI:
        {
            switch (GetCharacterID(iCursor))
            {
            case PLAYERID::ID_LEO:
                secretId = SECRETID::ID_HOME_SAMURAI_LEO;
                break;
            case PLAYERID::ID_RAP: secretId = SECRETID::ID_HOME_SAMURAI_RAP; break;
            case PLAYERID::ID_MIC: secretId = SECRETID::ID_HOME_SAMURAI_MIC; break;
            case PLAYERID::ID_DON: secretId = SECRETID::ID_HOME_SAMURAI_DON; break;
            case PLAYERID::ID_KAR:
                // R1 selects the boss-model Karai variant when the T2 Core flag is set.
#if defined(TARGET_PC)
                return CPCModFeatures::IsKaraiBossVariantEnabled();
#else /* defined(TARGET_PC) */
                return false;
#endif /* defined(TARGET_PC) */
            default: break;
            };
        }
        break;
        
    case GAMETYPES::COSTUME_NEXUS:
        {
            switch (GetCharacterID(iCursor))
            {
            case PLAYERID::ID_LEO: secretId = SECRETID::ID_HOME_NEXUS_LEO; break;
            case PLAYERID::ID_RAP: secretId = SECRETID::ID_HOME_NEXUS_RAP; break;
            case PLAYERID::ID_MIC: secretId = SECRETID::ID_HOME_NEXUS_MIC; break;
            case PLAYERID::ID_DON: secretId = SECRETID::ID_HOME_NEXUS_DON; break;
            default: break;
            };
        }
        break;

    default:
        break;
    };

    if (secretId == SECRETID::ID_NONE)
        return false;

    return CGameData::Record().Secret().IsUnlockedSecret(secretId);
};


bool CPlayerSelectWorkPool::DecideCheck(void) const
{
    int32 iTotalCharacterNum = GetTotalCharNum();

#if defined(TARGET_PC)
    if (CPCModFeatures::IsFreeCharacterSelectEnabled())
        return AreAllActivePlayersReady() && (m_bManualDecide || (iTotalCharacterNum >= GetMaxFreeRosterCount()));
#endif /* defined(TARGET_PC) */

    return (iTotalCharacterNum >= m_nChrMax ? true : false);
};


bool CPlayerSelectWorkPool::IsDecideCheck(void) const
{
    return m_bDecideCheck;
};


bool CPlayerSelectWorkPool::ReturnCheck(void) const
{
    return false;
};


bool CPlayerSelectWorkPool::IsReturnCheck(void) const
{
    return m_bReturnCheck;
};


void CPlayerSelectWorkPool::UpdatePressStartAnim(int32 iPlayerNo)
{
    PLAYERINFO* pPlayerInfo = GetPlayerInfo(iPlayerNo);

    if (pPlayerInfo->m_bAnimPressStartHold)
    {
        float fDuration = ANIM_DURATION_FRAMES(15);
#ifdef TMNT2_BUILD_EU
        fDuration = ANIM_DURATION_FRAMES(24);
#endif /* TMNT2_BUILD_EU */

        pPlayerInfo->m_fAnimPressStartDuration = fDuration;
        pPlayerInfo->m_fAnimPressStartCnt += CScreen::TimerStride();

        if (pPlayerInfo->m_fAnimPressStartCnt >= pPlayerInfo->m_fAnimPressStartDuration)
        {
            pPlayerInfo->m_fAnimPressStartCnt = 0.0f;
            pPlayerInfo->m_bAnimPressStartAlphaIn = !pPlayerInfo->m_bAnimPressStartAlphaIn;
        };
    }
    else
    {
        float fDuration = ANIM_DURATION_FRAMES(12);
#ifdef TMNT2_BUILD_EU
        fDuration = ANIM_DURATION_FRAMES(24);
#endif /* TMNT2_BUILD_EU */
        
        pPlayerInfo->m_fAnimPressStartDuration = fDuration;
        pPlayerInfo->m_fAnimPressStartCnt += CScreen::TimerStride();

        if (pPlayerInfo->m_fAnimPressStartCnt >= pPlayerInfo->m_fAnimPressStartDuration)
            pPlayerInfo->m_bAnimPressStartHold = true;
    };
};


void CPlayerSelectWorkPool::UpdateChrChangeAnim(int32 iPlayerNo)
{
    PLAYERINFO* pPlayerInfo = GetPlayerInfo(iPlayerNo);

    float fDuration = ANIM_DURATION_FRAMES(15);
#ifdef TMNT2_BUILD_EU
    fDuration = ANIM_DURATION_FRAMES(24);
#endif /* TMNT2_BUILD_EU */
    pPlayerInfo->m_fAnimCharChangeDuration = fDuration;

    if (pPlayerInfo->m_iCursorDisplay != pPlayerInfo->m_iCursor)
    {
        if (pPlayerInfo->m_fAnimCharChangeCnt >= pPlayerInfo->m_fAnimCharChangeDuration)
        {
            pPlayerInfo->m_iCursorDisplay = pPlayerInfo->m_iCursor;
        }
        else
        {
            pPlayerInfo->m_fAnimCharChangeCnt += CScreen::TimerStride();
            pPlayerInfo->m_fAnimCharChangeCnt = Clamp(pPlayerInfo->m_fAnimCharChangeCnt,
                                                      pPlayerInfo->m_fAnimCharChangeCnt,
                                                      pPlayerInfo->m_fAnimCharChangeDuration);
        };
    }
    else
    {
        pPlayerInfo->m_fAnimCharChangeCnt = pPlayerInfo->m_fAnimCharChangeDuration;
    };
};


void CPlayerSelectWorkPool::UpdateWakuSelAnim(int32 iPlayerNo)
{    
    PLAYERINFO* pPlayerInfo = GetPlayerInfo(iPlayerNo);

    pPlayerInfo->m_fAnimWakuSelDuration = ANIM_DURATION_FRAMES(30);
    pPlayerInfo->m_fAnimWakuSelCnt += CScreen::TimerStride();

    if (pPlayerInfo->m_fAnimWakuSelCnt >= pPlayerInfo->m_fAnimWakuSelDuration)
    {
        pPlayerInfo->m_fAnimWakuSelCnt = 0.0f;
        pPlayerInfo->m_bAnimWakuSelAlphaIn = !pPlayerInfo->m_bAnimWakuSelAlphaIn;
    };
};


void CPlayerSelectWorkPool::UpdateCursorSelAnim(int32 iPlayerNo)
{
    PLAYERINFO* pPlayerInfo = GetPlayerInfo(iPlayerNo);

    float fDuration = ANIM_DURATION_FRAMES(15);
#ifdef TMNT2_BUILD_EU
    fDuration = ANIM_DURATION_FRAMES(24);    
#endif /* TMNT2_BUILD_EU */
    
    pPlayerInfo->m_fAnimCursorDuration = fDuration;
    pPlayerInfo->m_fAnimCursorCnt += CScreen::TimerStride();

    if (pPlayerInfo->m_fAnimCursorCnt >= pPlayerInfo->m_fAnimCursorDuration)
    {
        pPlayerInfo->m_fAnimCursorCnt = 0.0f;
        pPlayerInfo->m_bAnimCursorAlphaIn = !pPlayerInfo->m_bAnimCursorAlphaIn;
    };
};


/*static*/ CProcess* CCharacterSelectSequence::Instance(void)
{
    return new CCharacterSelectSequence;
};


CCharacterSelectSequence::CCharacterSelectSequence(void)
: CAnim2DSequence("charselect")
, m_pWorkPool(nullptr)
{
    ;
};


CCharacterSelectSequence::~CCharacterSelectSequence(void)
{
    ASSERT(!m_pWorkPool);
};


bool CCharacterSelectSequence::OnAttach(const void* pParam)
{
    CSystem2D::SetLayerDepth(1.01f);

    m_pWorkPool = new CPlayerSelectWorkPool;
    m_pWorkPool->Attach();

#ifdef TMNT2_TRIAL
    CTimeoutProcess::Enable(this, true);
    CTimeoutProcess::Start(this);
#endif /* TMNT2_TRIAL */
    
    CGameData::Attribute().SetInteractive(true);
    
    UnlockAllControllers();
    m_pWorkPool->LimitCheck();
    
#ifdef TMNT2_BUILD_EU
    CDataLoader::Regist(FPATH("Common/Menu/CharacterSelect/CharSelect.lpac"));
    return CAnim2DSequence::OnAttach(FPATH_LANG("Language/English/CharSelect/CharSelect.lpac"));
#else /* TMNT2_BUILD_EU */
    return CAnim2DSequence::OnAttach(FPATH("Common/Menu/CharacterSelect/CharSelect.lpac"));
#endif /* TMNT2_BUILD_EU */
};


void CCharacterSelectSequence::OnDetach(void)
{
    CAnim2DSequence::OnDetach();
    
    CGameData::Attribute().SetInteractive(false);

    if (m_pWorkPool)
    {
        m_pWorkPool->Detach();
        delete m_pWorkPool;
        m_pWorkPool = nullptr;
    };

    CSystem2D::SetLayerDepth(1.0f);
};


void CCharacterSelectSequence::OnMove(bool bRet, const void* pReturnValue)
{
    switch (AnimStep())
    {
    case ANIMSTEP_FADEIN:
        {
            m_pWorkPool->Move();
            
            if (!CScreenFade::IsFading())
                CGameSound::PlayBGM(SDCODE_BGM(12321));
        }
        break;
    
    case ANIMSTEP_DRAW:
        {
            m_pWorkPool->Move();

            if (m_pWorkPool->IsReturnCheck())
            {
                CGameSound::FadeOut(CGameSound::FADESPEED_SLOW);
                CGameSound::PlaySE(SDCODE_SE(4097));
                BeginFadeOut();                
                break;
            };

            if (m_pWorkPool->IsDecideCheck() &&
                CController::GetDigitalTrigger(CController::CONTROLLER_LOCKED_ON_VIRTUAL, CController::DIGITAL_OK) &&
                m_pWorkPool->Decide())
            {
                CGameSound::FadeOut(CGameSound::FADESPEED_SLOW);
                CGameSound::PlaySE(SDCODE_SE(4101));
                BeginFadeOut();
                break;
            };

            if (CController::GetDigitalTrigger(CController::CONTROLLER_UNLOCKED_ON_VIRTUAL, CController::DIGITAL_START))
            {
                if (LockTriggeredController(CController::DIGITAL_START) != -1)
                {
                    m_pWorkPool->LimitCheck();
                    CGameSound::PlaySE(SDCODE_SE(4098));
                };
            }
            else if (CController::GetDigitalTrigger(CController::CONTROLLER_UNLOCKED_ON_VIRTUAL, CController::DIGITAL_OK))
            {
                if (LockTriggeredController(CController::DIGITAL_OK) != -1)
                {
                    m_pWorkPool->LimitCheck();
                    CGameSound::PlaySE(SDCODE_SE(4098));
                };
            };
        }
        break;

    case ANIMSTEP_END:
        {
            if (m_pWorkPool->IsReturnCheck())
                Ret(reinterpret_cast<const void*>(PROCLABEL_SEQ_TITLE));
            else
                Ret();
        }
        break;

    default:
        break;
    };

    CAnim2DSequence::OnMove(bRet, pReturnValue);
};


void CCharacterSelectSequence::OnDraw(void) const
{
    CAnim2DSequence::OnDraw();
    CRenderStateManager::SetDefault();

    if (CAnim2DSequence::IsDrawing())
    {
        m_pWorkPool->Setting();
        m_pWorkPool->Draw();
        CRenderStateManager::SetDefault();
    };
};


void CCharacterSelectSequence::BeginFadeIn(void)
{
#ifdef TMNT2_BUILD_EU
    Animation2D().SetText("CHARSEL_TITLE", CGameText::GetText(GAMETEXT_CHRSEL_TIT));
#else /* TMNT2_BUILD_EU */    
    Animation2D().SetText("#@OK  '@CANCEL", "#@OK  ;@CANCEL");
#endif /* TMNT2_BUILD_EU */
    
    CAnim2DSequence::BeginFadeIn();
};
