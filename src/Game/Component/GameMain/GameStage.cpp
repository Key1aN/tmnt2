#include "GameStage.hpp"
#include "GameStageCameraUpdater.hpp"
#include "GameStageGauge.hpp"
#include "GameStagePause.hpp"
#include "GameProperty.hpp"
#include "GamePlayer.hpp"
#include "GameRadar.hpp"
#include "GameToon.hpp"
#include "AutoHpCtrlObj.hpp"

#include "Game/Component/Gauge/GaugeInformation.hpp"
#include "Game/Component/Gauge/GaugeManager.hpp"
#include "Game/Component/GameData/GameData.hpp"
#include "Game/Component/Effect/EffectManager.hpp"
#include "Game/Component/Shot/ShotManager.hpp"
#include "Game/Component/Enemy/EnemyParameter.hpp"
#include "Game/Component/Gimmick/GimmickManager.hpp"
#include "Game/Component/Gimmick/GimmickInfo.hpp"
#include "Game/Sequence/Nexus/RogueNexus.hpp"
#include "Game/System/Texture/TextureManager.hpp"
#include "Game/System/Model/ModelManager.hpp"
#include "Game/System/Model/ToonManager.hpp"
#include "Game/System/Motion/MotionManager.hpp"
#include "Game/System/Hit/BodyHitManager.hpp"
#include "Game/System/Hit/HitAttackManager.hpp"
#include "Game/System/Map/WorldMap.hpp"
#include "Game/System/Lighting/CoolLighting.hpp"
#include "Game/System/Map/MapCamera.hpp"
#include "Game/System/GameObject/GameObjectManager.hpp"
#include "Game/System/Character/CharacterManager.hpp"
#include "Game/System/MotionParameter/MotionParameterManager.hpp"
#include "Game/System/Sound/VoiceManager.hpp"
#include "Game/System/Sound/MessageManager.hpp"
#include "Game/System/Misc/ScreenFade.hpp"
#include "Game/System/Misc/RenderStateManager.hpp"
#include "System/Common/Camera.hpp"
#include "System/Common/Controller.hpp"

#if defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS)
#include "GameStageDebug.hpp"
#include "Game/System/Misc/DebugShape.hpp"

#if defined(TARGET_PC)
#include "Game/System/2d/GameFont.hpp"
#include "System/Common/Sprite.hpp"
#include "System/Common/System2D.hpp"
#include "System/PC/PCEnhancedGraphics.hpp"
#define GAMESTAGE_ENHANCED_GRAPHICS


/* Enhanced Graphics: short confirmation after F8 / Shift+F8 (bottom-left, HUD layer). */
static void DrawEnhancedGraphicsToast(void)
{
    char szText[96];
    float fAlpha = 0.0f;
    if (!CEnhancedGraphics::GetToast(szText, sizeof(szText), &fAlpha) || !CGameFont::IsOpen())
        return;

    const float x = CSprite::m_fVirtualScreenX + 14.0f;
    const float y = CSprite::m_fVirtualScreenY + CSprite::m_fVirtualScreenH - 34.0f;
    const RwUInt8 a = static_cast<RwUInt8>(Clamp(fAlpha, 0.0f, 1.0f) * 255.0f);

    CSystem2D::PushRenderState();
    CGameFont::SetHeight(13.0f);
    CGameFont::SetRGBA(0x00, 0x00, 0x00, static_cast<RwUInt8>(a * 0.85f));
    CGameFont::Show(szText, x + 1.0f, y + 1.0f);
    CGameFont::SetRGBA(0xFF, 0xD8, 0x50, a);
    CGameFont::Show(szText, x, y);
    CSystem2D::PopRenderState();
};
#endif /* defined(TARGET_PC) */
#endif /* defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS) */

#if defined(TMNT2_DEBUG_TOOLS)
#include "Game/Component/TurtleCompanions/TurtleCompanions.hpp"
#endif /* defined(TMNT2_DEBUG_TOOLS) */

#ifdef TARGET_PC
#include "System/PC/PCModFeatures.hpp"
#include "System/PC/PCSpecific.hpp"
#include "System/PC/PCPhysicalControllerKey.hpp"
#endif /* TARGET_PC */

#ifdef TARGET_WEB
#include "System/Web/WebSpecific.hpp"
#include "System/Web/WebPhysicalController.hpp"
#endif /* TARGET_WEB */


/*static*/ CGameStage* CGameStage::m_pCurrent = nullptr;


/*static*/ CGameStage* CGameStage::GetCurrent(void)
{
    return m_pCurrent;
};


CGameStage::CGameStage(void)
: m_idStage(STAGEID::ID_NONE)
, m_nPauseLevel(0)
, m_systemstate(SYSTEMSTATE_NONE)
, m_bCreatedGauge(false)
, m_bCreatedGimmick(false)
, m_bCreatedRadar(false)
, m_bPlayStarted(false)
, m_fTimer(0.0f)
, m_result(RESULT_NONE)
, m_resultParam(-1)
, m_nBossGaugeNum(0)
, m_pWorld(nullptr)
, m_pMapCamera(nullptr)
, m_pRecoveryObj(nullptr)
, m_pCameraUpdater(nullptr)
, m_pPauseHandler(nullptr)
, m_apExGauge()
, m_pauseType(PAUSETYPE_MENU)
{
    std::memset(m_apExGauge, 0x00, sizeof(m_apExGauge));  
};


CGameStage::~CGameStage(void)
{
    ;
};


void CGameStage::Initialize(void)
{
    m_idStage = CGameData::PlayParam().GetStage();
    m_nPauseLevel = 0;
    m_systemstate = SYSTEMSTATE_NONE;
    m_bCreatedGauge = false;
    m_bCreatedGimmick = false;
    m_bCreatedRadar = false;
    m_bPlayStarted = false;
    m_fTimer = 0.0f;
    m_result = RESULT_NONE;
    m_resultParam = -1;
    m_nBossGaugeNum = 0;
    m_pWorld = nullptr;
    m_pMapCamera = nullptr;
    m_pRecoveryObj = nullptr;
    m_pCameraUpdater = CDefaultCameraUpdater::Instance();
    m_pPauseHandler = CDummyStagePause::Instance();
    std::memset(m_apExGauge, 0x00, sizeof(m_apExGauge));

    CTextureManager::GenerationInc();
    CModelManager::Initialize();
    CMotionManager::Initialize();
    CToonManager::Initialize();
    CWorldMap::Initialize();
    CBodyHitManager::Initialize();
    CHitAttackManager::Initialize();
    CGameObjectManager::Initialize();
    CEffectManager::Initialize();
    CGimmickManager::Initialize();
    CShotManager::Initialize();
    CMotionParameterManager::Initialize();
    CCharacterManager::Initialize();
    CEnemyParameter::Initialize();
    CGameProperty::Initialize();
    CMessageManager::Initialize();
    CVoiceManager::Initialize();

    m_pCurrent = this;

#if defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS)
    CDebugShape::Initialize();
    CGameStageDebug::Reset();
#endif /* defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS) */

#if defined(TMNT2_DEBUG_TOOLS)
    CTurtleCompanions::OnStageInitialize();
#endif /* defined(TMNT2_DEBUG_TOOLS) */
};


void CGameStage::Terminate(void)
{
#if defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS)
    CDebugShape::Terminate();
#endif /* defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS) */

#if defined(TMNT2_DEBUG_TOOLS)
    CTurtleCompanions::OnStageTerminate();
#endif /* defined(TMNT2_DEBUG_TOOLS) */
    
    m_pCurrent = nullptr;

    m_pPauseHandler->Stop();
    CGameProperty::Terminate();
    CGameObjectManager::Terminate();
    CEnemyParameter::Terminate();
    CCharacterManager::Terminate();
    CMotionParameterManager::Terminate();
    CShotManager::Terminate();
    CGimmickManager::Terminate();
    CEffectManager::Terminate();
    CBodyHitManager::Terminate();
    CHitAttackManager::Terminate();
    CWorldMap::Terminate();
    CToonManager::Terminate();
    CMotionManager::Terminate();
    CModelManager::Terminate();
    CTextureManager::GenerationDec();
    CMessageManager::Terminate();
    CVoiceManager::Terminate();
};


void CGameStage::Start(void)
{
    CWorldMap::OnLoaded();

    RpWorld* pWorld = CWorldMap::GetWorld();
    createCamera(pWorld);

    CGaugeInformation::Initialize();
    GameToon::SetTextureSetOfStage(m_idStage);
    CGimmickManager::CreateStageSpecialGimmick(m_idStage);
    
    changeSystemState(SYSTEMSTATE_NORMAL);
};


void CGameStage::Stop(void)
{
    changeSystemState(SYSTEMSTATE_NONE);
    m_bPlayStarted = false;
    stopExGauge();
    destroyExGauge();
    updatePlayData();
    updateResultData();    
    CGaugeInformation::Terminate();
    
    if (m_bCreatedGauge)
        CGaugeManager::Terminate();
    
    if (m_bCreatedRadar)
        CGameRadar::Terminate();
    
    destroyCamera();
};


void CGameStage::Period(void)
{
    if (m_systemstate == SYSTEMSTATE_NONE)
        return;

    float dt = CGameProperty::GetElapsedTime();
    
    if (IsPaused())
	{
		ASSERT(m_pPauseHandler);
		if (m_pPauseHandler->Update())
		{
			m_pPauseHandler->Stop();
			resume();
			m_pPauseHandler = CDummyStagePause::Instance();
		};
	}
	else
	{
		m_pCameraUpdater->Update(m_pMapCamera);

		if (m_bPlayStarted && (m_systemstate == SYSTEMSTATE_NORMAL))
            m_fTimer += dt;

#if defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS)
        CDebugShape::Period(dt);
#endif /* defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS) */
        CGameProperty::Period();
        if (m_bCreatedRadar)
            CGameRadar::Update();
        CWorldMap::Period();
		CGameObjectManager::Period();
		CHitAttackManager::Period();
		CShotManager::Period();
		CGimmickManager::DispatchEvent();
		CEffectManager::Period();
		CGaugeInformation::MissionInfoPeriod();
        CMessageManager::Period();
        CVoiceManager::Period();

        if (m_bCreatedGauge)
		{
			CGaugeManager::Period();
			updateExGauge();
		};
    };

#if defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS)
    ++CGameStageDebug::STAGE_TICK;
#endif /* defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS) */
};


void CGameStage::Draw(void) const
{
    if (m_systemstate == SYSTEMSTATE_NONE)
        return;

    ASSERT(m_pMapCamera);

#if defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS)
    CDebugShape::FrameBegin();
#endif /* defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS) */

    if (m_pMapCamera->BeginScene())
    {
        CRenderStateManager::SetDefault();
        CWorldMap::Draw(CWorldMap::DRAWTYPE_NORMAL);
		CGimmickManager::Draw(CGimmickInfo::DRAWPRI_PRECHARA);
        CCharacterManager::Draw();
        CGimmickManager::Draw(CGimmickInfo::DRAWPRI_POSTCHARA);
        CWorldMap::Draw(CWorldMap::DRAWTYPE_AFTER);
#if defined(GAMESTAGE_ENHANCED_GRAPHICS)
        CEnhancedGraphics::WaterDraw();     /* after characters so submerged parts sort by depth; before splashes */
        CCoolLighting::DrawFloorGlow();     /* light pools under effect lights, over floor and water */
#endif /* defined(GAMESTAGE_ENHANCED_GRAPHICS) */
        CShotManager::Draw();
        CGimmickManager::Draw(CGimmickInfo::DRAWPRI_POSTALPHAMAP);

#if defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS)
        CDebugShape::Draw3D();
#endif /* defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS) */
        
        CEffectManager::Draw(CCamera::CameraCurrent());        

#if defined(GAMESTAGE_ENHANCED_GRAPHICS)
        CEnhancedGraphics::PostProcess();   /* 3D scene only: radar, gauges and every 2D HUD element come after */
#endif /* defined(GAMESTAGE_ENHANCED_GRAPHICS) */
        
        if (m_bCreatedRadar)
            CGameRadar::Draw();

        if (m_bCreatedGauge)
            CGaugeManager::Draw();

        m_pMapCamera->EndScene();
    };

#if defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS)
	CDebugShape::Draw2D();
    CDebugShape::FrameEnd();
#endif /* defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS) */

    for (int32 i = 0; i < m_nBossGaugeNum; ++i)
        CGaugeInformation::BossGaugeDraw(i);

    CMessageManager::Draw();

    if(IsPaused())
    {
        ASSERT(m_pPauseHandler);
        m_pPauseHandler->Draw();        
    };

    CGaugeInformation::MissionInfoDraw();
    CGaugeInformation::DispBattleNexusInfo();

#if defined(GAMESTAGE_ENHANCED_GRAPHICS)
    DrawEnhancedGraphicsToast();
#endif /* defined(GAMESTAGE_ENHANCED_GRAPHICS) */
};


void CGameStage::AddGauge(void)
{
    if (m_bCreatedGauge)
        return;

    CGaugeManager::Initialize();
    CGameRadar::Initialize(20.0f);

    createExGauge();
    startExGauge();

    m_bCreatedGauge = true;
    m_bCreatedRadar = true;
};


void CGameStage::AddStageObjects(void)
{
    if (m_bCreatedGimmick)
        return;

    CGimmickManager::CreateSetGimmick();
    m_bCreatedGimmick = true;    
};


void CGameStage::AddPlayers(bool bBlink)
{
#if defined(TMNT2_DEBUG_TOOLS)
    // Turtle Companions: one game player per turtle, the human on one of them.
    if (CTurtleCompanions::AddPlayers(bBlink))
    {
        addRecoveryObj();
        return;
    };
#endif /* defined(TMNT2_DEBUG_TOOLS) */

    int32 charainfoNum = CGameData::PlayParam().GetCharaInfoNum();
    if ((CGameData::PlayParam().GetStageMode() == GAMETYPES::STAGEMODE_RIDE) &&
        (charainfoNum > GAMETYPES::PLAYERS_MAX))
        charainfoNum = GAMETYPES::PLAYERS_MAX;
    for (int32 i = 0; i < charainfoNum; ++i)
    {
        const CGamePlayParam::CHARAINFO& rCharaInfo = CGameData::PlayParam().CharaInfo(i);

       CGameProperty::AddPlayerCharacter(rCharaInfo.m_iPlayerNo,
                                         rCharaInfo.m_CharacterID,
                                         rCharaInfo.m_Costume);

		if (CGameData::PlayParam().GetStageMode() != GAMETYPES::STAGEMODE_RIDE)
			CGimmickManager::SetPlayerStartPosition(rCharaInfo.m_iPlayerNo, bBlink);
    };

    int32 playerNum = CGameData::PlayParam().GetPlayerNum();
    for (int32 i = 0; i < playerNum; ++i)
    {
        IGamePlayer* pGameplayer = CGameProperty::Player(i);
        CGamePlayParam::PLAYERCONTEXT& playerCtx = CGameData::PlayParam().PlayerContext(i);

        pGameplayer->LoadContext(playerCtx);
    };

    addRecoveryObj();
};


void CGameStage::addRecoveryObj(void)
{
    if (CGameData::Record().Secret().IsUnlockedSecret(SECRETID::ID_CHEATCODE_SELFRECOVERY))
    {
        m_pRecoveryObj = new CAutoHpCtrlObj(CAutoHpCtrlObj::MODE_RECOVER);
    }
    else if (CGameData::Record().Secret().IsUnlockedSecret(SECRETID::ID_CHALLENGE_POISON))
    {
        m_pRecoveryObj = new CAutoHpCtrlObj(CAutoHpCtrlObj::MODE_DAMAGE);
    };
};


void CGameStage::StartPlay(void)
{
    CGimmickManager::NotifyPlayStarted();
    m_bPlayStarted = true;
};


bool CGameStage::CheckPauseMenu(void) const
{
#if defined(TARGET_PC)
    if (CPCSpecific::IsKeyTrigger(DIK_ESCAPE))
        return true;

    if (!CPCModFeatures::IsDebugToolsEnabled())
        return false;

    uint32 trigger =
        CController::GetDigitalTrigger(CController::CONTROLLER_LOCKED_ON_VIRTUAL) |
        CController::GetDigitalTrigger(CController::CONTROLLER_UNLOCKED_ON_VIRTUAL);
    return ((trigger & CController::DIGITAL_START) != 0);
#elif defined(TARGET_WEB)
    if (CWebSpecific::IsMobilePlatform())
        return CController::GetDigitalTrigger(CController::CONTROLLER_LOCKED_ON_VIRTUAL, CController::DIGITAL_START);

    return CWebPhysicalController::IsKeyTrigger(SDL_SCANCODE_ESCAPE);
#else
    return CController::GetDigitalTrigger(CController::CONTROLLER_LOCKED_ON_VIRTUAL, CController::DIGITAL_START);
#endif
};


void CGameStage::StartPause(PAUSETYPE pausetype, void* param /*= nullptr*/)
{
    if (CScreenFade::IsDrawing())
        return;
    
    IGameStagePause* pPauseHandler = nullptr;

    switch (pausetype)
    {
    case PAUSETYPE_MENU:
        pPauseHandler = CMenuStagePause::Instance();
        break;

    case PAUSETYPE_TUTORIAL:
        pPauseHandler = CTutorialStagePause::Instance();
        break;

    default:
        ASSERT(false);
        break;
    };

    if (pPauseHandler && (m_pPauseHandler != pPauseHandler))
    {
        m_pauseType = pausetype;
        
        m_pPauseHandler->Stop();
        m_pPauseHandler = pPauseHandler;
        m_pPauseHandler->Start(param);
        
        pause();
    };
};


bool CGameStage::IsPaused(void) const
{
    return (m_nPauseLevel > 0);
};


CGameStage::PAUSETYPE CGameStage::GetPauseType(void) const
{
    return m_pauseType;
};


void CGameStage::BeginDemo(void)
{
    changeSystemState(SYSTEMSTATE_DEMO);
};


void CGameStage::EndDemo(void)
{
    changeSystemState(SYSTEMSTATE_NORMAL);
};


void CGameStage::BeginPlayerNegateDamage(void)
{
    CGamePlayer::SetDamageNegation(true);
};


void CGameStage::EndPlayerNegateDamager(void)
{
    CGamePlayer::SetDamageNegation(false);
};


bool CGameStage::SetResult(RESULT result)
{
    if (m_result)
        return false;

    if (result)
        changeSystemState(SYSTEMSTATE_DEMO);

    m_result = result;

    return true;
};


void CGameStage::NotifyGameClear(CGamePlayResult::CLEARSUB clearsub)
{
    if (SetResult(RESULT_GAMECLEAR))
        CGameData::PlayResult().SetClearSub(clearsub);
};


void CGameStage::NotifyGameOver(void)
{
    if (SetResult(RESULT_GAMEOVER))
        CGameData::PlayResult().SetAreaResult(CGamePlayResult::AREARESULT_GAMEOVER);
};


void CGameStage::NotifyPlayerDead(int32 nPlayerNo)
{
    if (SetResult(RESULT_PLAYERDED))
    {
        m_resultParam = nPlayerNo;
        CGameData::PlayResult().SetAreaResult(CGamePlayResult::AREARESULT_GAMEOVER);
    };
};


int32 CGameStage::GetDeadPlayer(void) const
{
    return m_resultParam;
};


void CGameStage::NotifyEnemyDead(CEnemy* pEnemy)
{
    if (m_apExGauge[EXGAUGE_THREERACE])
        static_cast<CThreeRaceExGauge*>(m_apExGauge[EXGAUGE_THREERACE])->HandleEnemyDestroyed(pEnemy);
};


void CGameStage::NotifyEnemyDamaged(CEnemy* pEnemy, int32 nRemainHP)
{
    if (m_apExGauge[EXGAUGE_BOSS])
        static_cast<CBossExGauge*>(m_apExGauge[EXGAUGE_BOSS])->HandleEnemyDamaged(pEnemy, nRemainHP);
};


CGameStage::RESULT CGameStage::GetResult(void) const
{
    return m_result;
};


CMapCamera* CGameStage::GetMapCamera(void) const
{
    return m_pMapCamera;
};


void CGameStage::SetCameraUpdater(CStageInfo::CAMERAUPDATE cameraupdtype)
{
    switch (cameraupdtype)
    {
    case CStageInfo::CAMERAUPDATE_NORMAL:
	case CStageInfo::CAMERAUPDATE_RIDE:
        m_pCameraUpdater = CDefaultCameraUpdater::Instance();
        break;

    case CStageInfo::CAMERAUPDATE_BOSSBATTLE:
        m_pCameraUpdater = CBossBattleCameraUpdater::Instance();
        break;

    default:
        ASSERT(false);
        break;
    };
};


void CGameStage::SetCameraUpdater(IGameStageCameraUpdater* pCameraUpdater)
{
	m_pCameraUpdater = (pCameraUpdater ? pCameraUpdater : CDefaultCameraUpdater::Instance());
};


#if defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS)
void CGameStage::DebugUpdateCamera(void)
{
    if (m_pCameraUpdater && m_pMapCamera)
        m_pCameraUpdater->Update(m_pMapCamera);
};
#endif /* defined(_DEBUG) || defined(TMNT2_DEBUG_TOOLS) */


void CGameStage::pause(void)
{
    ++m_nPauseLevel;
};


void CGameStage::resume(void)
{
    ASSERT(m_nPauseLevel >= 0);
    
    if (--m_nPauseLevel < 0)
        m_nPauseLevel = 0;
};


void CGameStage::updatePlayData(void)
{
#if defined(TMNT2_DEBUG_TOOLS)
    if (CTurtleCompanions::SavePlayData())
        return;
#endif /* defined(TMNT2_DEBUG_TOOLS) */

	int32 nPlayerNum = CGameProperty::GetPlayerNum();
    for (int32 i = 0; i < nPlayerNum; ++i)
        CGameProperty::Player(i)->SaveContext(CGameData::PlayParam().PlayerContext(i));
};


void CGameStage::updateResultData(void)
{
    if (CStageInfo::GetMode(m_idStage) == GAMETYPES::STAGEMODE_RIDE)
        return;

    if (CGameProperty::GetPlayerNum() > 0)
    {
        CGameData::PlayResult().SetStageClearSecond(m_fTimer);
        CGameData::PlayResult().SetRemainedHP(CGameProperty::Player(0)->GetHP());
    };
};


void CGameStage::createCamera(RpWorld* pWorld)
{
    ASSERT(!m_pMapCamera);
    
    m_pWorld = pWorld;

    m_pMapCamera = new CMapCamera;
    m_pMapCamera->WorldAddCamera(pWorld);
    m_pMapCamera->SetCameraMode(CMapCamera::MODE_AUTOCHANGE);

    CGameProperty::SetMapCamera(m_pMapCamera);
    CGameProperty::SetCurrentRwCamera(m_pMapCamera->GetRwCamera());
    CGameSound::AttachCamera(m_pMapCamera->GetRwCamera());
};


void CGameStage::destroyCamera(void)
{
    if (!m_pMapCamera)
        return;

    if (m_pWorld)
    {
        CGameSound::DetachCamera();

        m_pMapCamera->WorldRemoveCamera(m_pWorld);
        m_pWorld = nullptr;
    };

    delete m_pMapCamera;
    m_pMapCamera = nullptr;
};


void CGameStage::createExGauge(void)
{
    STAGEID::VALUE stageId = CGameData::PlayParam().GetStage();
    const int32 round = CGameData::PlayParam().GetStageIndex();
    const bool bRogueEncounter = CRogueNexus::IsActive() && CRogueNexus::HasCustomEncounter(round);
    if (bRogueEncounter || CStageInfo::IsBossGaugeNecessary(stageId))
    {
        if (bRogueEncounter)
            m_nBossGaugeNum = Clamp(CRogueNexus::GetEncounterEnemyCount(round), 1, CGaugeInformation::BOSS_GAUGE_MAX);
        else if (CStageInfo::GetGaugeEnemyID(stageId, 1))
            m_nBossGaugeNum = 2;
        else
            m_nBossGaugeNum = 1;

        m_apExGauge[EXGAUGE_BOSS] = new CBossExGauge();
    };

    if ((stageId == STAGEID::ID_ST11J)  ||
        (stageId == STAGEID::ID_ST15N)  ||
        (stageId == STAGEID::ID_ST20F)  ||
        (stageId == STAGEID::ID_ST39N)  ||
        (stageId == STAGEID::ID_ST40OB) ||
        (stageId == STAGEID::ID_ST45N))
    {
        m_apExGauge[EXGAUGE_TIMER] = new CTimerExGauge();
    };

    switch (stageId)
    {
    case STAGEID::ID_ST40OB:
        m_apExGauge[EXGAUGE_COUNTER] = new CCounterExGauge();
        break;
        
    case STAGEID::ID_ST15N:
        m_apExGauge[EXGAUGE_LIFE] = new CLifeExGauge();
        break;
        
    case STAGEID::ID_ST45N:
        m_apExGauge[EXGAUGE_THREERACE] = new CThreeRaceExGauge();
        break;

    default:
        break;
    };
};


void CGameStage::destroyExGauge(void)
{
    for (int32 i = 0; i < COUNT_OF(m_apExGauge); ++i)
    {
        if (m_apExGauge[i])
        {
            delete m_apExGauge[i];
            m_apExGauge[i] = nullptr;
        };
    };
};


void CGameStage::startExGauge(void)
{
    for (int32 i = 0; i < COUNT_OF(m_apExGauge); ++i)
    {
        if (m_apExGauge[i])
            m_apExGauge[i]->Start();
    };
};


void CGameStage::stopExGauge(void)
{
    for (int32 i = 0; i < COUNT_OF(m_apExGauge); ++i)
    {
        if (m_apExGauge[i])
            m_apExGauge[i]->Stop();        
    };
};


void CGameStage::updateExGauge(void)
{
    for (int32 i = 0; i < COUNT_OF(m_apExGauge); ++i)
    {
        if (m_apExGauge[i])
            m_apExGauge[i]->Update();
    };
};


void CGameStage::changeSystemState(SYSTEMSTATE sysstate)
{
    SYSTEMSTATE systemstatePrev = m_systemstate;
    m_systemstate = sysstate;

    if (m_systemstate != systemstatePrev)
    {
        if (m_systemstate == SYSTEMSTATE_DEMO)
        {
            CHitAttackManager::Pause();
            BeginPlayerNegateDamage();
        }
        else if (systemstatePrev == SYSTEMSTATE_DEMO)
        {
            EndPlayerNegateDamager();
            CHitAttackManager::Resume();
        };
    };
};

