#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/SoundDevice.hpp"

namespace opennexus { class AudioEngine; }

class COnxSoundDevice : public CSoundDevice {
public:
    explicit COnxSoundDevice(bool headless);
    virtual ~COnxSoundDevice(void) override;
    virtual bool Initialize(void) override;
    virtual void Terminate(void) override;
    virtual bool StartupFramework(void) override;
    virtual void ShutdownFramework(void) override;

    static opennexus::AudioEngine* Engine(void);

private:
    bool m_headless = false;
};
