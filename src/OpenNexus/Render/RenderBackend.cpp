#include "Render/RenderBackend.hpp"

#include "Render/GlRenderBackend.hpp"
#include "Render/GpuRenderBackend.hpp"

#include <unordered_map>

namespace opennexus {

namespace {

class NullRenderBackend final : public IRenderBackend {
public:
    bool Initialize(SDL_Window*, int width, int height, const GraphicsOptions& opts, std::string&) override {
        m_w = width;
        m_h = height;
        m_opts = opts;
        m_initialized = true;
        return true;
    }

    void Shutdown() override {
        m_textures.clear();
        m_meshes.clear();
        m_initialized = false;
    }

    void Resize(int width, int height) override {
        m_w = width;
        m_h = height;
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

    void BeginFrame(const CameraState&, const SceneLightState&, const float[4]) override {
        m_stats = FrameStats{};
    }

    void DrawMesh(const DrawMeshCmd& cmd) override {
        ++m_stats.drawCalls3D;
        if (auto it = m_meshes.find(cmd.mesh); it != m_meshes.end()) {
            m_stats.triangles += it->second;
        }
    }

    void DrawQuad2D(const DrawQuad2DCmd&) override {
        ++m_stats.drawCalls2D;
        m_stats.triangles += 2;
    }

    void EndFrame() override {}

    bool ReadbackFramebufferRGBA(std::vector<uint8_t>& outRgba, int& outW, int& outH) override {
        outW = m_w;
        outH = m_h;
        outRgba.assign(static_cast<std::size_t>(m_w * m_h * 4), 255);
        return true;
    }

    BackendKind Kind() const override { return BackendKind::NullHeadless; }
    std::string DeviceName() const override { return "NullHeadless"; }
    FrameStats LastStats() const override { return m_stats; }

private:
    bool m_initialized = false;
    int m_w = 0;
    int m_h = 0;
    GraphicsOptions m_opts{};
    TextureHandle m_nextHandle = 1;
    std::unordered_map<TextureHandle, bool> m_textures;
    std::unordered_map<MeshHandle, uint32_t> m_meshes;
    FrameStats m_stats{};
};

} // namespace

std::unique_ptr<IRenderBackend> CreateNullRenderBackend() {
    return std::make_unique<NullRenderBackend>();
}

std::unique_ptr<IRenderBackend> CreateRenderBackend(
    GraphicsApiPreference pref,
    bool allowHeadlessFallback) {
    if (pref == GraphicsApiPreference::Vulkan) {
        return CreateGpuRenderBackend();
    }
    if (pref == GraphicsApiPreference::OpenGL) {
        return CreateGlRenderBackend();
    }
    // Auto: prefer SDL_GPU (Vulkan/D3D12) if available, else OpenGL 3.3 / GLES 3.0.
    if (allowHeadlessFallback) {
        return CreateGlRenderBackend();
    }
    return CreateGpuRenderBackend();
}

} // namespace opennexus
