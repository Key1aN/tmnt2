#include "OnxSoundDevice.hpp"
#include "Assets/AudioBankExtractor.hpp"
#include "Audio/AudioEngine.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <algorithm>
#include <iostream>
#include <vector>

namespace {
opennexus::AudioEngine* g_audioEngine = nullptr;
opennexus::VirtualFileSystem* g_audioVfs = nullptr;
std::filesystem::path g_rootDir;
std::filesystem::path g_cacheAudioDir;
std::vector<std::string> g_sfxPaths;
std::vector<std::string> g_bgmPaths;
std::vector<std::string> g_voicePaths;
float g_savedMasterVol = 1.0f;
bool g_paused = false;

void IndexAudioFolder(const std::filesystem::path& subDir, const std::string& vfsPrefix, std::vector<std::string>& out) {
    out.clear();
    std::error_code ec;
    if (!std::filesystem::exists(subDir, ec)) return;
    for (const auto& entry : std::filesystem::directory_iterator(subDir, ec)) {
        if (!entry.is_regular_file()) continue;
        auto ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (ext == ".wav" || ext == ".ogg") {
            out.push_back(vfsPrefix + "/" + entry.path().filename().string());
        }
    }
    std::sort(out.begin(), out.end());
}
} // namespace

COnxSoundDevice::COnxSoundDevice(bool headless, const std::filesystem::path& rootDir)
    : m_headless(headless), m_rootDir(rootDir) {}

COnxSoundDevice::~COnxSoundDevice(void) { Terminate(); }

bool COnxSoundDevice::Initialize(void) {
    g_rootDir = m_rootDir;
    if (!g_audioEngine) {
        g_audioEngine = new opennexus::AudioEngine();
    }
    bool audioOk = false;
    if (m_headless) {
        audioOk = g_audioEngine->InitializeHeadless(48000);
    } else {
        std::string err;
        audioOk = g_audioEngine->Initialize(48000, &err);
        if (!audioOk) {
            std::cerr << "[OpenNexus Audio] Fallback to headless mixer: " << err << "\n";
            audioOk = g_audioEngine->InitializeHeadless(48000);
        }
    }

    if (!m_rootDir.empty()) {
        g_cacheAudioDir = m_rootDir / "cache" / "audio";
        const auto banksDir = m_rootDir / "base" / "audio_banks";
        std::error_code ec;
        const bool needExtract = !std::filesystem::exists(g_cacheAudioDir / "sfx", ec) ||
                                 !std::filesystem::exists(g_cacheAudioDir / "bgm", ec);
        if (needExtract && std::filesystem::exists(banksDir, ec)) {
            std::cout << "[OpenNexus Audio] Extracting retail audio banks to " << g_cacheAudioDir.string() << "...\n";
            auto summary = opennexus::AudioBankExtractor::ExtractAllRetailUsaAudio(banksDir, g_cacheAudioDir, /*encodeStreamOgg=*/false);
            if (!summary.ok) {
                std::cerr << "[OpenNexus Audio] Extraction warning: " << summary.error << "\n";
            } else {
                std::cout << "[OpenNexus Audio] Ready: sfx=" << summary.sfxWavesExtracted
                          << " bgm=" << summary.bgmTracksExtracted
                          << " voice=" << summary.voiceClipsExtracted << "\n";
            }
        }
        if (std::filesystem::exists(g_cacheAudioDir, ec)) {
            delete g_audioVfs;
            g_audioVfs = new opennexus::VirtualFileSystem();
            std::string vfsErr;
            g_audioVfs->MountLooseFolder("audio", g_cacheAudioDir, vfsErr);
            IndexAudioFolder(g_cacheAudioDir / "sfx", "sfx", g_sfxPaths);
            IndexAudioFolder(g_cacheAudioDir / "bgm", "bgm", g_bgmPaths);
            IndexAudioFolder(g_cacheAudioDir / "voice", "voice", g_voicePaths);
        }
    }
    return audioOk;
}

void COnxSoundDevice::Terminate(void) {
    g_sfxPaths.clear();
    g_bgmPaths.clear();
    g_voicePaths.clear();
    delete g_audioVfs;
    g_audioVfs = nullptr;
    if (g_audioEngine) {
        g_audioEngine->Shutdown();
        delete g_audioEngine;
        g_audioEngine = nullptr;
    }
}

bool COnxSoundDevice::StartupFramework(void) { return true; }
void COnxSoundDevice::ShutdownFramework(void) {}

opennexus::AudioEngine* COnxSoundDevice::Engine(void) { return g_audioEngine; }
opennexus::VirtualFileSystem* COnxSoundDevice::AudioVfs(void) { return g_audioVfs; }
const std::filesystem::path& COnxSoundDevice::CacheAudioDir(void) { return g_cacheAudioDir; }
const std::filesystem::path& COnxSoundDevice::RootDir(void) { return g_rootDir; }

bool COnxSoundDevice::PlaySfxIndex(int32 idx, float gain) {
    if (!g_audioEngine || !g_audioVfs || g_sfxPaths.empty()) return false;
    const std::size_t i = static_cast<std::size_t>(std::max(0, idx)) % g_sfxPaths.size();
    std::string err;
    return g_audioEngine->PlayOneShotFromVfs(*g_audioVfs, g_sfxPaths[i], opennexus::AudioBus::Sfx, gain, err);
}

bool COnxSoundDevice::PlayBgmIndex(int32 idx) {
    if (!g_audioEngine || !g_audioVfs || g_bgmPaths.empty()) return false;
    const std::size_t i = static_cast<std::size_t>(std::max(0, idx)) % g_bgmPaths.size();
    std::string err;
    return g_audioEngine->PlayBgmFromVfs(*g_audioVfs, g_bgmPaths[i], err);
}

bool COnxSoundDevice::PlayVoiceIndex(int32 idx, float gain) {
    if (!g_audioEngine || !g_audioVfs || g_voicePaths.empty()) return false;
    const std::size_t i = static_cast<std::size_t>(std::max(0, idx)) % g_voicePaths.size();
    std::string err;
    return g_audioEngine->PlayOneShotFromVfs(*g_audioVfs, g_voicePaths[i], opennexus::AudioBus::Voice, gain, err);
}

void COnxSoundDevice::StopBgm(void) {
    if (g_audioEngine) g_audioEngine->StopBgm();
}

void COnxSoundDevice::PauseAll(bool paused) {
    if (!g_audioEngine) return;
    if (paused && !g_paused) {
        g_savedMasterVol = g_audioEngine->GetMasterVolume();
        g_audioEngine->SetMasterVolume(0.0f);
        g_paused = true;
    } else if (!paused && g_paused) {
        g_audioEngine->SetMasterVolume(g_savedMasterVol);
        g_paused = false;
    }
}
