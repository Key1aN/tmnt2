#pragma once

#include <filesystem>
#include <string>

namespace opennexus {

enum class GraphicsPreset {
    Classic2004,
    VanillaPlusCrisp,
    ModernRemasteredGTX1060,
    Ultra,
    MobileBatterySaver
};

enum class GraphicsApiPreference {
    Auto,
    Vulkan,
    OpenGL
};

enum class UiAlignment {
    Center4x3Safe,
    WidescreenEdge
};

enum class CutsceneAspect {
    Original4x3,
    FitWidescreen,
    Stretch
};

enum class AntiAliasingMode {
    None,
    MSAA2x,
    MSAA4x,
    SMAA
};

enum class TexFilterMode {
    Nearest,
    Bilinear,
    Trilinear
};

enum class ToneMapMode {
    Neutral,
    ACES
};

struct AdvancedGraphicsOptions {
    // Image Quality
    int resolutionScalePercent = 100; // 50..200
    AntiAliasingMode aaMode = AntiAliasingMode::MSAA2x;
    bool alphaToCoverage = true;
    int anisotropicFiltering = 8; // 1..16
    TexFilterMode texFilter = TexFilterMode::Trilinear;
    bool uncappedFpsInterpolation = true;

    // Cel-Shading
    float outlineThickness = 1.0f;
    float outlineColorRgb[3]{0.05f, 0.05f, 0.06f};
    int toonBands = 3;
    float toonSharpness = 0.75f;
    bool crispOutlines = true;
    bool allowCustomModShaders = true;

    // GTX 1060-Tier Modern Lighting
    bool softPcfShadows = true;
    bool classicCircleShadows = false;
    bool dynamicPointLights = true;
    bool fresnelRimLighting = true;
    bool hemisphereBounceLighting = true;
    bool volumetricGodRays = false;
    bool atmosphericHeightFog = true;
    bool ssao = true;
    bool bloom = true;
    bool depthOfField = false;
    bool motionBlur = false;

    // Materials, Water & Post-Processing
    ToneMapMode toneMap = ToneMapMode::ACES;
    bool softDepthParticles = true;
    bool emissiveGlow = true;
    bool waterReflections = true;

    // Camera
    float fovDegrees = 60.0f;
    float cameraDistanceScale = 1.0f;
    bool mouseCameraControl = false;
    bool cameraShake = true;
};

struct GraphicsOptions {
    int schemaVersion = 1;
    GraphicsPreset preset = GraphicsPreset::ModernRemasteredGTX1060;
    GraphicsApiPreference api = GraphicsApiPreference::Auto;
    int width = 1280;
    int height = 720;
    bool borderless = false;
    bool vsync = true;
    int fpsLimit = 0; // 0 = uncapped
    float brightness = 1.0f;
    UiAlignment uiAlignment = UiAlignment::Center4x3Safe;
    CutsceneAspect cutsceneAspect = CutsceneAspect::FitWidescreen;
    AdvancedGraphicsOptions advanced{};

    void ApplyPreset(GraphicsPreset p);

    std::string ToJsonString(int indent = 2) const;
    static bool FromJsonString(const std::string& jsonText, GraphicsOptions& out, std::string& outError);
    bool LoadFromFile(const std::filesystem::path& path);
    bool SaveToFile(const std::filesystem::path& path) const;
};

const char* GraphicsPresetName(GraphicsPreset p);
const char* GraphicsApiName(GraphicsApiPreference api);
const char* UiAlignmentName(UiAlignment align);
const char* CutsceneAspectName(CutsceneAspect asp);

} // namespace opennexus
