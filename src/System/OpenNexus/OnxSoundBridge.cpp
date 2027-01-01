#include "System/Common/Typedefs.hpp"
#include "System/Common/Sound/SdDrv.hpp"
#include "System/OpenNexus/OnxSoundDevice.hpp"
#include "Audio/AudioEngine.hpp"

#include <algorithm>

namespace {
int32 g_currentBgmCode = -1;
}

void SdDrvLoad(int32, int32, int32) {}

void SdDrvCodeSet(int32 code, uint32 /*param1*/, uint32 /*param2*/, uint32 /*param3*/) {
    if (!COnxSoundDevice::Engine()) return;
    if (code <= 0) {
        COnxSoundDevice::StopBgm();
        g_currentBgmCode = -1;
        return;
    }
    if (code >= 0x1000 && code < 0x3000) {
        COnxSoundDevice::PlaySfxIndex(code - 0x1000, 0.85f);
    } else if (code >= 0x3000 && code < 0x4000) {
        g_currentBgmCode = code;
        COnxSoundDevice::PlayBgmIndex(code - 0x3000);
    } else if (code >= 0x4000 && code < 0xC000) {
        COnxSoundDevice::PlayVoiceIndex(code - 0x4000, 1.0f);
    }
}

bool SdDrvPlaybackCheck(int32 code) {
    auto* eng = COnxSoundDevice::Engine();
    if (!eng) return false;
    if (code >= 0x3000 && code < 0x4000) return g_currentBgmCode == code;
    return eng->ActiveVoiceCount() > 0;
}

bool SdDrvVoiceBusyCheck(void) {
    auto* eng = COnxSoundDevice::Engine();
    return eng && eng->ActiveVoiceCount() > 0;
}

int32 SdDrvGetLoadInfo(void) { return 0; }
int32 SdDrvVoxCodeCheck(int32) { return 0; }
void SdDrvInitialize(void) {}
void SdDrvTerminate(void) {
    if (auto* eng = COnxSoundDevice::Engine()) eng->StopAll();
    g_currentBgmCode = -1;
}
void SdDrvOptFlagSet(uint32) {}
void SdDrvAutoFadeOut(void) {
    COnxSoundDevice::StopBgm();
    g_currentBgmCode = -1;
}
void SdDrvSetVolume(int32 kind, int32 vol) {
    auto* eng = COnxSoundDevice::Engine();
    if (!eng) return;
    const float v = std::clamp(static_cast<float>(vol) / 100.0f, 0.0f, 1.0f);
    if (kind == 0) eng->SetBusVolume(opennexus::AudioBus::Music, v);
    else if (kind == 1) eng->SetBusVolume(opennexus::AudioBus::Sfx, v);
    else if (kind == 2) eng->SetBusVolume(opennexus::AudioBus::Voice, v);
    else eng->SetMasterVolume(v);
}
void SdDrvSetPan(int32, int32) {}
void SdDrvPause(void) { COnxSoundDevice::PauseAll(true); }
void SdDrvResume(void) { COnxSoundDevice::PauseAll(false); }
void SdDrvPeriodic(void) {}
