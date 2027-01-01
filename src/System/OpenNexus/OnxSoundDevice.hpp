#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/SoundDevice.hpp"

#include <filesystem>

namespace opennexus {
class AudioEngine;
class VirtualFileSystem;
}

class COnxSoundDevice : public CSoundDevice {
public:
    explicit COnxSoundDevice(bool headless, const std::filesystem::path& rootDir = {});
    virtual ~COnxSoundDevice(void) override;
    virtual bool Initialize(void) override;
    virtual void Terminate(void) override;
    virtual bool StartupFramework(void) override;
    virtual void ShutdownFramework(void) override;

    static opennexus::AudioEngine* Engine(void);
    static opennexus::VirtualFileSystem* AudioVfs(void);
    static const std::filesystem::path& CacheAudioDir(void);
    static const std::filesystem::path& RootDir(void);
    static bool PlaySfxIndex(int32 idx, float gain = 1.0f);
    static bool PlayBgmIndex(int32 idx);
    static bool PlayVoiceIndex(int32 idx, float gain = 1.0f);
    static void StopBgm(void);
    static void PauseAll(bool paused);

private:
    bool m_headless = false;
    std::filesystem::path m_rootDir;
};
