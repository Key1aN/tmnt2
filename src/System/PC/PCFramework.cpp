#include "PCFramework.hpp"
#include "PCTypedefs.hpp"
#include "PCSpecific.hpp"
#include "PCSystem.hpp"
#include "PCSetting.hpp"
#include "PCTimer.hpp"
#include "PCFrameStats.hpp"
#include "PCMemory.hpp"
#include "PCGraphicsDevice.hpp"
#include "PCInputsDevice.hpp"
#include "PCClockDevice.hpp"
#include "PCSoundDevice.hpp"
#include "PCError.hpp"
#include "PCFrameSkipController.hpp"
#include "PCCrashReporter.hpp"
#if defined(TMNT2_DEBUG_TOOLS)
#include "PCDevBridge.hpp"
#endif /* defined(TMNT2_DEBUG_TOOLS) */

#include "File/PCFileManager.hpp"

#include "System/Common/Process/ProcessDispatcher.hpp"
#include "System/Common/Configure.hpp"


/*static*/ CPCFramework* CPCFramework::m_pInstance = nullptr;


/*static*/ CPCFramework& CPCFramework::Instance(void)
{
    ASSERT(m_pInstance);
    return *m_pInstance;
};


CPCFramework::CPCFramework(void)
: m_pSystem(nullptr)
, m_pTimer(nullptr)
, m_pPCGraphicsDevice(nullptr)
, m_pPCSoundDevice(nullptr)
, m_pFrameSkipController(nullptr)
{
    ASSERT(m_pInstance == nullptr);
    m_pInstance = this;
};


CPCFramework::~CPCFramework(void)
{
    ASSERT(m_pInstance == this);
    m_pInstance = nullptr;
};


bool CPCFramework::Initialize(void)
{
    if (CConfigure::CheckArg("mp"))
        m_pMemory = new CPCMemoryPool;
    else
        m_pMemory = new CPCMemory;

    m_pSystem = new CPCSystem(this);
    if (!m_pSystem->Initialize())
    {
        OUTPUT("pcsystem init failed\n");
        return false;
    };

    m_pTimer = new CPCTimer;
    m_pClockDevice = new CPCClockDevice;
    m_pPCGraphicsDevice = new CPCGraphicsDevice;
    m_pGraphicsDevice = m_pPCGraphicsDevice;
    m_pFileManager = new CPCFileManager;
    m_pInputsDevice = new CPCInputsDevice;
    m_pPCSoundDevice = new CPCSoundDevice;
    m_pFrameSkipController = new CPCFrameSkipController;

    if (!m_pPCSoundDevice->Initialize())
    {
        OUTPUT("adx sound init failed\n");
        CPCError::ShowNoRet("Sound initialize failed");
        return false;
    };

    if (!m_pPCSoundDevice->StartupFramework())
    {
        OUTPUT("lib sound init failed\n");
        CPCError::ShowNoRet("Sound framework initialize failed");
        return false;
    };

    if (!CFramework::Initialize())
    {
        OUTPUT("framework initialize failed\n");
        return false;
    };

    ShowWindow(CPCSpecific::m_hWnd, SW_SHOW);
    SetForegroundWindow(CPCSpecific::m_hWnd);

    return true;
};


void CPCFramework::Terminate(void)
{
    CFramework::Terminate();

    if (m_pFrameSkipController)
    {
        delete m_pFrameSkipController;
        m_pFrameSkipController = nullptr;
    };

    if (m_pPCSoundDevice)
    {
        m_pPCSoundDevice->ShutdownFramework();
        m_pPCSoundDevice->Terminate();
        delete m_pPCSoundDevice;
        m_pPCSoundDevice = nullptr;
    };

    if (m_pInputsDevice)
    {
        delete m_pInputsDevice;
        m_pInputsDevice = nullptr;
    };
    
    if (m_pFileManager)
    {
        delete m_pFileManager;
        m_pFileManager = nullptr;
    };

    if (m_pGraphicsDevice)
    {
        delete m_pGraphicsDevice;
        m_pGraphicsDevice = nullptr;
    };
    
    if (m_pClockDevice)
    {
        delete m_pClockDevice;
        m_pClockDevice = nullptr;
    };

    if (m_pTimer)
    {
        delete m_pTimer;
        m_pTimer = nullptr;
    };

    if (m_pSystem)
    {
        m_pSystem->Terminate();
        delete m_pSystem;
        m_pSystem = nullptr;
    };

    if (m_pMemory)
    {
        delete m_pMemory;
        m_pMemory = nullptr;
    };
};


void CPCFramework::Run(void)
{
    while (!IsEnded())
    {
        if (!m_pSystem->Run())
            break;
    };
};


void CPCFramework::Move(void)
{
#if defined(TMNT2_DEBUG_TOOLS)
    CPCDevBridge::FrameTick();
#endif /* defined(TMNT2_DEBUG_TOOLS) */
    CFramework::Move();
};


void CPCFramework::Render(void)
{
    ASSERT(m_pFrameSkipController);
    ASSERT(m_pGraphicsDevice);

    m_pFrameSkipController->Sync();
    m_pGraphicsDevice->SetFlipEnable(!m_pFrameSkipController->IsSkip());
#if defined(TMNT2_DEBUG_TOOLS)
    CPCFrameStats::SetDrawSkipped(m_pFrameSkipController->IsSkip());
#endif /* defined(TMNT2_DEBUG_TOOLS) */

    if (m_pGraphicsDevice->RenderBegin())
    {
        if (!m_pFrameSkipController->IsSkip())
            m_pProcessDispatcher->Draw();

        m_pGraphicsDevice->RenderEnd();
    };

#if defined(TMNT2_DEBUG_TOOLS)
    CPCDevBridge::PostRenderTick();
#endif /* defined(TMNT2_DEBUG_TOOLS) */
};


void CPCFramework::FlipNoSync(void)
{
    m_pGraphicsDevice->Flip();
};


CPCGraphicsDevice& CPCFramework::GraphicsDevice(void)
{
    ASSERT(m_pGraphicsDevice);
    return *m_pPCGraphicsDevice;
};


bool CPCFramework::SetVideomode(int32 No)
{
    if (!GraphicsDevice().IsFullscreen())
        ShowWindow(CPCSpecific::m_hWnd, SW_HIDE);

    bool bResult = GraphicsDevice().SetVideomode(No);

    if (!GraphicsDevice().IsFullscreen())
    {
        ShowWindow(CPCSpecific::m_hWnd, SW_SHOW);
        SetForegroundWindow(CPCSpecific::m_hWnd);
    };

    GraphicsDevice().GetVideomode(No, CPCSetting::m_videomode);

    return bResult;
};


bool CPCFramework::GetVideomode(int32 No, PC::VIDEOMODE& vm)
{
    return GraphicsDevice().GetVideomode(No, vm);
};


int32 CPCFramework::GetVideomodeCur(void)
{
    return GraphicsDevice().GetVideomodeCur();
};


int32 CPCFramework::GetVideomodeNum(void)
{
    return GraphicsDevice().GetVideomodeNum();
};


bool CPCFramework::ApplyDisplaySettings(int32 nVideomodeNo,
                                        int32 nMSAASamples,
                                        bool bVideomodeChanged)
{
    CPCSetting::SetMSAASamples(nMSAASamples);
    CPCCrashReporter::Breadcrumb("MSAA display_apply requested=%d videomode_changed=%d",
                                 CPCSetting::m_nMSAASamples,
                                 (bVideomodeChanged ? 1 : 0));

    bool bResult = (bVideomodeChanged ? SetVideomode(nVideomodeNo)
                                      : GraphicsDevice().ApplyConfiguredMultiSampling());

    char szDisplay[384] = {};
    CPCGraphicsDevice::DescribeDisplay(szDisplay, sizeof(szDisplay));
    CPCCrashReporter::Breadcrumb("DISPLAY display_apply result=%d %s", (bResult ? 1 : 0), szDisplay);

    return bResult;
};


int32 CPCFramework::GetMultiSamplingSamples(void) const
{
    return CPCSetting::m_nMSAASamples;
};


void CPCFramework::SetSkipEnable(bool bState)
{
    m_pFrameSkipController->SetEnable(bState);
};
