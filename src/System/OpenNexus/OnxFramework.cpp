#include "OnxFramework.hpp"
#include "OnxClockDevice.hpp"
#include "OnxDebug.hpp"
#include "OnxFileManager.hpp"
#include "OnxGraphicsDevice.hpp"
#include "OnxInputsDevice.hpp"
#include "OnxMemory.hpp"
#include "OnxPhysicalController.hpp"
#include "OnxSoundDevice.hpp"
#include "System/Common/Controller.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <unordered_map>

namespace {
opennexus::OnxLaunchOptions g_launchOpts;
std::unordered_map<int, uint32> g_injectedFrames;

void ParseInjectInput(const std::string& spec) {
    g_injectedFrames.clear();
    if (spec.empty()) return;
    std::stringstream ss(spec);
    std::string item;
    while (std::getline(ss, item, ',')) {
        const auto colon = item.find(':');
        if (colon == std::string::npos) continue;
        const int frame = std::atoi(item.substr(0, colon).c_str());
        std::string btns = item.substr(colon + 1);
        std::transform(btns.begin(), btns.end(), btns.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        uint32 mask = 0;
        std::stringstream bs(btns);
        std::string tok;
        while (std::getline(bs, tok, '+')) {
            if (tok == "up")     mask |= CController::DIGITAL_LUP;
            else if (tok == "down")   mask |= CController::DIGITAL_LDOWN;
            else if (tok == "left")   mask |= CController::DIGITAL_LLEFT;
            else if (tok == "right")  mask |= CController::DIGITAL_LRIGHT;
            else if (tok == "ok" || tok == "jump" || tok == "a") mask |= CController::DIGITAL_RDOWN;
            else if (tok == "attack" || tok == "light" || tok == "x") mask |= CController::DIGITAL_RLEFT;
            else if (tok == "heavy" || tok == "y") mask |= CController::DIGITAL_RUP;
            else if (tok == "shuriken" || tok == "b") mask |= CController::DIGITAL_RRIGHT;
            else if (tok == "dash")   mask |= CController::DIGITAL_R1;
            else if (tok == "guard")  mask |= CController::DIGITAL_L1;
            else if (tok == "start")  mask |= CController::DIGITAL_START;
            else if (tok == "select") mask |= CController::DIGITAL_SELECT;
        }
        g_injectedFrames[frame] |= mask;
    }
}
}

void COnxFramework::SetLaunchOptions(const opennexus::OnxLaunchOptions& opts) {
    g_launchOpts = opts;
    ParseInjectInput(opts.injectInput);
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
    m_pSoundDevice = new COnxSoundDevice(g_launchOpts.headless, g_launchOpts.rootDir);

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
        auto it = g_injectedFrames.find(m_frameCount);
        COnxPhysicalController::SetInjectedDigital(it != g_injectedFrames.end() ? it->second : 0u);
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
