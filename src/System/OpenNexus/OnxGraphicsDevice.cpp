#include "OnxGraphicsDevice.hpp"
#include "Assets/RwTextureToPng.hpp"
#include "Compat/RwCompat/rwcore.h"
#include "Render/GlRenderBackend.hpp"
#include "Render/GraphicsOptions.hpp"

#include <SDL3/SDL.h>

#include <cstring>
#include <iostream>
#include <vector>

COnxGraphicsDevice::COnxGraphicsDevice(const opennexus::OnxLaunchOptions& opts)
    : m_opts(opts) {}

COnxGraphicsDevice::~COnxGraphicsDevice(void) {
    Terminate();
}

bool COnxGraphicsDevice::Initialize(void) {
    if (!m_opts.headless) {
        m_window = SDL_CreateWindow(
            "OpenNexus — TMNT2 (64-bit)",
            m_opts.width,
            m_opts.height,
            SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
        if (!m_window) {
            std::cerr << "[OpenNexus] SDL_CreateWindow failed: " << SDL_GetError() << "\n";
            return false;
        }
    }

    opennexus::GraphicsOptions gfxOpts{};
    gfxOpts.width = m_opts.width;
    gfxOpts.height = m_opts.height;
    gfxOpts.vsync = !m_opts.headless;

    m_backend = opennexus::CreateGlRenderBackend();
    std::string err;
    if (!m_backend->Initialize(m_window, m_opts.width, m_opts.height, gfxOpts, err)) {
        std::cerr << "[OpenNexus] GL backend init failed: " << err << "\n";
        m_backend.reset();
        return false;
    }
    OnxRwCompat_SetRenderBackend(m_backend.get());
    OnxRwCompat_SetLogoEnabled(false);
    return CGraphicsDevice::Initialize();
}

void COnxGraphicsDevice::Terminate(void) {
    CGraphicsDevice::Terminate();
    OnxRwCompat_SetRenderBackend(nullptr);
    if (m_backend) {
        m_backend->Shutdown();
        m_backend.reset();
    }
    if (m_window) {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }
}

bool COnxGraphicsDevice::Start(void) {
    return CGraphicsDevice::Start();
}

void COnxGraphicsDevice::Stop(void) {
    CGraphicsDevice::Stop();
}

bool COnxGraphicsDevice::RenderBegin(void) {
    if (m_backend) {
        float rgba[4] = {
            m_ClearColor.red / 255.0f,
            m_ClearColor.green / 255.0f,
            m_ClearColor.blue / 255.0f,
            m_ClearColor.alpha / 255.0f
        };
        m_backend->SetViewport(0, 0, m_opts.width, m_opts.height);
        m_backend->ClearBuffers(true, true, rgba);
    }
    return CGraphicsDevice::RenderBegin();
}

void COnxGraphicsDevice::RenderEnd(void) {
    CGraphicsDevice::RenderEnd();
}

void COnxGraphicsDevice::Flip(void) {
    if (m_bFlipEnable && m_backend) {
        m_backend->EndFrame();
    }
}

int32 COnxGraphicsDevice::ScreenWidth(void)  { return m_opts.width; }
int32 COnxGraphicsDevice::ScreenHeight(void) { return m_opts.height; }
int32 COnxGraphicsDevice::ScreenDepth(void)  { return 32; }
void* COnxGraphicsDevice::Configure(void)    { return nullptr; }
int32 COnxGraphicsDevice::Videomode(void)    { return 0; }

bool COnxGraphicsDevice::SaveScreenshot(const std::filesystem::path& path) {
    if (!m_backend) return false;
    std::vector<uint8_t> raw;
    int w = 0, h = 0;
    if (!m_backend->ReadbackFramebufferRGBA(raw, w, h) || w <= 0 || h <= 0) return false;
    std::vector<uint8_t> flipped(raw.size());
    const std::size_t rowBytes = static_cast<std::size_t>(w) * 4u;
    for (int y = 0; y < h; ++y) {
        std::memcpy(
            flipped.data() + static_cast<std::size_t>(y) * rowBytes,
            raw.data() + static_cast<std::size_t>(h - 1 - y) * rowBytes,
            rowBytes);
    }
    std::string err;
    return opennexus::RwTextureToPng::WritePngRgba(path, flipped.data(), w, h, err);
}
