#include "OnxSoundDevice.hpp"
#include "Audio/AudioEngine.hpp"

namespace {
opennexus::AudioEngine* g_audioEngine = nullptr;
}

COnxSoundDevice::COnxSoundDevice(bool headless) : m_headless(headless) {}
COnxSoundDevice::~COnxSoundDevice(void) { Terminate(); }

bool COnxSoundDevice::Initialize(void) {
    if (!g_audioEngine) {
        g_audioEngine = new opennexus::AudioEngine();
    }
    if (m_headless) {
        return g_audioEngine->InitializeHeadless(48000);
    }
    std::string err;
    if (!g_audioEngine->Initialize(48000, &err)) {
        return g_audioEngine->InitializeHeadless(48000);
    }
    return true;
}

void COnxSoundDevice::Terminate(void) {
    if (g_audioEngine) {
        g_audioEngine->Shutdown();
        delete g_audioEngine;
        g_audioEngine = nullptr;
    }
}

bool COnxSoundDevice::StartupFramework(void) { return true; }
void COnxSoundDevice::ShutdownFramework(void) {}

opennexus::AudioEngine* COnxSoundDevice::Engine(void) { return g_audioEngine; }
