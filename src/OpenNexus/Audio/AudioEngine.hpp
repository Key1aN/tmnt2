#pragma once

#include "Assets/WavOggWriter.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

struct SDL_AudioStream;

namespace opennexus {

enum class AudioBus {
    Music,
    Sfx,
    Voice
};

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    // Initializes real SDL3 audio output.
    bool Initialize(uint32_t sampleRate = 48000, std::string* outError = nullptr);

    // Initializes headless software mixer (ideal for unit tests and CI).
    bool InitializeHeadless(uint32_t sampleRate = 48000);

    void Shutdown();

    bool IsInitialized() const { return m_initialized; }

    void SetMasterVolume(float vol);
    void SetBusVolume(AudioBus bus, float vol);
    float GetMasterVolume() const { return m_masterVolume; }
    float GetBusVolume(AudioBus bus) const;

    bool PlayBgmFromVfs(const VirtualFileSystem& vfs, const std::string& virtualPath, std::string& outError);
    bool PlayOneShotFromVfs(
        const VirtualFileSystem& vfs,
        const std::string& virtualPath,
        AudioBus bus,
        float gain,
        std::string& outError);

    void StopBgm();
    void StopAll();

    // Renders interleaved stereo float samples into outInterleaved (size = frames * 2).
    void RenderFrames(float* outInterleaved, std::size_t frames);

    uint32_t OutputSampleRate() const { return m_outputSampleRate; }
    std::size_t ActiveVoiceCount() const;
    uint64_t BgmFramesRendered() const { return m_bgmFramesRendered; }
    uint32_t BgmLoopCount() const { return m_bgmLoopCount; }

private:
    struct PlayingVoice {
        DecodedAudio audio;
        AudioBus bus = AudioBus::Sfx;
        double frameCursor = 0.0;
        float gain = 1.0f;
        bool looping = false;
        bool finished = false;
    };

    void PushSdlAudioIfNeeded();

    mutable std::mutex m_mutex;
    bool m_initialized = false;
    bool m_headless = false;
    uint32_t m_outputSampleRate = 48000;
    SDL_AudioStream* m_stream = nullptr;

    float m_masterVolume = 1.0f;
    float m_musicVolume = 1.0f;
    float m_sfxVolume = 1.0f;
    float m_voiceVolume = 1.0f;

    std::vector<PlayingVoice> m_voices;
    uint64_t m_bgmFramesRendered = 0;
    uint32_t m_bgmLoopCount = 0;
};

} // namespace opennexus
