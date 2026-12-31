#include "Audio/AudioEngine.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>

namespace opennexus {

namespace {

void SDLCALL SdlAudioCallback(void* userdata, SDL_AudioStream* stream, int additionalAmount, int) {
    if (additionalAmount <= 0) return;
    auto* engine = static_cast<AudioEngine*>(userdata);
    const std::size_t frames = static_cast<std::size_t>(additionalAmount) / (2 * sizeof(float));
    if (frames == 0) return;

    std::vector<float> buf(frames * 2, 0.0f);
    engine->RenderFrames(buf.data(), frames);
    SDL_PutAudioStreamData(stream, buf.data(), static_cast<int>(frames * 2 * sizeof(float)));
}

} // namespace

AudioEngine::AudioEngine() = default;

AudioEngine::~AudioEngine() {
    Shutdown();
}

bool AudioEngine::Initialize(uint32_t sampleRate, std::string* outError) {
    Shutdown();
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        if (outError) *outError = std::string("SDL_InitSubSystem(AUDIO) failed: ") + SDL_GetError();
        return false;
    }

    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = static_cast<int>(sampleRate);

    m_outputSampleRate = sampleRate;
    m_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, SdlAudioCallback, this);
    if (!m_stream) {
        if (outError) *outError = std::string("SDL_OpenAudioDeviceStream failed: ") + SDL_GetError();
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }

    SDL_ResumeAudioStreamDevice(m_stream);
    m_headless = false;
    m_initialized = true;
    return true;
}

bool AudioEngine::InitializeHeadless(uint32_t sampleRate) {
    Shutdown();
    m_outputSampleRate = sampleRate;
    m_headless = true;
    m_initialized = true;
    return true;
}

void AudioEngine::Shutdown() {
    if (m_stream) {
        SDL_DestroyAudioStream(m_stream);
        m_stream = nullptr;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    m_voices.clear();
    m_initialized = false;
    m_headless = false;
    m_bgmFramesRendered = 0;
    m_bgmLoopCount = 0;
}

void AudioEngine::SetMasterVolume(float vol) {
    m_masterVolume = std::clamp(vol, 0.0f, 1.0f);
}

void AudioEngine::SetBusVolume(AudioBus bus, float vol) {
    vol = std::clamp(vol, 0.0f, 1.0f);
    switch (bus) {
    case AudioBus::Music: m_musicVolume = vol; break;
    case AudioBus::Sfx:   m_sfxVolume = vol; break;
    case AudioBus::Voice: m_voiceVolume = vol; break;
    }
}

float AudioEngine::GetBusVolume(AudioBus bus) const {
    switch (bus) {
    case AudioBus::Music: return m_musicVolume;
    case AudioBus::Sfx:   return m_sfxVolume;
    case AudioBus::Voice: return m_voiceVolume;
    }
    return 1.0f;
}

bool AudioEngine::PlayBgmFromVfs(
    const VirtualFileSystem& vfs,
    const std::string& virtualPath,
    std::string& outError) {
    std::vector<uint8_t> bytes;
    if (!vfs.ReadFile(virtualPath, bytes, outError)) return false;

    DecodedAudio decoded;
    if (!WavOggWriter::LoadAudioFromBytes(virtualPath, bytes, decoded, outError)) return false;
    if (decoded.channels == 0 || decoded.samples.empty()) {
        outError = "Decoded BGM contains no samples: " + virtualPath;
        return false;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    // Replace any existing BGM voice
    m_voices.erase(
        std::remove_if(m_voices.begin(), m_voices.end(), [](const PlayingVoice& v) {
            return v.bus == AudioBus::Music;
        }),
        m_voices.end());

    PlayingVoice v;
    v.audio = std::move(decoded);
    v.bus = AudioBus::Music;
    v.looping = (v.audio.loopLengthSamples > 0);
    m_bgmFramesRendered = 0;
    m_bgmLoopCount = 0;
    m_voices.push_back(std::move(v));
    return true;
}

bool AudioEngine::PlayOneShotFromVfs(
    const VirtualFileSystem& vfs,
    const std::string& virtualPath,
    AudioBus bus,
    float gain,
    std::string& outError) {
    std::vector<uint8_t> bytes;
    if (!vfs.ReadFile(virtualPath, bytes, outError)) return false;

    DecodedAudio decoded;
    if (!WavOggWriter::LoadAudioFromBytes(virtualPath, bytes, decoded, outError)) return false;
    if (decoded.channels == 0 || decoded.samples.empty()) {
        outError = "Decoded audio contains no samples: " + virtualPath;
        return false;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    PlayingVoice v;
    v.audio = std::move(decoded);
    v.bus = bus;
    v.gain = gain;
    v.looping = false;
    m_voices.push_back(std::move(v));
    return true;
}

void AudioEngine::StopBgm() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_voices.erase(
        std::remove_if(m_voices.begin(), m_voices.end(), [](const PlayingVoice& v) {
            return v.bus == AudioBus::Music;
        }),
        m_voices.end());
}

void AudioEngine::StopAll() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_voices.clear();
}

std::size_t AudioEngine::ActiveVoiceCount() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_voices.size();
}

void AudioEngine::RenderFrames(float* outInterleaved, std::size_t frames) {
    std::memset(outInterleaved, 0, frames * 2 * sizeof(float));
    std::lock_guard<std::mutex> lock(m_mutex);

    for (auto& v : m_voices) {
        if (v.finished || v.audio.channels == 0) continue;

        const std::size_t totalFrames = v.audio.samples.size() / v.audio.channels;
        if (totalFrames == 0) {
            v.finished = true;
            continue;
        }

        const double step = static_cast<double>(v.audio.sampleRate) / static_cast<double>(m_outputSampleRate);
        const float busGain = m_masterVolume * GetBusVolume(v.bus) * v.gain;
        const bool hasLoop = v.looping && v.audio.loopLengthSamples > 0;
        const double loopStart = static_cast<double>(v.audio.loopStartSample);
        const double loopEnd = static_cast<double>(v.audio.loopStartSample + v.audio.loopLengthSamples);

        for (std::size_t i = 0; i < frames; ++i) {
            if (hasLoop && v.frameCursor >= loopEnd) {
                v.frameCursor = loopStart + (v.frameCursor - loopEnd);
                if (v.bus == AudioBus::Music) ++m_bgmLoopCount;
            }
            if (v.frameCursor >= static_cast<double>(totalFrames)) {
                v.finished = true;
                break;
            }

            const std::size_t f0 = static_cast<std::size_t>(v.frameCursor);
            const float frac = static_cast<float>(v.frameCursor - static_cast<double>(f0));
            std::size_t f1 = f0 + 1;
            if (hasLoop && f1 >= static_cast<std::size_t>(loopEnd)) {
                f1 = v.audio.loopStartSample;
            } else if (f1 >= totalFrames) {
                f1 = totalFrames - 1;
            }

            auto sampleAt = [&](std::size_t frameIdx, uint16_t ch) -> float {
                uint16_t c = (ch < v.audio.channels) ? ch : 0;
                return static_cast<float>(v.audio.samples[frameIdx * v.audio.channels + c]) / 32768.0f;
            };

            const float l = sampleAt(f0, 0) + (sampleAt(f1, 0) - sampleAt(f0, 0)) * frac;
            const float r = sampleAt(f0, 1) + (sampleAt(f1, 1) - sampleAt(f0, 1)) * frac;

            outInterleaved[i * 2 + 0] += l * busGain;
            outInterleaved[i * 2 + 1] += r * busGain;

            v.frameCursor += step;
            if (v.bus == AudioBus::Music) ++m_bgmFramesRendered;
        }
    }

    m_voices.erase(
        std::remove_if(m_voices.begin(), m_voices.end(), [](const PlayingVoice& v) {
            return v.finished;
        }),
        m_voices.end());
}

} // namespace opennexus
