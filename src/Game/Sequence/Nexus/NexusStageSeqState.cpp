#include "NexusStageSeqState.hpp"
#include "NexusStageSequence.hpp"
#include "NexusCamera.hpp"
#include "RogueNexus.hpp"

#include "Game/Component/Player/Player.hpp"
#include "Game/Component/GameData/GameData.hpp"
#include "Game/Component/GameMain/GameProperty.hpp"
#include "Game/Component/GameMain/GamePlayer.hpp"
#include "Game/Component/GameMain/StageInfo.hpp"
#include "Game/Component/Gimmick/Gimmick.hpp"
#include "Game/Component/Gimmick/GimmickManager.hpp"
#include "Game/Component/Gimmick/GimmickParam.hpp"
#include "Game/Component/Gimmick/GimmickInfo.hpp"
#include "Game/Component/Gauge/GaugeInformation.hpp"
#include "Game/Component/Gauge/GaugeResult.hpp"
#include "Game/System/GameObject/GameObjectManager.hpp"
#include "Game/System/2d/GameFont.hpp"
#include "Game/System/Map/WorldMap.hpp"
#include "Game/System/Map/MapCamera.hpp"
#include "Game/System/Misc/ScreenFade.hpp"
#include "Game/System/Sound/GameSound.hpp"
#include "Game/System/Sound/MessageManager.hpp"


void CPlayNexusStageSeqState::OnAttach(CStageBaseSequence* pSeq, const void* pParam)
{
    m_pCameraUpdater = nullptr;
    m_bPause = false;
    m_step = STEP_INTRO;
    m_fTime = 0.0f;
    
    CGaugeInformation::SetBattleNexusInfo();

    CGameStage& stage = pSeq->Stage();

    CRogueNexus::ResetCurrentEncounter();

    stage.AddStageObjects();
    stage.AddPlayers();

    CRogueNexus::EvaluateDamageBalance();

    RecoverHP();
    SleepPlayers();

    CMapCamera* pMapCamera = pSeq->Stage().GetMapCamera();
    ASSERT(pMapCamera);

    pMapCamera->SetCameraMode(CMapCamera::MODE_AUTOCHANGE);
    pMapCamera->SetPathMode((CGameProperty::GetPlayerNum() > 1 ? CMapCamera::PATHMODE_MULTIPLAYER : CMapCamera::PATHMODE_SINGLEPLAYER));    

    CScreenFade::BlackIn();

    CNexusEnemyIntroductionCamera* pCameraUpdater = new CNexusEnemyIntroductionCamera;
    SetCameraUpdater(pSeq, pCameraUpdater);

    CGameData::Attribute().SetInteractive(false);

    OUTPUT(" %s starting nexus round %d\n", __FUNCTION__, CGameData::PlayParam().GetStageIndex());
};


void CPlayNexusStageSeqState::OnDetach(CStageBaseSequence* pSeq)
{
    CRogueNexus::ResetCurrentEncounter();
    SetCameraUpdater(pSeq, nullptr);
};


bool CPlayNexusStageSeqState::OnMove(CStageBaseSequence* pSeq)
{
    CGameStage& stage = pSeq->Stage();

    m_fTime += CGameProperty::GetElapsedTime();
    CRogueNexus::TickBalancePrompt(CGameProperty::GetElapsedTime());

    switch (m_step)
    {
    case STEP_INTRO:
        {
            if (CGaugeInformation::IsBattleNexusInfoEnd())
            {
                StartEnemyGenerator();
                AwakePlayers();
                SetCameraUpdater(pSeq, nullptr);
                stage.AddGauge();
                CGameData::Attribute().SetInteractive(true);

                m_step = STEP_PLAY;
                m_fTime = 0.0f;
            };
        }
        break;
        
    case STEP_PLAY:
        {
            if (!stage.IsPaused())
            {
                if (stage.CheckPauseMenu())
                    stage.StartPause(CGameStage::PAUSETYPE_MENU, nullptr);                
            };

            CGameStage::RESULT result = stage.GetResult();
            switch (result)
            {
			case CGameStage::RESULT_NONE:
				break;

            case CGameStage::RESULT_GAMECLEAR:
                {
                    CGameSound::PlaySE(SDCODE_SE(8207));
                    CGaugeResult::SetMissionResult(CGaugeResult::RESULTREQ_SUCCESS);
                    stage.BeginDemo();

                    if (CGameData::PlayParam().IsLastStage())
                    {
                        m_step = STEP_FADEIN;
                    }
                    else
                    {
                        m_step = STEP_RESULT;
                        stage.EndDemo();
                    };
                }
                break;
                
            case CGameStage::RESULT_GAMEOVER:
            case CGameStage::RESULT_PLAYERDED:
                {
                    CGameSound::PlaySE(SDCODE_SE(8207));
                    CGameSound::PlaySE(SDCODE_SE(8206));
                    stage.BeginDemo();

                    m_step = STEP_FADEIN;
                    m_fTime = 0.0f;

                    if (result == CGameStage::RESULT_PLAYERDED)
                    {
                        CGaugeResult::SetMissionResult(CGaugeResult::RESULTREQ_FAIL, stage.GetDeadPlayer());
                    }
                    else
                    {
                        CGaugeResult::SetMissionResult(CGaugeResult::RESULTREQ_FAIL);
                    };
                }
                break;
                
            case CGameStage::RESULT_RET_TITLE:
			case CGameStage::RESULT_RET_STAGESEL:
                {
                    CGameSound::FadeOut(CGameSound::FADESPEED_SLOW);
                    stage.BeginDemo();

                    m_step = STEP_FADEIN;
                    m_fTime = 0.0f;
                }
                break;            
                
            default:
                ASSERT(false);
                break;
            };
        }
        break;
        
    case STEP_RESULT:
        {
            if (CGaugeResult::IsMissionResultEnd())
            {
                m_step = STEP_BONUS;
                m_fTime = 0.0f;
                SetItemBox();
            };
        }
        break;
        
    case STEP_BONUS:
        {
            if (m_fTime >= 5.0f)
            {
                m_step = STEP_FADEWAIT;
                m_fTime = 0.0f;
                CGameSound::FadeOut(CGameSound::FADESPEED_SLOW);
                CScreenFade::BlackOut();
            };
        }
        break;
        
    case STEP_FADEIN:
        {
            if (CGaugeResult::IsMissionResultEnd())
            {
                m_step = STEP_FADEWAIT;
                m_fTime = 0.0f;
                CGameSound::FadeOut(CGameSound::FADESPEED_SLOW);
                CScreenFade::BlackOut();
            };
        }
        break;
        
    case STEP_FADEWAIT:
        {
            if (!CScreenFade::IsFading())
            {
                m_step = STEP_END;
                m_fTime = 0.0f;
            };
        }
        break;

    default:
        break;
    };

    return (m_step >= STEP_END);
};


void CPlayNexusStageSeqState::OnDraw(const CStageBaseSequence* pSeq) const
{
    (void)pSeq;
    if (!CRogueNexus::HasBalancePrompt())
        return;

    const wchar* pText = CRogueNexus::GetBalancePrompt();
    CGameFont::SetHeightScaled(2.0f);
    CGameFont::SetRGBA(255, 210, 64, 255);
    CGameFont::Show(pText, -(CGameFont::GetStringWidth(pText) * 0.5f), -165.0f);
};


void CPlayNexusStageSeqState::RecoverHP(void)
{
    float recoveryRatio = (CRogueNexus::IsActive() ?
                           CRogueNexus::GetRecoveryRatio(CGameData::PlayParam().GetStageIndex()) :
                           0.1f);
    int32 shurikenBonus = (CRogueNexus::IsActive() ?
                           CRogueNexus::GetShurikenBonus(CGameData::PlayParam().GetStageIndex()) :
                           0);
    int32 playerNum = (CRogueNexus::IsActive() ? CGameProperty::GetPlayerNum() : 1);

    for (int32 i = 0; i < playerNum; ++i)
    {
        IGamePlayer* pGamePlayer = CGameProperty::Player(i);
        int32 hp = static_cast<int32>(static_cast<float>(pGamePlayer->GetHPMax()) * recoveryRatio);
        pGamePlayer->AddHP(hp);
        pGamePlayer->AddShurikenNum(shurikenBonus);
    };
};


void CPlayNexusStageSeqState::AwakePlayers(void)
{
    int32 nPlayerNum = CGameProperty::GetPlayerNum();
    for (int32 i = 0; i < nPlayerNum; ++i)
    {
        IGamePlayer* pGamePlayer = CGameProperty::Player(i);
        CPlayer* pPlayer = pGamePlayer->GetPlayer();
        pPlayer->Awake();
    };
};


void CPlayNexusStageSeqState::SleepPlayers(void)
{
    int32 nPlayerNum = CGameProperty::GetPlayerNum();
    for (int32 i = 0; i < nPlayerNum; ++i)
    {
        IGamePlayer* pGamePlayer = CGameProperty::Player(i);
        CPlayer* pPlayer = pGamePlayer->GetPlayer();
        pPlayer->Sleep();
    };
};


void CPlayNexusStageSeqState::StartEnemyGenerator(void)
{
    const int32 round = CGameData::PlayParam().GetStageIndex();
    const bool customEncounter = CRogueNexus::HasCustomEncounter(round);
    CGameObject* pGameObject = CGameObjectManager::GetNext(GAMEOBJECTTYPE::GIMMICK);
    while (pGameObject)
    {
        ASSERT(pGameObject->GetType() == GAMEOBJECTTYPE::GIMMICK);
        CGimmick* pGimmick = static_cast<CGimmick*>(pGameObject);
        
        if (pGimmick->GetID() == GIMMICKID::ID_G_SET)
            CGimmickManager::PostEvent(pGimmick->GetName(), "nexus_stage",
                                       customEncounter ? GIMMICKTYPES::EVENTTYPE_ENEMYKILL :
                                                         GIMMICKTYPES::EVENTTYPE_ACTIVATE);

        pGameObject = CGameObjectManager::GetNext(GAMEOBJECTTYPE::GIMMICK, pGameObject);
    };

    if (customEncounter)
        CRogueNexus::SpawnCurrentEncounter();
};


void CPlayNexusStageSeqState::SetItemBox(void)
{
    static const ITEMID::VALUE s_aItemList[] =
    {
        ITEMID::ID_HEAL_FULL,
        ITEMID::ID_HEAL_SMALL,
        ITEMID::ID_HEAL_SMALL,
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
    };

    static const ITEMID::VALUE s_aSecondWindItems[] =
    {
        ITEMID::ID_HEAL_SMALL,
        ITEMID::ID_HEAL_SMALL,
        ITEMID::ID_HEAL_SMALL,
        ITEMID::ID_HEAL_SMALL,
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
    };

    static const ITEMID::VALUE s_aArsenalItems[] =
    {
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
    };

    static const ITEMID::VALUE s_aHighStakesItems[] =
    {
        ITEMID::ID_HEAL_FULL,
        ITEMID::ID_HEAL_FULL,
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
        ITEMID::ID_MISSILE,
    };

    const ITEMID::VALUE* pItemList = s_aItemList;
    int32 itemCount = COUNT_OF(s_aItemList);

    if (CRogueNexus::IsActive())
    {
        switch (CRogueNexus::GetModifier(CGameData::PlayParam().GetStageIndex()))
        {
        case CRogueNexus::MODIFIER_SECOND_WIND:
            pItemList = s_aSecondWindItems;
            itemCount = COUNT_OF(s_aSecondWindItems);
            break;

        case CRogueNexus::MODIFIER_ARSENAL:
            pItemList = s_aArsenalItems;
            itemCount = COUNT_OF(s_aArsenalItems);
            break;

        case CRogueNexus::MODIFIER_HIGH_STAKES:
            pItemList = s_aHighStakesItems;
            itemCount = COUNT_OF(s_aHighStakesItems);
            break;

        default:
            break;
        };
    };

    ITEMID::VALUE aItemBoxList[8] = {};

    for (int32 i = 0; i < COUNT_OF(aItemBoxList); ++i)
        aItemBoxList[i] = ITEMID::ID_NONE;

    for (int32 i = 0; i < itemCount; ++i)
    {
        int32 nListIndex = 0;
        
        do
        {
            nListIndex = Math::RandRange(0, COUNT_OF(aItemBoxList));
        } while (aItemBoxList[nListIndex]);

        aItemBoxList[nListIndex] = pItemList[i];
    };

    GIMMICKPARAM::GIMMICK_ITEMBOX param;
    std::memset(&param, 0x00, sizeof(param));

    for (int32 i = 0; i < COUNT_OF(aItemBoxList); ++i)
    {                
        const float fAngleDelta = MATH_PI2 / static_cast<float>(COUNT_OF(aItemBoxList));
        
        param.m_vPosition.x = Math::Cos(static_cast<float>(i) * fAngleDelta) * 8.0f;
        param.m_vPosition.z = Math::Sin(static_cast<float>(i) * fAngleDelta) * 8.0f;
        param.m_vPosition.y = CWorldMap::GetMapHeight(&param.m_vPosition);
        param.m_id          = GIMMICKID::ID_N_ITEMBX;
        param.m_nItem       = aItemBoxList[i];
        CGimmickInfo::MakeName(param.m_szName, GIMMICKID::ID_N_ITEMBX, 0, i + 20);

        CGimmick* pGimmick = CGimmickManager::Create(GIMMICKID::ID_N_ITEMBX, 0, &param);
        ASSERT(pGimmick);
    };
};


void CPlayNexusStageSeqState::SetFailedMessage(void)
{
    if (CGameData::PlayParam().GetStage() == STAGEID::ID_ST60X_D04)
        CMessageManager::Request(SEGROUPID::VALUE(146));
};


void CPlayNexusStageSeqState::SetCameraUpdater(CStageBaseSequence* pSeq, IGameStageCameraUpdater* pCameraUpdater)
{
    if (m_pCameraUpdater)
    {
        delete m_pCameraUpdater;
        m_pCameraUpdater = nullptr;
    };

    if (pCameraUpdater)
    {
        m_pCameraUpdater = pCameraUpdater;
        pSeq->Stage().SetCameraUpdater(m_pCameraUpdater);
    }
    else
    {
        STAGEID::VALUE stageId = CGameData::PlayParam().GetStage();
        CStageInfo::CAMERAUPDATE cameraUpdateType = CStageInfo::GetCameraUpdateType(stageId);

        pSeq->Stage().SetCameraUpdater(cameraUpdateType);
    };
};
