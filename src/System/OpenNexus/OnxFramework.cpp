#include "OnxFramework.hpp"
#include "OnxClockDevice.hpp"
#include "OnxDebug.hpp"
#include "OnxFileManager.hpp"
#include "OnxGraphicsDevice.hpp"
#include "OnxInputsDevice.hpp"
#include "OnxMemory.hpp"
#include "OnxSoundDevice.hpp"

#include <SDL3/SDL.h>

#include <iostream>

namespace {
opennexus::OnxLaunchOptions g_launchOpts;
}

void COnxFramework::SetLaunchOptions(const opennexus::OnxLaunchOptions& opts) {
    g_launchOpts = opts;
}

const opennexus::OnxLaunchOptions& COnxFramework::GetLaunchOptions(void) {
    return g_launchOpts;
}

COnxFramework::COnxFramework(void) = default;
COnxFramework::~COnxFramework(void) = default;

bool COnxFramework::Initialize(void) {
    COnxDebug::Initialize();
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | (g_launchOpts.headless ? 0u : SDL_INIT_AUDIO))) {
        std::cerr << "[OpenNexus] SDL_Init failed: " << SDL_GetError() << "\n";
        return false;
    }

    m_pMemory = new COnxMemory();
    m_pClockDevice = new COnxClockDevice();
    m_pOnxGraphics = new COnxGraphicsDevice(g_launchOpts);
    m_pGraphicsDevice = m_pOnxGraphics;
    m_pFileManager = new COnxFileManager(g_launchOpts.rootDir, g_launchOpts.safeMode);
    m_pInputsDevice = new COnxInputsDevice();
    m_pSoundDevice = new COnxSoundDevice(g_launchOpts.headless);

    if (!m_pSoundDevice->Initialize()) {
        std::cerr << "[OpenNexus] Sound init failed (continuing silent).\n";
    }
    m_pSoundDevice->StartupFramework();

    return CFramework::Initialize();
}

void COnxFramework::Terminate(void) {
    CFramework::Terminate();

    if (m_pSoundDevice) {
        m_pSoundDevice->ShutdownFramework();
        m_pSoundDevice->Terminate();
        delete m_pSoundDevice;
        m_pSoundDevice = nullptr;
    }
    delete m_pInputsDevice; m_pInputsDevice = nullptr;
    delete m_pFileManager;  m_pFileManager = nullptr;
    delete m_pGraphicsDevice; m_pGraphicsDevice = nullptr; m_pOnxGraphics = nullptr;
    delete m_pClockDevice;  m_pClockDevice = nullptr;
    delete m_pMemory;       m_pMemory = nullptr;
    COnxDebug::Terminate();
    SDL_Quit();
}

void COnxFramework::Run(void) {
    while (!IsEnded()) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                m_quitRequested = true;
            }
        }
        Move();
        Render();
        if (!g_launchOpts.screenshotPath.empty() &&
            g_launchOpts.smokeFrames > 0 &&
            m_frameCount + 1 == g_launchOpts.smokeFrames &&
            m_pOnxGraphics) {
            if (m_pOnxGraphics->SaveScreenshot(g_launchOpts.screenshotPath)) {
                std::cout << "[OpenNexus] Wrote screenshot: " << g_launchOpts.screenshotPath.string() << "\n";
            }
        }
        Flip();
        ++m_frameCount;
    }
}

bool COnxFramework::IsEnded(void) const {
    if (m_quitRequested) return true;
    if (g_launchOpts.smokeFrames > 0 && m_frameCount >= g_launchOpts.smokeFrames) return true;
    return CFramework::IsEnded();
}
