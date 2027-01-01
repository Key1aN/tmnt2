#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/GraphicsDevice.hpp"
#include "Runtime/OnxRuntime.hpp"

#include <memory>

struct SDL_Window;
namespace opennexus { class IRenderBackend; }

class COnxGraphicsDevice : public CGraphicsDevice {
public:
    explicit COnxGraphicsDevice(const opennexus::OnxLaunchOptions& opts);
    virtual ~COnxGraphicsDevice(void) override;
    virtual bool Initialize(void) override;
    virtual void Terminate(void) override;
    virtual bool Start(void) override;
    virtual void Stop(void) override;
    virtual bool RenderBegin(void) override;
    virtual void RenderEnd(void) override;
    virtual void Flip(void) override;
    virtual int32 ScreenWidth(void) override;
    virtual int32 ScreenHeight(void) override;
    virtual int32 ScreenDepth(void) override;
    virtual void* Configure(void) override;
    virtual int32 Videomode(void) override;

    opennexus::IRenderBackend* Backend(void) const { return m_backend.get(); }
    SDL_Window* Window(void) const { return m_window; }
    bool SaveScreenshot(const std::filesystem::path& path);

private:
    opennexus::OnxLaunchOptions m_opts;
    SDL_Window* m_window = nullptr;
    std::unique_ptr<opennexus::IRenderBackend> m_backend;
};
