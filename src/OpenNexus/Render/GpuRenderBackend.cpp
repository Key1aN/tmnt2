#include "Render/GpuRenderBackend.hpp"

#include <SDL3/SDL.h>

#include <unordered_map>

namespace opennexus {

namespace {

// Vulkan / D3D12 backend powered by SDL3's cross-platform SDL_GPU API.
class GpuRenderBackend final : public IRenderBackend {
public:
    bool Initialize(
        SDL_Window* window,
        int width,
        int height,
        const GraphicsOptions& opts,
        std::string& outError) override {
        m_opts = opts;
        m_width = width > 0 ? width : 640;
        m_height = height > 0 ? height : 480;

        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            outError = std::string("SDL_InitSubSystem(VIDEO) failed: ") + SDL_GetError();
            return false;
        }

        m_device = SDL_CreateGPUDevice(
            SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL,
            false,
            nullptr);
        if (!m_device) {
            outError = std::string("SDL_CreateGPUDevice failed: ") + SDL_GetError();
            return false;
        }

        m_window = window;
        if (m_window) {
            if (!SDL_ClaimWindowForGPUDevice(m_device, m_window)) {
                outError = std::string("SDL_ClaimWindowForGPUDevice failed: ") + SDL_GetError();
                SDL_DestroyGPUDevice(m_device);
                m_device = nullptr;
                return false;
            }
            m_claimed = true;
        }

        const char* drv = SDL_GetGPUDeviceDriver(m_device);
        m_deviceName = std::string("SDL_GPU (") + (drv ? drv : "unknown") + ")";
        m_initialized = true;
        return true;
    }

    void Shutdown() override {
        if (m_device) {
            if (m_claimed && m_window) {
                SDL_ReleaseWindowFromGPUDevice(m_device, m_window);
                m_claimed = false;
            }
            SDL_DestroyGPUDevice(m_device);
            m_device = nullptr;
        }
        m_textures.clear();
        m_meshes.clear();
        m_initialized = false;
    }

    void Resize(int width, int height) override {
        m_width = width > 0 ? width : 1;
        m_height = height > 0 ? height : 1;
    }

    void ApplyOptions(const GraphicsOptions& opts) override { m_opts = opts; }

    TextureHandle CreateTexture(const TextureDesc&) override {
        const TextureHandle h = m_nextHandle++;
        m_textures[h] = true;
        return h;
    }

    void DestroyTexture(TextureHandle h) override { m_textures.erase(h); }

    MeshHandle CreateMesh(const MeshDesc& desc) override {
        const MeshHandle h = m_nextHandle++;
        m_meshes[h] = static_cast<uint32_t>(desc.indices.size() / 3);
        return h;
    }

    void DestroyMesh(MeshHandle h) override { m_meshes.erase(h); }

    void BeginFrame(const CameraState&, const SceneLightState&, const float clearRgba[4]) override {
        m_stats = FrameStats{};
        if (!m_device || !m_claimed || !m_window) return;

        m_cmdBuf = SDL_AcquireGPUCommandBuffer(m_device);
        if (!m_cmdBuf) return;

        SDL_GPUTexture* swapchainTex = nullptr;
        Uint32 w = 0, h = 0;
        if (SDL_AcquireGPUSwapchainTexture(m_cmdBuf, m_window, &swapchainTex, &w, &h) && swapchainTex) {
            SDL_GPUColorTargetInfo colorTarget{};
            colorTarget.texture = swapchainTex;
            colorTarget.clear_color = {clearRgba[0], clearRgba[1], clearRgba[2], clearRgba[3]};
            colorTarget.load_op = SDL_GPU_LOADOP_CLEAR;
            colorTarget.store_op = SDL_GPU_STOREOP_STORE;
            m_renderPass = SDL_BeginGPURenderPass(m_cmdBuf, &colorTarget, 1, nullptr);
        }
    }

    void DrawMesh(const DrawMeshCmd& cmd) override {
        ++m_stats.drawCalls3D;
        if (auto it = m_meshes.find(cmd.mesh); it != m_meshes.end()) m_stats.triangles += it->second;
    }

    void DrawQuad2D(const DrawQuad2DCmd&) override {
        ++m_stats.drawCalls2D;
        m_stats.triangles += 2;
    }

    void EndFrame() override {
        if (m_renderPass) {
            SDL_EndGPURenderPass(m_renderPass);
            m_renderPass = nullptr;
        }
        if (m_cmdBuf) {
            SDL_SubmitGPUCommandBuffer(m_cmdBuf);
            m_cmdBuf = nullptr;
        }
    }

    bool ReadbackFramebufferRGBA(std::vector<uint8_t>&, int&, int&) override {
        return false; // Swapchain readback wired with full Phase 3 scene pipelines
    }

    BackendKind Kind() const override { return BackendKind::Vulkan; }
    std::string DeviceName() const override { return m_deviceName; }
    FrameStats LastStats() const override { return m_stats; }

private:
    SDL_GPUDevice* m_device = nullptr;
    SDL_Window* m_window = nullptr;
    SDL_GPUCommandBuffer* m_cmdBuf = nullptr;
    SDL_GPURenderPass* m_renderPass = nullptr;
    bool m_claimed = false;
    bool m_initialized = false;
    int m_width = 640;
    int m_height = 480;
    GraphicsOptions m_opts{};
    std::string m_deviceName = "SDL_GPU";
    TextureHandle m_nextHandle = 1;
    std::unordered_map<TextureHandle, bool> m_textures;
    std::unordered_map<MeshHandle, uint32_t> m_meshes;
    FrameStats m_stats{};
};

} // namespace

std::unique_ptr<IRenderBackend> CreateGpuRenderBackend() {
    return std::make_unique<GpuRenderBackend>();
}

} // namespace opennexus
