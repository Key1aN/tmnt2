#pragma once

#include "Render/GraphicsOptions.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct SDL_Window;

namespace opennexus {

using TextureHandle = uint32_t;
using MeshHandle = uint32_t;

enum class BackendKind {
    NullHeadless,
    OpenGL,
    Vulkan
};

struct VertexPNUC {
    float pos[3]{0.0f, 0.0f, 0.0f};
    float normal[3]{0.0f, 1.0f, 0.0f};
    float uv[2]{0.0f, 0.0f};
    float color[4]{1.0f, 1.0f, 1.0f, 1.0f};
};

struct MeshDesc {
    std::vector<VertexPNUC> vertices;
    std::vector<uint32_t> indices;
};

struct TextureDesc {
    int width = 1;
    int height = 1;
    std::vector<uint8_t> rgbaPixels;
    bool linearFilter = true;
    bool clampToEdge = false;
};

struct PointLightDesc {
    float pos[3]{0.0f, 0.0f, 0.0f};
    float radius = 8.0f;
    float color[3]{1.0f, 1.0f, 1.0f};
    float intensity = 1.0f;
};

struct SceneLightState {
    float keyDir[3]{0.4f, 0.8f, 0.5f};
    float keyColor[3]{1.0f, 0.96f, 0.9f};
    float skyColor[3]{0.32f, 0.40f, 0.55f};
    float groundColor[3]{0.16f, 0.14f, 0.12f};
    float fogColor[3]{0.18f, 0.22f, 0.28f};
    float fogDensity = 0.015f;
    std::vector<PointLightDesc> pointLights;
};

struct CameraState {
    float viewProj[16]{};
    float eyePos[3]{0.0f, 2.0f, 5.0f};
};

struct DrawMeshCmd {
    MeshHandle mesh = 0;
    TextureHandle texture = 0;
    float modelMatrix[16]{
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };
    float tintRgba[4]{1.0f, 1.0f, 1.0f, 1.0f};
    float emissive = 0.0f;
    bool alphaTest = false;
};

struct DrawQuad2DCmd {
    float x = 0.0f;
    float y = 0.0f;
    float w = 100.0f;
    float h = 100.0f;
    float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
    float colorRgba[4]{1.0f, 1.0f, 1.0f, 1.0f};
    TextureHandle texture = 0;
};

struct FrameStats {
    uint32_t drawCalls3D = 0;
    uint32_t drawCalls2D = 0;
    uint32_t triangles = 0;
};

class IRenderBackend {
public:
    virtual ~IRenderBackend() = default;

    virtual bool Initialize(
        SDL_Window* window,
        int width,
        int height,
        const GraphicsOptions& opts,
        std::string& outError) = 0;

    virtual void Shutdown() = 0;
    virtual void Resize(int width, int height) = 0;
    virtual void ApplyOptions(const GraphicsOptions& opts) = 0;

    virtual TextureHandle CreateTexture(const TextureDesc& desc) = 0;
    virtual void DestroyTexture(TextureHandle handle) = 0;

    virtual MeshHandle CreateMesh(const MeshDesc& desc) = 0;
    virtual void DestroyMesh(MeshHandle handle) = 0;

    virtual void BeginFrame(
        const CameraState& camera,
        const SceneLightState& lights,
        const float clearRgba[4]) = 0;
    virtual void DrawMesh(const DrawMeshCmd& cmd) = 0;
    virtual void DrawQuad2D(const DrawQuad2DCmd& cmd) = 0;
    virtual void EndFrame() = 0;

    virtual bool ReadbackFramebufferRGBA(std::vector<uint8_t>& outRgba, int& outW, int& outH) = 0;

    virtual BackendKind Kind() const = 0;
    virtual std::string DeviceName() const = 0;
    virtual FrameStats LastStats() const = 0;
};

std::unique_ptr<IRenderBackend> CreateNullRenderBackend();
std::unique_ptr<IRenderBackend> CreateGlRenderBackend();
std::unique_ptr<IRenderBackend> CreateGpuRenderBackend();

std::unique_ptr<IRenderBackend> CreateRenderBackend(
    GraphicsApiPreference pref,
    bool allowHeadlessFallback = true);

} // namespace opennexus
