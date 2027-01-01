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

struct Im2DVertex {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

struct Im3DVertex {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

enum class PrimType {
    Triangles,
    TriangleStrip,
    TriangleFan,
    Lines,
    LineStrip
};

struct RenderPipelineState {
    bool depthTest = true;
    bool depthWrite = true;
    bool blend = true;
    bool cullBack = false;
    bool alphaTest = false;
    float alphaRef = 0.0f;
    uint32_t srcBlend = 0x0302; // GL_SRC_ALPHA
    uint32_t dstBlend = 0x0303; // GL_ONE_MINUS_SRC_ALPHA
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
    virtual void UpdateTextureRGBA(TextureHandle handle, int width, int height, const uint8_t* rgbaPixels) {
        (void)handle; (void)width; (void)height; (void)rgbaPixels;
    }
    virtual void DestroyTexture(TextureHandle handle) = 0;

    virtual MeshHandle CreateMesh(const MeshDesc& desc) = 0;
    virtual void UpdateMeshVertices(MeshHandle handle, const std::vector<VertexPNUC>& vertices) {
        (void)handle; (void)vertices;
    }
    virtual void DestroyMesh(MeshHandle handle) = 0;

    virtual void SetPipelineState(const RenderPipelineState& state) {
        (void)state;
    }
    virtual void SetViewport(int x, int y, int width, int height) {
        (void)x; (void)y; (void)width; (void)height;
    }
    virtual void ClearBuffers(bool color, bool depth, const float rgba[4]) {
        (void)color; (void)depth; (void)rgba;
    }
    virtual void SetCameraMatrices(const CameraState& camera) {
        (void)camera;
    }

    virtual void BeginFrame(
        const CameraState& camera,
        const SceneLightState& lights,
        const float clearRgba[4]) = 0;
    virtual void DrawMesh(const DrawMeshCmd& cmd) = 0;
    virtual void DrawQuad2D(const DrawQuad2DCmd& cmd) = 0;
    virtual void DrawIm2D(
        PrimType prim,
        const Im2DVertex* verts,
        uint32_t vertCount,
        const uint16_t* indices,
        uint32_t indexCount,
        TextureHandle texture) {
        (void)prim; (void)verts; (void)vertCount; (void)indices; (void)indexCount; (void)texture;
    }
    virtual void DrawIm3D(
        PrimType prim,
        const Im3DVertex* verts,
        uint32_t vertCount,
        const uint16_t* indices,
        uint32_t indexCount,
        const float modelMatrix[16],
        TextureHandle texture) {
        (void)prim; (void)verts; (void)vertCount; (void)indices; (void)indexCount; (void)modelMatrix; (void)texture;
    }
    virtual void EndFrame() = 0;

    virtual int Width() const { return 640; }
    virtual int Height() const { return 480; }
    virtual TextureHandle DefaultWhiteTexture() const { return 0; }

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
