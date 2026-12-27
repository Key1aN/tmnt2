#include "NexusMenuSequence.hpp"
#include "RogueNexus.hpp"

#include "Game/Component/GameData/GameData.hpp"
#include "Game/Component/GameMain/AreaInfo.hpp"
#include "Game/Component/GameMain/NexusInfo.hpp"
#include "Game/System/Sound/GameSound.hpp"
#include "Game/System/2d/Animation2D.hpp"
#include "Game/System/2d/GameFont.hpp"
#include "Game/System/2d/MenuController.hpp"
#include "Game/System/2d/MenuSound.hpp"
#include "Game/System/DataLoader/DataLoader.hpp"
#include "Game/System/Misc/Gamepad.hpp"
#include "Game/System/Misc/ScreenFade.hpp"
#include "Game/System/Text/GameText.hpp"
#include "Game/System/Texture/TextureManager.hpp"
#include "System/Common/Controller.hpp"
#include "System/Common/Screen.hpp"
#include "System/Common/Sprite.hpp"
#include "System/Common/System2D.hpp"
#include "System/Common/TextData.hpp"
#if defined(TARGET_PC)
#include "System/PC/PCModFeatures.hpp"
#endif /* defined(TARGET_PC) */

#include <cmath>
#include "rt2d.h"


static const char* s_apszTournamentFlagTexName[] =
{
    "nexusmenu_105",
    "nexusmenu_088",
    "nexusmenu_095",
    "nexusmenu_100",
};

static const char* s_apszTournamentLabelTexName[] =
{
    "nexusmenu_107",
    "nexusmenu_092",
    "nexusmenu_097",
    "nexusmenu_102",
};


static const char* s_apszKittyTexInfo[] =
{
#ifdef TMNT2_BUILD_EU
    "nexusmenu_185",
    "bt_mak_chara_101",
    "bt_mak_chara_101_k",
    "nexusmenu_187",
    "bt_mak_chara_102",
    "bt_mak_chara_102_k",
    "nexusmenu_189",
    "bt_mak_chara_103",
    "bt_mak_chara_103_k",
    "nexusmenu_191",
    "bt_mak_chara_104",
    "bt_mak_chara_104_k",
    "nexusmenu_193",
    "bt_mak_chara_105",
    "bt_mak_chara_105_k",
    "nexusmenu_147",
    "bt_mak_chara_106",
    "bt_mak_chara_106_k",
    "nexusmenu_149",
    "bt_mak_chara_107",
    "bt_mak_chara_107_k",
    "nexusmenu_151",
    "bt_mak_chara_108",
    "bt_mak_chara_108_k",
    "nexusmenu_153",
    "bt_mak_chara_109",
    "bt_mak_chara_109_k",
    "nexusmenu_155",
    "bt_mak_chara_110",
    "bt_mak_chara_110_k",
#else /* TMNT2_BUILD_EU */
    "nexusmenu_186",
    "bt_mak_chara_101",
    "bt_mak_chara_101_k",
    "nexusmenu_188",
    "bt_mak_chara_102",
    "bt_mak_chara_102_k",
    "nexusmenu_190",
    "bt_mak_chara_103",
    "bt_mak_chara_103_k",
    "nexusmenu_192",
    "bt_mak_chara_104",
    "bt_mak_chara_104_k",
    "nexusmenu_194",
    "bt_mak_chara_105",
    "bt_mak_chara_105_k",
    "nexusmenu_148",
    "bt_mak_chara_106",
    "bt_mak_chara_106_k",
    "nexusmenu_150",
    "bt_mak_chara_107",
    "bt_mak_chara_107_k",
    "nexusmenu_152",
    "bt_mak_chara_108",
    "bt_mak_chara_108_k",
    "nexusmenu_154",
    "bt_mak_chara_109",
    "bt_mak_chara_109_k",
    "nexusmenu_156",
    "bt_mak_chara_110",
    "bt_mak_chara_110_k",
#endif /* TMNT2_BUILD_EU */
};


static const char* s_apszMonsterTexInfo[] =
{
#ifdef TMNT2_BUILD_EU
    "nexusmenu_275",
    "bt_mak_chara_201",
    "bt_mak_chara_201_k",
    "nexusmenu_277",
    "bt_mak_chara_202",
    "bt_mak_chara_202_k",
    "nexusmenu_279",
    "bt_mak_chara_203",
    "bt_mak_chara_203_k",
    "nexusmenu_281",
    "bt_mak_chara_204",
    "bt_mak_chara_204_k",
    "nexusmenu_283",
    "bt_mak_chara_205",
    "bt_mak_chara_205_k",
    "nexusmenu_238",
    "bt_mak_chara_206",
    "bt_mak_chara_206_k",
    "nexusmenu_240",
    "bt_mak_chara_207",
    "bt_mak_chara_207_k",
    "nexusmenu_242",
    "bt_mak_chara_208",
    "bt_mak_chara_208_k",
    "nexusmenu_244",
    "bt_mak_chara_209",
    "bt_mak_chara_209_k",
    "nexusmenu_246",
    "bt_mak_chara_210",
    "bt_mak_chara_210_k",
#else /* TMNT2_BUILD_EU */
    "nexusmenu_277",
    "bt_mak_chara_201",
    "bt_mak_chara_201_k",
    "nexusmenu_279",
    "bt_mak_chara_202",
    "bt_mak_chara_202_k",
    "nexusmenu_281",
    "bt_mak_chara_203",
    "bt_mak_chara_203_k",
    "nexusmenu_283",
    "bt_mak_chara_204",
    "bt_mak_chara_204_k",
    "nexusmenu_285",
    "bt_mak_chara_205",
    "bt_mak_chara_205_k",
    "nexusmenu_240",
    "bt_mak_chara_206",
    "bt_mak_chara_206_k",
    "nexusmenu_242",
    "bt_mak_chara_207",
    "bt_mak_chara_207_k",
    "nexusmenu_244",
    "bt_mak_chara_208",
    "bt_mak_chara_208_k",
    "nexusmenu_246",
    "bt_mak_chara_209",
    "bt_mak_chara_209_k",
    "nexusmenu_248",
    "bt_mak_chara_210",
    "bt_mak_chara_210_k",
#endif /* TMNT2_BUILD_EU */
};


static const char* s_apszFootTexInfo[] =
{
#ifdef TMNT2_BUILD_EU
    "nexusmenu_355",
    "bt_mak_chara_301",
    "bt_mak_chara_301_k",
    "nexusmenu_357",
    "bt_mak_chara_302",
    "bt_mak_chara_302_k",
    "nexusmenu_359",
    "bt_mak_chara_303",
    "bt_mak_chara_303_k",
    "nexusmenu_361",
    "bt_mak_chara_304",
    "bt_mak_chara_304_k",
    "nexusmenu_363",
    "bt_mak_chara_305",
    "bt_mak_chara_305_k",
    "nexusmenu_318",
    "bt_mak_chara_306",
    "bt_mak_chara_306_k",
    "nexusmenu_320",
    "bt_mak_chara_307",
    "bt_mak_chara_307_k",
    "nexusmenu_322",
    "bt_mak_chara_308",
    "bt_mak_chara_308_k",
    "nexusmenu_324",
    "bt_mak_chara_309",
    "bt_mak_chara_309_k",
    "nexusmenu_326",
    "bt_mak_chara_310",
    "bt_mak_chara_310_k",
#else /* TMNT2_BUILD_EU */
    "nexusmenu_357",
    "bt_mak_chara_301",
    "bt_mak_chara_301_k",
    "nexusmenu_359",
    "bt_mak_chara_302",
    "bt_mak_chara_302_k",
    "nexusmenu_361",
    "bt_mak_chara_303",
    "bt_mak_chara_303_k",
    "nexusmenu_363",
    "bt_mak_chara_304",
    "bt_mak_chara_304_k",
    "nexusmenu_365",
    "bt_mak_chara_305",
    "bt_mak_chara_305_k",
    "nexusmenu_320",
    "bt_mak_chara_306",
    "bt_mak_chara_306_k",
    "nexusmenu_322",
    "bt_mak_chara_307",
    "bt_mak_chara_307_k",
    "nexusmenu_324",
    "bt_mak_chara_308",
    "bt_mak_chara_308_k",
    "nexusmenu_326",
    "bt_mak_chara_309",
    "bt_mak_chara_309_k",
    "nexusmenu_328",
    "bt_mak_chara_310",
    "bt_mak_chara_310_k",
#endif /* TMNT2_BUILD_EU */
};


static const char* s_apszBattleNexusTexInfo[] =
{
#ifdef TMNT2_BUILD_EU
    "nexusmenu_433",
    "bt_mak_chara_401",
    "bt_mak_chara_401_k",
    "nexusmenu_435",
    "bt_mak_chara_402",
    "bt_mak_chara_402_k",
    "nexusmenu_437",
    "bt_mak_chara_403",
    "bt_mak_chara_403_k",
    "nexusmenu_439",
    "bt_mak_chara_404",
    "bt_mak_chara_404_k",
    "nexusmenu_441",
    "bt_mak_chara_405",
    "bt_mak_chara_405_k",
    "nexusmenu_398",
    "bt_mak_chara_406",
    "bt_mak_chara_406_k",
    "nexusmenu_400",
    "bt_mak_chara_407",
    "bt_mak_chara_407_k",
    "nexusmenu_402",
    "bt_mak_chara_408",
    "bt_mak_chara_408_k",
    "nexusmenu_404",
    "bt_mak_chara_409",
    "bt_mak_chara_409_k",
    "nexusmenu_406",
    "bt_mak_chara_410",
    "bt_mak_chara_410_k",
#else /* TMNT2_BUILD_EU */
    "nexusmenu_435",
    "bt_mak_chara_401",
    "bt_mak_chara_401_k",
    "nexusmenu_437",
    "bt_mak_chara_402",
    "bt_mak_chara_402_k",
    "nexusmenu_439",
    "bt_mak_chara_403",
    "bt_mak_chara_403_k",
    "nexusmenu_441",
    "bt_mak_chara_404",
    "bt_mak_chara_404_k",
    "nexusmenu_443",
    "bt_mak_chara_405",
    "bt_mak_chara_405_k",
    "nexusmenu_400",
    "bt_mak_chara_406",
    "bt_mak_chara_406_k",
    "nexusmenu_402",
    "bt_mak_chara_407",
    "bt_mak_chara_407_k",
    "nexusmenu_404",
    "bt_mak_chara_408",
    "bt_mak_chara_408_k",
    "nexusmenu_406",
    "bt_mak_chara_409",
    "bt_mak_chara_409_k",
    "nexusmenu_408",
    "bt_mak_chara_410",
    "bt_mak_chara_410_k",
#endif /* TMNT2_BUILD_EU */
};


static_assert((COUNT_OF(s_apszKittyTexInfo) / 3)       == GAMETYPES::STAGE_MAX, "string table incorrect");
static_assert((COUNT_OF(s_apszMonsterTexInfo) / 3)     == GAMETYPES::STAGE_MAX, "string table incorrect");
static_assert((COUNT_OF(s_apszFootTexInfo) / 3)        == GAMETYPES::STAGE_MAX, "string table incorrect");
static_assert((COUNT_OF(s_apszBattleNexusTexInfo) / 3) == GAMETYPES::STAGE_MAX, "string table incorrect");


/*static*/ CProcess* CNexusMenuSequence::Instance(void)
{
    return new CNexusMenuSequence;
};


CNexusMenuSequence::CNexusMenuSequence(void)
: CAnim2DSequence("nexusmenu")
, m_nexusmenu(NEXUSMENU_NONE)
, m_bChaosCarousel(false)
, m_bInInfo(false)
, m_bExiting(false)
, m_iLogicalTourney(0)
, m_fDisplayAngle(0.0f)
, m_fTargetAngle(0.0f)
, m_fArrowPulse(0.0f)
, m_pPrizeHeaderObj(nullptr)
, m_apPrizeObj()
, m_apTourneyFlagTex()
, m_apTourneyLabelTex()
, m_pArrowLeftTex(nullptr)
, m_pArrowRightTex(nullptr)
{
    ;
};


CNexusMenuSequence::~CNexusMenuSequence(void)
{
    ;
};


bool CNexusMenuSequence::OnAttach(const void* pParam)
{
    CRogueNexus::EndRun();
    m_nexusmenu = NEXUSMENU_NONE;

#ifdef TMNT2_BUILD_EU
    CDataLoader::Regist(FPATH("Common/Nexus/NexusMenu.lpac"));
    return CAnim2DSequence::OnAttach(FPATH_LANG("Language/English/NexusMenu/NexusMenu.lpac"));
#else /* TMNT2_BUILD_EU */
    return CAnim2DSequence::OnAttach(FPATH("Common/Nexus/NexusMenu.lpac"));
#endif /* TMNT2_BUILD_EU */
};


void CNexusMenuSequence::OnDetach(void)
{
    CMenuController::KeyUnlock(CController::DIGITAL_OK);
    CMenuController::KeyUnlock(CController::DIGITAL_CANCEL);
    CMenuController::KeyUnlock(CController::DIGITAL_LLEFT);
    CMenuController::KeyUnlock(CController::DIGITAL_LRIGHT);
    CMenuController::KeyUnlock(IPadFunctionMask(IPad::FUNCTION_GUARD));
    CGameSound::Stop();
    CAnim2DSequence::OnDetach();
};


void CNexusMenuSequence::OnMove(bool bRet, const void* pReturnValue)
{
    switch (AnimStep())
    {
    case ANIMSTEP_FADEIN:
        {
            if (!CScreenFade::IsFading())
                CGameSound::PlayBGM(SDCODE_BGM(12321));
        }
        break;

    case ANIMSTEP_DRAW:
        {
            if (m_bChaosCarousel)
                UpdateChaosCarousel();
            else
                MessageProc();
        }
        break;

    case ANIMSTEP_END:
        {
            CGameSound::FadeOut(CGameSound::FADESPEED_SLOW);

            if (m_nexusmenu == NEXUSMENU_EXIT)
            {
                Ret();
            }
            else
            {
                AREAID::VALUE idArea = AREAID::ID_NONE;

                switch (m_nexusmenu)
                {
                case NEXUSMENU_KITTY_OPEN:
                    idArea = AREAID::ID_AREA60_A;
                    break;

                case NEXUSMENU_MONSTER_OPEN:
                    idArea = AREAID::ID_AREA60_B;
                    break;

                case NEXUSMENU_FOOT_COMBAT:
                    idArea = AREAID::ID_AREA60_C;
                    break;

                case NEXUSMENU_BATTLE_NEXUS:
                    idArea = AREAID::ID_AREA60_D;
                    break;

                case NEXUSMENU_ROGUE_NEXUS:
                    CRogueNexus::BeginRun();
                    idArea = AREAID::ID_AREA60_D;
                    break;

                default:
                    ASSERT(false);
                    break;
                };

                GAMETYPES::NEXUSID idNexus = CAreaInfo::GetNexusID(idArea);
                ASSERT(idNexus >= 0);
                ASSERT(idNexus < GAMETYPES::NEXUSID_NUM);

                if (!CRogueNexus::IsActive())
                    CGameData::Record().Nexus().SetTournamentState(idNexus, CNexusRecord::STATE_NORMAL);
                CGameData::PlayParam().SetStartArea(idArea, 0);

                Ret();
            };
        }
        break;

    default:
        break;
    };

    CAnim2DSequence::OnMove(bRet, pReturnValue);

    if (m_bChaosCarousel && AnimStep() == ANIMSTEP_DRAW)
        HideFlashCarouselObjects();
};


void CNexusMenuSequence::OnDraw(void) const
{
    if (m_bChaosCarousel)
        HideFlashCarouselObjects();

    CAnim2DSequence::OnDraw();

    if (m_bChaosCarousel && IsDrawing())
    {
        if (CSystem2D::BeginScene())
        {
            CSystem2D::PushRenderState();
            DrawFiveFlagCarousel();
            if (m_bInInfo)
                DrawInfoOverlay();
            CSystem2D::PopRenderState();
            CSystem2D::EndScene();
        };
    };

#if defined(TARGET_PC)
    if (CPCModFeatures::IsNexusChaosEnabled() && !m_bChaosCarousel)
    {
        CSystem2D::PushRenderState();
        CGameFont::SetHeightScaled(1.75f);
        CGameFont::SetRGBA(80, 235, 255, 255);
        CGameFont::Show(UTEXT("FIFTH BATTLE: NEXUS CHAOS"), -270.0f, 190.0f);
        CGameFont::SetHeightScaled(1.35f);
        CGameFont::SetRGBA(255, 255, 255, 255);
        CGameFont::Show(UTEXT("SELECT: randomized 10-round run"), -270.0f, 214.0f);
        CSystem2D::PopRenderState();
    };
#endif /* defined(TARGET_PC) */

#ifdef TMNT2_BUILD_EU
    CSystem2D::PushRenderState();

    CGameFont::SetHeightScaled(2.0f);
    CGameFont::SetRGBA(255, 255, 255, 255);

    const wchar* pwszText = CGameText::GetText(GAMETEXT_EU_HELP_17);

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

    CSystem2D::PopRenderState();
#endif /* TMNT2_BUILD_EU */
};


void CNexusMenuSequence::BeginFadeIn(void)
{
    CTextureManager::SetCurrentTextureSet("nexusmenu");

    static const char* s_apszPrizeNames[4][2] =
    {
        { "k_prize1", "k_prize2" },
        { "m_prize1", "m_prize2" },
        { "f_prize1", "f_prize2" },
        { "b_prize1", "b_prize2" },
    };

    m_pPrizeHeaderObj = Animation2D().FindStringObject("Prize");
    for (int32 i = 0; i < 4; ++i)
    {
        m_apPrizeObj[i][0] = Animation2D().FindStringObject(s_apszPrizeNames[i][0]);
        m_apPrizeObj[i][1] = Animation2D().FindStringObject(s_apszPrizeNames[i][1]);
    };

    ReplaceText();
    ReplaceTexture();

    // Call base first so CAnimation2D::Start() initializes the scene and UTF-16 strings.
    CAnim2DSequence::BeginFadeIn();

    InitChaosCarousel();
};


void CNexusMenuSequence::ReplaceText(void)
{
    static const int32 TOURNEYPRIZE_NUM = 2;
    
    const wchar* apwszTournamentPrizeOpen[] =
    {
        CGameText::GetText(GAMETEXT_PRIZE_CRY),
        CGameText::GetText(GAMETEXT_AT_SEARCH),

        CGameText::GetText(GAMETEXT_PRIZE_CRY),
        CGameText::GetText(GAMETEXT_EMPTY),

        CGameText::GetText(GAMETEXT_PRIZE_CRY),
        CGameText::GetText(GAMETEXT_PRIZE_ANTIQ),

        CGameText::GetText(GAMETEXT_PRIZE_CRY),
        CGameText::GetText(GAMETEXT_PRIZE_ANTIQ),
    };

    const wchar* apwszTournamentPrizeCleared[] =
    {
        CGameText::GetText(GAMETEXT_PRIZE_DEKU),
        CGameText::GetText(GAMETEXT_EMPTY),

        CGameText::GetText(GAMETEXT_PRIZE_DEKU),
        CGameText::GetText(GAMETEXT_EMPTY),

        CGameText::GetText(GAMETEXT_PRIZE_DEKU),
        CGameText::GetText(GAMETEXT_EMPTY),

        CGameText::GetText(GAMETEXT_PRIZE_DEKU),
        CGameText::GetText(GAMETEXT_EMPTY),
    };

    const char* apszTournamentHeadLabel[] =
    {
        "k_",	// KITTY
        "m_",	// MONSTER
        "f_",	// FOOT
        "b_",	// BATTLE NEXUS
    };

    static_assert(COUNT_OF(apszTournamentHeadLabel)     == GAMETYPES::NEXUSID_NUM, "table incorrect");
    static_assert(COUNT_OF(apwszTournamentPrizeOpen)    == (GAMETYPES::NEXUSID_NUM * TOURNEYPRIZE_NUM), "table incorrect");
    static_assert(COUNT_OF(apwszTournamentPrizeCleared) == (GAMETYPES::NEXUSID_NUM * TOURNEYPRIZE_NUM), "table incorrect");

    char szOrgStr[128];
    szOrgStr[0] = '\0';

    char szRepStr[128];
    szRepStr[0] = '\0';

    for (int32 i = 0; i < GAMETYPES::NEXUSID_NUM; ++i)
    {
        bool bIsTourneyCleared = false;

        if (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID(i)))
            bIsTourneyCleared = true;

        for (int32 j = 0; j < TOURNEYPRIZE_NUM; ++j)
        {
            std::sprintf(szOrgStr, "%sprize%d", apszTournamentHeadLabel[i], j + 1);

            const wchar* pwszRep = apwszTournamentPrizeOpen[(i * TOURNEYPRIZE_NUM) + j];

            if (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID(i)) == CNexusRecord::STATE_CLEAR)
                pwszRep = apwszTournamentPrizeCleared[(i * TOURNEYPRIZE_NUM) + j];

            if (bIsTourneyCleared)
                Animation2D().SetText(szOrgStr, pwszRep);
            else
                Animation2D().SetText(szOrgStr, "");
        };

        for (int32 j = 0; j < GAMETYPES::STAGE_MAX; ++j)
        {
            CGameTime clearTime = CGameData::Record().Nexus().GetStageClearTime(GAMETYPES::NEXUSID(i), j);
            std::sprintf(szOrgStr, "%stime_%d", apszTournamentHeadLabel[i], j);
            std::sprintf(szRepStr,
                         "%02d:%02d:%02d",
                         clearTime.GetHour(),
                         clearTime.GetMinute(),
                         clearTime.GetSecond());
            Animation2D().SetText(szOrgStr, szRepStr);

#ifdef TMNT2_BUILD_EU
            int32 numPlay = CGameData::Record().Nexus().GetStagePlayCount(GAMETYPES::NEXUSID(i), j);
            int32 numClear = CGameData::Record().Nexus().GetStageClearCount(GAMETYPES::NEXUSID(i), j);
            int32 clearPercent = CGameData::Record().Nexus().GetStageClearPercent(GAMETYPES::NEXUSID(i), j);

            const wchar* pwszFormat = CGameText::GetText(GAMETEXT_GG_TOURNEY_WIN);

            wchar wszRepStr[256];
            wszRepStr[0] = UCHAR('\0');
            CTextData::Sprintf(wszRepStr, pwszFormat, numClear, numPlay, clearPercent);

            std::sprintf(szOrgStr, "%swin_%d", apszTournamentHeadLabel[i], j);
            Animation2D().SetText(szOrgStr, wszRepStr);

            std::sprintf(szOrgStr, "/%sbat_%d", apszTournamentHeadLabel[i], j);
            Animation2D().SetText(szOrgStr, CGameText::GetText(GAMETEXT_EU_EMPTY));

            std::sprintf(szOrgStr, "%sper_%d", apszTournamentHeadLabel[i], j);
            Animation2D().SetText(szOrgStr, CGameText::GetText(GAMETEXT_EU_EMPTY));
#else /* TMNT2_BUILD_EU */
            int32 numClear = CGameData::Record().Nexus().GetStageClearCount(GAMETYPES::NEXUSID(i), j);
            std::sprintf(szOrgStr, "%swin_%d", apszTournamentHeadLabel[i], j);
            std::sprintf(szRepStr, "%dwins", numClear);
            Animation2D().SetText(szOrgStr, szRepStr);

            int32 numPlay = CGameData::Record().Nexus().GetStagePlayCount(GAMETYPES::NEXUSID(i), j);
            std::sprintf(szOrgStr, "/%sbat_%d", apszTournamentHeadLabel[i], j);
            std::sprintf(szRepStr, "/%d", numPlay);
            Animation2D().SetText(szOrgStr, szRepStr);

            int32 clearPercent = CGameData::Record().Nexus().GetStageClearPercent(GAMETYPES::NEXUSID(i), j);
            std::sprintf(szOrgStr, "%sper_%d", apszTournamentHeadLabel[i], j);
            std::sprintf(szRepStr, "%d%%", clearPercent);
            Animation2D().SetText(szOrgStr, szRepStr);
#endif /* TMNT2_BUILD_EU */

            std::sprintf(szOrgStr, "%steam_%d", apszTournamentHeadLabel[i], j);
            int32 maxPlayedStageNo = CGameData::Record().Nexus().GetTournamentPlayedStage(GAMETYPES::NEXUSID(i));
            if (j >= maxPlayedStageNo)
                Animation2D().SetText(szOrgStr, CGameText::GetText(GAMETEXT_DB_HATENA));
            else
                Animation2D().SetText(szOrgStr, CNexusInfo::GetTeamName(GAMETYPES::NEXUSID(i), j));
        };

        CGameTime totalClearTime = CGameData::Record().Nexus().GetTournamentClearTime(GAMETYPES::NEXUSID(i));

        char szClearTimeAsStr[64];
        szClearTimeAsStr[0] = '\0';
        std::sprintf(szClearTimeAsStr,
                     " %02d:%02d:%02d",
                     totalClearTime.GetHour(),
                     totalClearTime.GetMinute(),
                     totalClearTime.GetSecond());

        wchar wszClearTimeAsStr[64];
        wszClearTimeAsStr[0] = UCHAR('\0');
        CGameFont::ConvertToUnicode(wszClearTimeAsStr, szClearTimeAsStr);
    
        wchar wszRepStr[128];
        wszRepStr[0] = UCHAR('\0');
#ifdef TMNT2_BUILD_EU
        CTextData::Sprintf(wszRepStr, CGameText::GetText(GAMETEXT_GG_TIME), wszClearTimeAsStr);
#else /* TMNT2_BUILD_EU */
        CTextData::Sprintf(wszRepStr, UTEXT("%s%s"), CGameText::GetText(GAMETEXT_GG_TIME), wszClearTimeAsStr);
#endif /* TMNT2_BUILD_EU */

        std::sprintf(szOrgStr, "%stotaltime", apszTournamentHeadLabel[i]);

        Animation2D().SetText(szOrgStr, wszRepStr);
    };

#ifdef TMNT2_BUILD_EU
    Animation2D().SetText("NX_T_00", CGameText::GetText(GAMETEXT_GG_TOURNEY_SEL));
    Animation2D().SetText("NX_T_01", CGameText::GetText(GAMETEXT_GG_TOURNEY_JOIN));
    Animation2D().SetText("NX_T_02", CGameText::GetText(GAMETEXT_GG_PRIZE));

    Animation2D().SetText("NX_S_00", CGameText::GetText(GAMETEXT_AREA60A_NAME));
    Animation2D().SetText("NX_S_01", CGameText::GetText(GAMETEXT_AREA60B_NAME));
    Animation2D().SetText("NX_S_02", CGameText::GetText(GAMETEXT_AREA60C_NAME));
    Animation2D().SetText("NX_S_03", CGameText::GetText(GAMETEXT_AREA60D_NAME));

    Animation2D().SetTexture("nexusmenu_107", "nexus_t1");
    Animation2D().SetTexture("nexusmenu_092", "nexus_t2");
    Animation2D().SetTexture("nexusmenu_097", "nexus_t3");
    Animation2D().SetTexture("nexusmenu_102", "nexus_t4");
#endif /* TMNT2_BUILD_EU */
};


void CNexusMenuSequence::ReplaceTexture(void)
{
    if (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID_MONSTER_OPEN) == CNexusRecord::STATE_NONE)
        Animation2D().SetTexture(s_apszTournamentFlagTexName[GAMETYPES::NEXUSID_MONSTER_OPEN], "bt_flag_monster_fu");

    if (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID_FOOT_COMBAT) == CNexusRecord::STATE_NONE)
        Animation2D().SetTexture(s_apszTournamentFlagTexName[GAMETYPES::NEXUSID_FOOT_COMBAT], "bt_flag_foot_fu");

    if (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID_BATTLE_NEXUS) == CNexusRecord::STATE_NONE)
        Animation2D().SetTexture(s_apszTournamentFlagTexName[GAMETYPES::NEXUSID_BATTLE_NEXUS], "bt_flag_battle_fu");

    for (int32 i = 0, j = 0; i < CGameData::Record().Nexus().GetTournamentPlayedStage(GAMETYPES::NEXUSID_KITTY_OPEN);   ++i, j += 3)
        Animation2D().SetTexture(s_apszKittyTexInfo[j], s_apszKittyTexInfo[j + 1]);

    for (int32 i = 0, j = 0; i < CGameData::Record().Nexus().GetTournamentPlayedStage(GAMETYPES::NEXUSID_MONSTER_OPEN); ++i, j += 3)
        Animation2D().SetTexture(s_apszMonsterTexInfo[j], s_apszMonsterTexInfo[j + 1]);

    for (int32 i = 0, j = 0; i < CGameData::Record().Nexus().GetTournamentPlayedStage(GAMETYPES::NEXUSID_FOOT_COMBAT);  ++i, j += 3)
        Animation2D().SetTexture(s_apszFootTexInfo[j], s_apszFootTexInfo[j + 1]);
    
    for (int32 i = 0, j = 0; i < CGameData::Record().Nexus().GetTournamentPlayedStage(GAMETYPES::NEXUSID_BATTLE_NEXUS); ++i, j += 3)
        Animation2D().SetTexture(s_apszBattleNexusTexInfo[j], s_apszBattleNexusTexInfo[j + 1]);
};


void CNexusMenuSequence::MessageProc(void)
{
    if (m_bChaosCarousel)
        return;

    bool bResult = false;
    
    m_nexusmenu = NEXUSMENU_NONE;

    int32 controller = CGameData::Attribute().GetVirtualPad();
    if (!m_bChaosCarousel)
    {
        if (CController::GetDigitalTrigger(controller, CController::DIGITAL_SELECT)
#if defined(TARGET_PC)
            && CPCModFeatures::IsNexusChaosEnabled()
#endif /* defined(TARGET_PC) */
           )
        {
            CMenuSound::PlaySE(CMenuSound::SOUND_ID_OK);
            m_nexusmenu = NEXUSMENU_ROGUE_NEXUS;
            bResult = true;
        }
        else if (Animation2D().CheckMessageGetURL("Exit"))
        {
            m_nexusmenu = NEXUSMENU_EXIT;
            bResult = true;
        }
        else if (Animation2D().CheckMessageGetURL("OkKitty"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_KITTY_OPEN);
        else if (Animation2D().CheckMessageGetURL("OkMons"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_MONSTER_OPEN);
        else if (Animation2D().CheckMessageGetURL("OkFoot"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_FOOT_COMBAT);
        else if (Animation2D().CheckMessageGetURL("OkNexus"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_BATTLE_NEXUS);
        else if (Animation2D().CheckMessageGetURL("MenuKitty"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_KITTY_OPEN);
        else if (Animation2D().CheckMessageGetURL("MenuMons"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_MONSTER_OPEN);
        else if (Animation2D().CheckMessageGetURL("MenuFoot"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_FOOT_COMBAT);
        else if (Animation2D().CheckMessageGetURL("MenuNexus"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_BATTLE_NEXUS);
        else if (Animation2D().CheckMessageGetURL("Kitty"))
        {
            m_nexusmenu = NEXUSMENU_KITTY_OPEN;
            bResult = true;
        }
        else if (Animation2D().CheckMessageGetURL("Mons"))
        {
            m_nexusmenu = NEXUSMENU_MONSTER_OPEN;
            bResult = true;
        }
        else if (Animation2D().CheckMessageGetURL("Foot"))
        {
            m_nexusmenu = NEXUSMENU_FOOT_COMBAT;
            bResult = true;
        }
        else if (Animation2D().CheckMessageGetURL("Nexus"))
        {
            m_nexusmenu = NEXUSMENU_BATTLE_NEXUS;
            bResult = true;
        }
        else if (Animation2D().CheckMessageGetURL("AnimeStart"))
        {
            CMenuController::KeyLock(CController::DIGITAL_OK);
            CMenuController::KeyLock(CController::DIGITAL_CANCEL);
        }
        else if (Animation2D().CheckMessageGetURL("AnimeEnd"))
        {
            CMenuController::KeyUnlock(CController::DIGITAL_OK);
            CMenuController::KeyUnlock(CController::DIGITAL_CANCEL);
        };
    };

    if (bResult)
        BeginFadeOut();
};


void CNexusMenuSequence::PressFlashKeyByNexusState(GAMETYPES::NEXUSID idNexus)
{
    PressFlashKeyRaw(CGameData::Record().Nexus().GetTournamentState(idNexus) != CNexusRecord::STATE_NONE);
};


void CNexusMenuSequence::PressFlashKeyRaw(bool bUnlocked)
{
    CMenuController::KeyLock(CController::DIGITAL_LUP);
    CMenuController::KeyLock(CController::DIGITAL_LDOWN);

    if (!bUnlocked)
        Animation2D().FlashKeyPress(CController::DIGITAL_LDOWN);
    else
        Animation2D().FlashKeyPress(CController::DIGITAL_LUP);

    CMenuController::KeyUnlock(CController::DIGITAL_LUP);
    CMenuController::KeyUnlock(CController::DIGITAL_LDOWN);
};


static void DrawSolidRect2D(float vx, float vy, float vw, float vh, uint8 r, uint8 g, uint8 b, uint8 a)
{
    float x0 = vx;
    float y0 = vy;
    float x1 = vx + vw;
    float y1 = vy + vh;
    CSprite::GetRealScreenPos(&x0, &y0);
    CSprite::GetRealScreenPos(&x1, &y1);

    RwUInt32 color = RWRGBALONG(r, g, b, a);
    RwIm2DVertex verts[4];
    float recipZ = 1.0f / RwCameraGetNearClipPlane(RwCameraGetCurrentCamera());

    RwIm2DVertexSetScreenX(&verts[0], x0);
    RwIm2DVertexSetScreenY(&verts[0], y0);
    RwIm2DVertexSetScreenZ(&verts[0], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&verts[0], recipZ);
    RwIm2DVertexSetIntRGBA(&verts[0], r, g, b, a);
    RwIm2DVertexSetU(&verts[0], 0.0f, recipZ);
    RwIm2DVertexSetV(&verts[0], 0.0f, recipZ);

    RwIm2DVertexSetScreenX(&verts[1], x1);
    RwIm2DVertexSetScreenY(&verts[1], y0);
    RwIm2DVertexSetScreenZ(&verts[1], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&verts[1], recipZ);
    RwIm2DVertexSetIntRGBA(&verts[1], r, g, b, a);
    RwIm2DVertexSetU(&verts[1], 1.0f, recipZ);
    RwIm2DVertexSetV(&verts[1], 0.0f, recipZ);

    RwIm2DVertexSetScreenX(&verts[2], x0);
    RwIm2DVertexSetScreenY(&verts[2], y1);
    RwIm2DVertexSetScreenZ(&verts[2], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&verts[2], recipZ);
    RwIm2DVertexSetIntRGBA(&verts[2], r, g, b, a);
    RwIm2DVertexSetU(&verts[2], 0.0f, recipZ);
    RwIm2DVertexSetV(&verts[2], 1.0f, recipZ);

    RwIm2DVertexSetScreenX(&verts[3], x1);
    RwIm2DVertexSetScreenY(&verts[3], y1);
    RwIm2DVertexSetScreenZ(&verts[3], RwIm2DGetNearScreenZ());
    RwIm2DVertexSetRecipCameraZ(&verts[3], recipZ);
    RwIm2DVertexSetIntRGBA(&verts[3], r, g, b, a);
    RwIm2DVertexSetU(&verts[3], 1.0f, recipZ);
    RwIm2DVertexSetV(&verts[3], 1.0f, recipZ);

    (void)color;
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, nullptr);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(TRUE));
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(FALSE));
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(FALSE));
    RwIm2DRenderPrimitive(rwPRIMTYPETRISTRIP, verts, 4);
};


void CNexusMenuSequence::HideFlashCarouselObjects(void) const
{
    for (int32 i = 0; i < 4; ++i)
    {
        Animation2D().SetObjectsVisibleByTexture(s_apszTournamentFlagTexName[i], false);
        Animation2D().SetObjectsVisibleByTexture(s_apszTournamentLabelTexName[i], false);
    };
    Animation2D().SetObjectsVisibleByTexture("bt_flag_monster_fu", false);
    Animation2D().SetObjectsVisibleByTexture("bt_flag_foot_fu", false);
    Animation2D().SetObjectsVisibleByTexture("bt_flag_battle_fu", false);
    Animation2D().SetObjectsVisibleByTexture("nexusmenu_090", false);
    Animation2D().SetObjectsVisibleByTexture("nexusmenu_128", false);
    Animation2D().SetObjectsVisibleByTexture("nexusmenu_129", false);
    Animation2D().SetObjectsVisibleByTexture("nexusmenu_132", false);
    Animation2D().SetObjectsVisibleByTexture("nexusmenu_133", false);
    Animation2D().SetObjectsVisibleByTexture("nexusmenu_123", false);

    if (m_pPrizeHeaderObj)
        Rt2dObjectSetVisible(m_pPrizeHeaderObj, FALSE);
    for (int32 i = 0; i < 4; ++i)
    {
        if (m_apPrizeObj[i][0])
            Rt2dObjectSetVisible(m_apPrizeObj[i][0], FALSE);
        if (m_apPrizeObj[i][1])
            Rt2dObjectSetVisible(m_apPrizeObj[i][1], FALSE);
    };
};


void CNexusMenuSequence::InitChaosCarousel(void)
{
    m_bChaosCarousel = false;
    m_bInInfo = false;
    m_bExiting = false;
    m_iLogicalTourney = 0;
    m_fDisplayAngle = 0.0f;
    m_fTargetAngle = 0.0f;
    m_fArrowPulse = 0.0f;

#if defined(TARGET_PC)
    if (!CPCModFeatures::IsNexusChaosEnabled())
        return;
#else
    return;
#endif

    RwTexture* pChaosFlag = CTextureManager::GetRwTexture("bt_flag_chaos");
    if (!pChaosFlag)
        return;

    m_apTourneyFlagTex[0] = CTextureManager::GetRwTexture(s_apszTournamentFlagTexName[0]);
    m_apTourneyFlagTex[1] = (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID_MONSTER_OPEN) == CNexusRecord::STATE_NONE)
        ? CTextureManager::GetRwTexture("bt_flag_monster_fu")
        : CTextureManager::GetRwTexture(s_apszTournamentFlagTexName[1]);
    m_apTourneyFlagTex[2] = (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID_FOOT_COMBAT) == CNexusRecord::STATE_NONE)
        ? CTextureManager::GetRwTexture("bt_flag_foot_fu")
        : CTextureManager::GetRwTexture(s_apszTournamentFlagTexName[2]);
    m_apTourneyFlagTex[3] = (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID_BATTLE_NEXUS) == CNexusRecord::STATE_NONE)
        ? CTextureManager::GetRwTexture("bt_flag_battle_fu")
        : CTextureManager::GetRwTexture(s_apszTournamentFlagTexName[3]);
    m_apTourneyFlagTex[4] = pChaosFlag;

    for (int32 i = 0; i < 4; ++i)
        m_apTourneyLabelTex[i] = CTextureManager::GetRwTexture(s_apszTournamentLabelTexName[i]);
    m_apTourneyLabelTex[4] = CTextureManager::GetRwTexture("bt_label_chaos");
    if (!m_apTourneyLabelTex[4])
        m_apTourneyLabelTex[4] = m_apTourneyLabelTex[3];

    m_pArrowLeftTex = CTextureManager::GetRwTexture("nexusmenu_133");
    m_pArrowRightTex = CTextureManager::GetRwTexture("nexusmenu_132");

    m_bChaosCarousel = true;

    HideFlashCarouselObjects();

    // Lock Flash input handlers so only our 5-flag pentagon carousel drives navigation.
    CMenuController::KeyLock(CController::DIGITAL_LLEFT);
    CMenuController::KeyLock(CController::DIGITAL_LRIGHT);
    CMenuController::KeyLock(CController::DIGITAL_OK);
    CMenuController::KeyLock(CController::DIGITAL_CANCEL);
    CMenuController::KeyLock(IPadFunctionMask(IPad::FUNCTION_GUARD));

    UpdateFrontPrizeText();
};


void CNexusMenuSequence::UpdateChaosCarousel(void)
{
    if (m_bExiting)
        return;

    float dt = CScreen::TimerStride();
    m_fArrowPulse += dt * 4.5f;

    float diff = m_fTargetAngle - m_fDisplayAngle;
    if (std::fabs(diff) < 0.002f)
    {
        m_fDisplayAngle = m_fTargetAngle;
    }
    else
    {
        float step = dt * 13.0f;
        if (step > 1.0f)
            step = 1.0f;
        m_fDisplayAngle += diff * step;
    };

    int32 controller = CGameData::Attribute().GetVirtualPad();

    if (m_bInInfo)
    {
        if (CController::GetDigitalTrigger(controller, CController::DIGITAL_CANCEL) ||
            CController::GetDigitalTrigger(controller, CController::DIGITAL_OK) ||
            CController::GetDigitalTrigger(controller, IPadFunctionMask(IPad::FUNCTION_GUARD)))
        {
            CMenuSound::PlaySE(CMenuSound::SOUND_ID_CANCEL);
            m_bInInfo = false;
        };
        return;
    };

    if (CController::GetDigitalTrigger(controller, CController::DIGITAL_LRIGHT))
    {
        m_iLogicalTourney = (m_iLogicalTourney + 1) % 5;
        m_fTargetAngle += 1.0f;
        CMenuSound::PlaySE(CMenuSound::SOUND_ID_SELECT);
        UpdateFrontPrizeText();
    }
    else if (CController::GetDigitalTrigger(controller, CController::DIGITAL_LLEFT))
    {
        m_iLogicalTourney = (m_iLogicalTourney + 4) % 5;
        m_fTargetAngle -= 1.0f;
        CMenuSound::PlaySE(CMenuSound::SOUND_ID_SELECT);
        UpdateFrontPrizeText();
    }
    else if (CController::GetDigitalTrigger(controller, CController::DIGITAL_OK))
    {
        bool bUnlocked = (m_iLogicalTourney == 4) ||
            (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID(m_iLogicalTourney)) != CNexusRecord::STATE_NONE);
        if (bUnlocked)
        {
            static const NEXUSMENU s_aMap[5] =
            {
                NEXUSMENU_KITTY_OPEN,
                NEXUSMENU_MONSTER_OPEN,
                NEXUSMENU_FOOT_COMBAT,
                NEXUSMENU_BATTLE_NEXUS,
                NEXUSMENU_ROGUE_NEXUS,
            };
            CMenuSound::PlaySE(CMenuSound::SOUND_ID_OK);
            m_nexusmenu = s_aMap[m_iLogicalTourney];
            m_bExiting = true;
            BeginFadeOut();
        }
        else
        {
            CMenuSound::PlaySE(CMenuSound::SOUND_ID_CANCEL);
        };
    }
    else if (CController::GetDigitalTrigger(controller, IPadFunctionMask(IPad::FUNCTION_GUARD)))
    {
        bool bUnlocked = (m_iLogicalTourney == 4) ||
            (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID(m_iLogicalTourney)) != CNexusRecord::STATE_NONE);
        if (bUnlocked)
        {
            CMenuSound::PlaySE(CMenuSound::SOUND_ID_OK);
            m_bInInfo = true;
        }
        else
        {
            CMenuSound::PlaySE(CMenuSound::SOUND_ID_CANCEL);
        };
    }
    else if (CController::GetDigitalTrigger(controller, CController::DIGITAL_CANCEL))
    {
        CMenuSound::PlaySE(CMenuSound::SOUND_ID_CANCEL);
        m_nexusmenu = NEXUSMENU_EXIT;
        m_bExiting = true;
        BeginFadeOut();
    };
};


void CNexusMenuSequence::UpdateFrontPrizeText(void)
{
    if (!m_bChaosCarousel)
        return;

    // Keep Flash's own baked prize string objects cleared so they never fight our overlay.
    if (m_pPrizeHeaderObj)
        CAnimation2D::SetStringObjectDirect(m_pPrizeHeaderObj, UTEXT(""));
    for (int32 i = 0; i < 4; ++i)
    {
        CAnimation2D::SetStringObjectDirect(m_apPrizeObj[i][0], UTEXT(""));
        CAnimation2D::SetStringObjectDirect(m_apPrizeObj[i][1], UTEXT(""));
    };
};


void CNexusMenuSequence::DrawFiveFlagCarousel(void) const
{
    static const float kTwoPi = 6.28318530718f;

    struct FlagDrawItem
    {
        int32 idx;
        float x;
        float y;
        float scale;
        float depth;
        uint8 shade;
    };

    FlagDrawItem items[5];
    for (int32 i = 0; i < 5; ++i)
    {
        float rel = static_cast<float>(i) - m_fDisplayAngle;
        float rad = rel * (kTwoPi / 5.0f);
        float depth = std::cos(rad);
        float tDepth = (depth + 1.0f) * 0.5f;

        items[i].idx = i;
        items[i].depth = depth;
        items[i].x = std::sin(rad) * 172.0f;
        items[i].scale = 0.69f + 0.31f * tDepth;
        items[i].y = 22.0f - (1.0f - tDepth) * 24.0f;
        items[i].shade = static_cast<uint8>(125.0f + 130.0f * tDepth);
    };

    // Sort back-to-front by depth ascending.
    for (int32 i = 1; i < 5; ++i)
    {
        FlagDrawItem key = items[i];
        int32 j = i - 1;
        while (j >= 0 && items[j].depth > key.depth)
        {
            items[j + 1] = items[j];
            --j;
        };
        items[j + 1] = key;
    };

    struct LabelTune
    {
        float scaleMul;
        float offX;
        float offY;
    };
    static const LabelTune s_aLabelTune[5] =
    {
        { 1.24f, -6.0f, 58.0f }, // 0: Open Brawl      (88x55)
        { 1.05f,  0.0f, 56.0f }, // 1: Monster Open    (109x71)
        { 1.24f, 10.0f, 58.0f }, // 2: Foot Fight      (74x54)
        { 0.78f,  3.0f, 58.0f }, // 3: Battle Nexus    (169x92)
        { 1.08f,  0.0f, 56.0f }, // 4: Nexus Chaos     (104x69)
    };

    CSprite sprite;
    sprite.SetZ(0.0f);
    for (int32 i = 0; i < 5; ++i)
    {
        const FlagDrawItem& it = items[i];
        if (m_apTourneyFlagTex[it.idx])
        {
            sprite.SetTexture(m_apTourneyFlagTex[it.idx]);
            sprite.SetRGBA(it.shade, it.shade, it.shade, 255);
            sprite.SetPositionAndSize(it.x, it.y, 196.0f * it.scale, 392.0f * it.scale);
            sprite.Draw();
        };
        if (m_apTourneyLabelTex[it.idx])
        {
            const LabelTune& tune = s_aLabelTune[it.idx];
            float frontWeight = (it.depth > 0.85f) ? ((it.depth - 0.85f) / 0.15f) : 0.0f;
            float labelPulse = 1.0f + 0.09f * frontWeight * std::sin(m_fArrowPulse * 1.15f);
            sprite.SetTexture(m_apTourneyLabelTex[it.idx]);
            sprite.SetRGBA(it.shade, it.shade, it.shade, 255);
            sprite.SetPositionAndSize(
                it.x + tune.offX * it.scale,
                it.y + tune.offY * it.scale,
                196.0f * tune.scaleMul * it.scale * labelPulse,
                98.0f * tune.scaleMul * it.scale * labelPulse);
            sprite.Draw();
        };
    };

    // Single authentic retail < / > arrows on top.
    float pulse = std::sin(m_fArrowPulse) * 3.0f;
    if (m_pArrowLeftTex)
    {
        sprite.SetTexture(m_pArrowLeftTex);
        sprite.SetRGBA(255, 255, 255, 255);
        sprite.SetPositionAndSize(-116.0f - pulse, 104.0f, 32.0f, 32.0f);
        sprite.Draw();
    };
    if (m_pArrowRightTex)
    {
        sprite.SetTexture(m_pArrowRightTex);
        sprite.SetRGBA(255, 255, 255, 255);
        sprite.SetPositionAndSize(116.0f + pulse, 104.0f, 32.0f, 32.0f);
        sprite.Draw();
    };

    const wchar* pwszLine1 = UTEXT("");
    const wchar* pwszLine2 = UTEXT("");
    if (m_iLogicalTourney == 4)
    {
        pwszLine1 = UTEXT("10 Random Rounds");
        pwszLine2 = UTEXT("Dynamic Bosses");
    }
    else
    {
        static const GAMETEXT s_aOpen[4][2] =
        {
            { GAMETEXT_PRIZE_CRY, GAMETEXT_AT_SEARCH },
            { GAMETEXT_PRIZE_CRY, GAMETEXT_EMPTY },
            { GAMETEXT_PRIZE_CRY, GAMETEXT_PRIZE_ANTIQ },
            { GAMETEXT_PRIZE_CRY, GAMETEXT_PRIZE_ANTIQ },
        };
        int32 state = CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID(m_iLogicalTourney));
        if (state == CNexusRecord::STATE_CLEAR)
        {
            pwszLine1 = CGameText::GetText(GAMETEXT_PRIZE_DEKU);
        }
        else if (state != CNexusRecord::STATE_NONE)
        {
            pwszLine1 = CGameText::GetText(s_aOpen[m_iLogicalTourney][0]);
            pwszLine2 = CGameText::GetText(s_aOpen[m_iLogicalTourney][1]);
        }
        else
        {
            pwszLine1 = UTEXT("Locked");
        };
    };

    bool bTwoLines = (pwszLine2 && pwszLine2[0] != UCHAR('\0'));

    CGameFont::SetHeightScaled(1.55f);
    float prizeW = CGameFont::GetStringWidth(UTEXT("Prize"));

    CGameFont::SetHeightScaled(1.30f);
    float w1 = (pwszLine1 && pwszLine1[0] != UCHAR('\0')) ? CGameFont::GetStringWidth(pwszLine1) : 0.0f;
    float w2 = bTwoLines ? CGameFont::GetStringWidth(pwszLine2) : 0.0f;
    float maxTextW = (w1 > w2) ? w1 : w2;

    const float padX = 14.0f;
    const float gapX = 14.0f;
    float boxX = -296.0f;
    float boxW = padX + prizeW + gapX + maxTextW + padX;
    float boxMidY = 148.0f;
    float boxH = bTwoLines ? 46.0f : 30.0f;
    float boxY = boxMidY - boxH * 0.5f;

    DrawSolidRect2D(boxX, boxY, boxW, boxH, 0, 0, 0, 180);

    CGameFont::SetHeightScaled(1.55f);
    CGameFont::SetRGBA(255, 220, 80, 255);
    CGameFont::Show(UTEXT("Prize"), boxX + padX, boxMidY - 2.0f);

    float textColX = boxX + padX + prizeW + gapX;
    CGameFont::SetHeightScaled(1.30f);
    CGameFont::SetRGBA(255, 255, 255, 255);
    if (bTwoLines)
    {
        CGameFont::Show(pwszLine1, textColX + (maxTextW - w1) * 0.5f, boxMidY - 8.0f - 2.65f);
        CGameFont::Show(pwszLine2, textColX + (maxTextW - w2) * 0.5f, boxMidY + 8.0f - 2.65f);
    }
    else
    {
        CGameFont::Show(pwszLine1, textColX + (maxTextW - w1) * 0.5f, boxMidY - 2.65f);
    };
};


void CNexusMenuSequence::DrawInfoOverlay(void) const
{
    DrawSolidRect2D(-250.0f, -135.0f, 500.0f, 270.0f, 10, 18, 28, 232);
    DrawSolidRect2D(-250.0f, -135.0f, 500.0f, 3.0f, 80, 225, 255, 255);
    DrawSolidRect2D(-250.0f,  132.0f, 500.0f, 3.0f, 80, 225, 255, 255);

    static const wchar* s_apwszTitles[5] =
    {
        UTEXT("OPEN BRAWL"),
        UTEXT("MONSTER OPEN"),
        UTEXT("FOOT FIGHT"),
        UTEXT("BATTLE NEXUS"),
        UTEXT("NEXUS CHAOS"),
    };

    CGameFont::SetHeightScaled(2.0f);
    CGameFont::SetRGBA(80, 235, 255, 255);
    CGameFont::Show(s_apwszTitles[m_iLogicalTourney], -228.0f, -104.0f);

    if (m_iLogicalTourney == 4)
    {
        CGameFont::SetHeightScaled(1.5f);
        CGameFont::SetRGBA(255, 255, 255, 255);
        CGameFont::Show(UTEXT("- 10 randomized arena rounds per run"), -228.0f, -54.0f);
        CGameFont::Show(UTEXT("- Dynamic boss & mob combinations"), -228.0f, -24.0f);
        CGameFont::Show(UTEXT("- Always unlocked for instant replay"), -228.0f, 6.0f);
    }
    else
    {
        GAMETYPES::NEXUSID idNexus = GAMETYPES::NEXUSID(m_iLogicalTourney);
        CGameTime totalTime = CGameData::Record().Nexus().GetTournamentClearTime(idNexus);
        char szTime[64];
        std::sprintf(szTime, "Total Clear Time: %02d:%02d:%02d",
                     totalTime.GetHour(), totalTime.GetMinute(), totalTime.GetSecond());
        wchar wszTime[64];
        CGameFont::ConvertToUnicode(wszTime, szTime);

        CGameFont::SetHeightScaled(1.4f);
        CGameFont::SetRGBA(255, 220, 80, 255);
        CGameFont::Show(wszTime, -228.0f, -72.0f);

        int32 maxPlayed = CGameData::Record().Nexus().GetTournamentPlayedStage(idNexus);
        CGameFont::SetHeightScaled(1.15f);
        CGameFont::SetRGBA(235, 235, 235, 255);
        for (int32 r = 0; r < GAMETYPES::STAGE_MAX; ++r)
        {
            int32 col = r / 5;
            int32 row = r % 5;
            float px = -228.0f + col * 240.0f;
            float py = -42.0f + row * 28.0f;
            int32 wins = CGameData::Record().Nexus().GetStageClearCount(idNexus, r);
            int32 plays = CGameData::Record().Nexus().GetStagePlayCount(idNexus, r);
            char szLine[96];
            std::sprintf(szLine, "R%02d: %d/%d", r + 1, wins, plays);
            wchar wszLine[96];
            CGameFont::ConvertToUnicode(wszLine, szLine);
            CGameFont::Show(wszLine, px, py);
            if (r < maxPlayed)
                CGameFont::Show(CNexusInfo::GetTeamName(idNexus, r), px + 88.0f, py);
            else
                CGameFont::Show(UTEXT("???"), px + 88.0f, py);
        };
    };

    CGameFont::SetHeightScaled(1.4f);
    CGameFont::SetRGBA(255, 220, 80, 255);
    CGameFont::Show(UTEXT("Jump -> BACK"), 110.0f, 118.0f);
};
