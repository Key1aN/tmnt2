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
#include "Game/System/Misc/ScreenFade.hpp"
#include "Game/System/Text/GameText.hpp"
#include "Game/System/Texture/TextureManager.hpp"
#include "System/Common/Controller.hpp"
#include "System/Common/System2D.hpp"
#include "System/Common/TextData.hpp"
#if defined(TARGET_PC)
#include "System/PC/PCModFeatures.hpp"
#endif /* defined(TARGET_PC) */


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
, m_bSpinning(false)
, m_bInInfo(false)
, m_bOpeningInfo(false)
, m_bClosingInfo(false)
, m_bJoining(false)
, m_iFlashSlot(0)
, m_iLogicalTourney(0)
, m_apFlagBrush()
, m_anFlagBrush()
, m_apLabelBrush()
, m_anLabelBrush()
, m_apPrizeObj()
, m_apTourneyFlagTex()
, m_apTourneyLabelTex()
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
            if (m_bChaosCarousel && !m_bSpinning && !m_bJoining)
            {
                int32 controller = CGameData::Attribute().GetVirtualPad();
                if (m_bInInfo)
                {
                    if (CController::GetDigitalTrigger(controller, CController::DIGITAL_CANCEL))
                        m_bClosingInfo = true;
                }
                else if (CController::GetDigitalTrigger(controller, CController::DIGITAL_LRIGHT))
                {
                    // Right brings Flash slot (f+1)%4 to front; its texture is already (t+1)%5.
                    m_iFlashSlot = (m_iFlashSlot + 1) % 4;
                    m_iLogicalTourney = (m_iLogicalTourney + 1) % 5;
                    m_bSpinning = true;
                    UpdateFrontPrizeText();
                }
                else if (CController::GetDigitalTrigger(controller, CController::DIGITAL_LLEFT))
                {
                    // Pre-stage hidden Back slot to the tournament emerging on the Left!
                    int32 backSlot = (m_iFlashSlot + 2) % 4;
                    int32 incomingTourney = (m_iLogicalTourney + 3) % 5;
                    ApplyFlashSlotVisual(backSlot, incomingTourney);
                    m_iFlashSlot = (m_iFlashSlot + 3) % 4;
                    m_iLogicalTourney = (m_iLogicalTourney + 4) % 5;
                    m_bSpinning = true;
                    UpdateFrontPrizeText();
                };
            };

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
};


void CNexusMenuSequence::OnDraw(void) const
{
    CAnim2DSequence::OnDraw();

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

    for (int32 i = 0; i < 4; ++i)
    {
        m_apPrizeObj[i][0] = Animation2D().FindStringObject(s_apszPrizeNames[i][0]);
        m_apPrizeObj[i][1] = Animation2D().FindStringObject(s_apszPrizeNames[i][1]);
    };

    ReplaceText();

    for (int32 i = 0; i < 4; ++i)
    {
        m_anFlagBrush[i] = Animation2D().CollectBrushesByTexture(
            s_apszTournamentFlagTexName[i], m_apFlagBrush[i], COUNT_OF(m_apFlagBrush[i]));
        m_anLabelBrush[i] = Animation2D().CollectBrushesByTexture(
            s_apszTournamentLabelTexName[i], m_apLabelBrush[i], COUNT_OF(m_apLabelBrush[i]));
    };

    ReplaceTexture();
    InitChaosCarousel();

    CAnim2DSequence::BeginFadeIn();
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
    bool bResult = false;
    
    m_nexusmenu = NEXUSMENU_NONE;

    int32 controller = CGameData::Attribute().GetVirtualPad();
    if (!m_bChaosCarousel &&
        CController::GetDigitalTrigger(controller, CController::DIGITAL_SELECT)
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
    else if (Animation2D().CheckMessageGetURL("OkKitty") ||
             Animation2D().CheckMessageGetURL("OkMons") ||
             Animation2D().CheckMessageGetURL("OkFoot") ||
             Animation2D().CheckMessageGetURL("OkNexus"))
    {
        if (m_bChaosCarousel)
        {
            if (m_iLogicalTourney == 4)
            {
                m_bJoining = true;
                PressFlashKeyRaw(true);
            }
            else if (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID(m_iLogicalTourney)) != CNexusRecord::STATE_NONE)
            {
                m_bJoining = true;
                PressFlashKeyRaw(true);
            }
            else
            {
                PressFlashKeyRaw(false);
            };
        }
        else if (Animation2D().CheckMessageGetURL("OkKitty"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_KITTY_OPEN);
        else if (Animation2D().CheckMessageGetURL("OkMons"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_MONSTER_OPEN);
        else if (Animation2D().CheckMessageGetURL("OkFoot"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_FOOT_COMBAT);
        else
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_BATTLE_NEXUS);
    }
    else if (Animation2D().CheckMessageGetURL("MenuKitty") ||
             Animation2D().CheckMessageGetURL("MenuMons") ||
             Animation2D().CheckMessageGetURL("MenuFoot") ||
             Animation2D().CheckMessageGetURL("MenuNexus"))
    {
        if (m_bChaosCarousel)
        {
            if ((m_iLogicalTourney == 4) || (m_iFlashSlot != m_iLogicalTourney))
            {
                PressFlashKeyRaw(false);
            }
            else if (CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID(m_iLogicalTourney)) != CNexusRecord::STATE_NONE)
            {
                m_bInInfo = true;
                m_bOpeningInfo = true;
                PressFlashKeyRaw(true);
            }
            else
            {
                PressFlashKeyRaw(false);
            };
        }
        else if (Animation2D().CheckMessageGetURL("MenuKitty"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_KITTY_OPEN);
        else if (Animation2D().CheckMessageGetURL("MenuMons"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_MONSTER_OPEN);
        else if (Animation2D().CheckMessageGetURL("MenuFoot"))
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_FOOT_COMBAT);
        else
            PressFlashKeyByNexusState(GAMETYPES::NEXUSID_BATTLE_NEXUS);
    }
    else if (Animation2D().CheckMessageGetURL("Kitty") ||
             Animation2D().CheckMessageGetURL("Mons") ||
             Animation2D().CheckMessageGetURL("Foot") ||
             Animation2D().CheckMessageGetURL("Nexus"))
    {
        if (m_bChaosCarousel)
        {
            static const NEXUSMENU s_aMap[5] =
            {
                NEXUSMENU_KITTY_OPEN,
                NEXUSMENU_MONSTER_OPEN,
                NEXUSMENU_FOOT_COMBAT,
                NEXUSMENU_BATTLE_NEXUS,
                NEXUSMENU_ROGUE_NEXUS,
            };
            m_nexusmenu = s_aMap[(m_iLogicalTourney >= 0 && m_iLogicalTourney < 5) ? m_iLogicalTourney : 0];
            bResult = true;
        }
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
        else
        {
            m_nexusmenu = NEXUSMENU_BATTLE_NEXUS;
            bResult = true;
        };
    }
    else if (Animation2D().CheckMessageGetURL("AnimeStart"))
    {
        m_bSpinning = true;
        CMenuController::KeyLock(CController::DIGITAL_OK);
        CMenuController::KeyLock(CController::DIGITAL_CANCEL);
        if (m_bChaosCarousel)
        {
            CMenuController::KeyLock(CController::DIGITAL_LLEFT);
            CMenuController::KeyLock(CController::DIGITAL_LRIGHT);
        };
    }
    else if (Animation2D().CheckMessageGetURL("AnimeEnd"))
    {
        m_bSpinning = false;
        if (m_bOpeningInfo)
        {
            m_bOpeningInfo = false;
            m_bInInfo = true;
        }
        else if (m_bClosingInfo)
        {
            m_bClosingInfo = false;
            m_bInInfo = false;
        };
        CMenuController::KeyUnlock(CController::DIGITAL_OK);
        CMenuController::KeyUnlock(CController::DIGITAL_CANCEL);
        if (m_bChaosCarousel)
        {
            CMenuController::KeyUnlock(CController::DIGITAL_LLEFT);
            CMenuController::KeyUnlock(CController::DIGITAL_LRIGHT);
            if (!m_bInInfo && !m_bJoining)
                SyncAllCarouselSlots();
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


void CNexusMenuSequence::InitChaosCarousel(void)
{
    m_bChaosCarousel = false;
    m_bSpinning = false;
    m_bInInfo = false;
    m_bOpeningInfo = false;
    m_bClosingInfo = false;
    m_bJoining = false;
    m_iFlashSlot = 0;
    m_iLogicalTourney = 0;

#if defined(TARGET_PC)
    if (!CPCModFeatures::IsNexusChaosEnabled())
        return;
#else
    return;
#endif

    RwTexture* pChaosFlag = CTextureManager::GetRwTexture("bt_flag_chaos");
    if (!pChaosFlag)
        return;

    for (int32 i = 0; i < 4; ++i)
    {
        if (m_anFlagBrush[i] <= 0)
            return;
    };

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

    m_bChaosCarousel = true;
    SyncAllCarouselSlots();
};


void CNexusMenuSequence::ApplyFlashSlotVisual(int32 iFlashSlot, int32 iLogicalTourney)
{
    if (iFlashSlot < 0 || iFlashSlot >= 4 || iLogicalTourney < 0 || iLogicalTourney >= 5)
        return;

    RwTexture* pFlag = m_apTourneyFlagTex[iLogicalTourney];
    if (pFlag)
    {
        for (int32 i = 0; i < m_anFlagBrush[iFlashSlot]; ++i)
            CAnimation2D::SetBrushTexture(m_apFlagBrush[iFlashSlot][i], pFlag);
    };

    RwTexture* pLabel = m_apTourneyLabelTex[iLogicalTourney];
    if (pLabel)
    {
        for (int32 i = 0; i < m_anLabelBrush[iFlashSlot]; ++i)
            CAnimation2D::SetBrushTexture(m_apLabelBrush[iFlashSlot][i], pLabel);
    };
};


void CNexusMenuSequence::UpdateFrontPrizeText(void)
{
    if (!m_bChaosCarousel)
        return;

    const int32 s = m_iFlashSlot;
    const int32 t = m_iLogicalTourney;
    if (t == 4)
    {
        CAnimation2D::SetStringObjectDirect(m_apPrizeObj[s][0], UTEXT("10 Random Rounds"));
        CAnimation2D::SetStringObjectDirect(m_apPrizeObj[s][1], UTEXT("Dynamic Bosses"));
        return;
    };

    static const GAMETEXT s_aOpen[4][2] =
    {
        { GAMETEXT_PRIZE_CRY, GAMETEXT_AT_SEARCH },
        { GAMETEXT_PRIZE_CRY, GAMETEXT_EMPTY },
        { GAMETEXT_PRIZE_CRY, GAMETEXT_PRIZE_ANTIQ },
        { GAMETEXT_PRIZE_CRY, GAMETEXT_PRIZE_ANTIQ },
    };
    int32 state = CGameData::Record().Nexus().GetTournamentState(GAMETYPES::NEXUSID(t));
    if (state == CNexusRecord::STATE_NONE)
    {
        CAnimation2D::SetStringObjectDirect(m_apPrizeObj[s][0], UTEXT(""));
        CAnimation2D::SetStringObjectDirect(m_apPrizeObj[s][1], UTEXT(""));
    }
    else if (state == CNexusRecord::STATE_CLEAR)
    {
        CAnimation2D::SetStringObjectDirect(m_apPrizeObj[s][0], CGameText::GetText(GAMETEXT_PRIZE_DEKU));
        CAnimation2D::SetStringObjectDirect(m_apPrizeObj[s][1], UTEXT(""));
    }
    else
    {
        CAnimation2D::SetStringObjectDirect(m_apPrizeObj[s][0], CGameText::GetText(s_aOpen[t][0]));
        CAnimation2D::SetStringObjectDirect(m_apPrizeObj[s][1], CGameText::GetText(s_aOpen[t][1]));
    };
};


void CNexusMenuSequence::SyncAllCarouselSlots(void)
{
    const int32 f = m_iFlashSlot;
    const int32 t = m_iLogicalTourney;
    ApplyFlashSlotVisual(f, t);                       // Front
    ApplyFlashSlotVisual((f + 1) % 4, (t + 1) % 5);   // Right
    ApplyFlashSlotVisual((f + 2) % 4, (t + 2) % 5);   // Back (hidden)
    ApplyFlashSlotVisual((f + 3) % 4, (t + 4) % 5);   // Left (Nexus Chaos at start!)
    UpdateFrontPrizeText();
};
