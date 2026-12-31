#include "Render/GraphicsOptions.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <sstream>

namespace opennexus {

const char* GraphicsPresetName(GraphicsPreset p) {
    switch (p) {
    case GraphicsPreset::Classic2004:             return "Classic2004";
    case GraphicsPreset::VanillaPlusCrisp:        return "VanillaPlusCrisp";
    case GraphicsPreset::ModernRemasteredGTX1060: return "ModernRemasteredGTX1060";
    case GraphicsPreset::Ultra:                   return "Ultra";
    case GraphicsPreset::MobileBatterySaver:      return "MobileBatterySaver";
    }
    return "ModernRemasteredGTX1060";
}

const char* GraphicsApiName(GraphicsApiPreference api) {
    switch (api) {
    case GraphicsApiPreference::Auto:   return "Auto";
    case GraphicsApiPreference::Vulkan: return "Vulkan";
    case GraphicsApiPreference::OpenGL: return "OpenGL";
    }
    return "Auto";
}

const char* UiAlignmentName(UiAlignment align) {
    return (align == UiAlignment::WidescreenEdge) ? "WidescreenEdge" : "Center4x3Safe";
}

const char* CutsceneAspectName(CutsceneAspect asp) {
    switch (asp) {
    case CutsceneAspect::Original4x3:   return "Original4x3";
    case CutsceneAspect::FitWidescreen: return "FitWidescreen";
    case CutsceneAspect::Stretch:       return "Stretch";
    }
    return "FitWidescreen";
}

void GraphicsOptions::ApplyPreset(GraphicsPreset p) {
    preset = p;
    auto& a = advanced;
    switch (p) {
    case GraphicsPreset::Classic2004:
        a.resolutionScalePercent = 100;
        a.aaMode = AntiAliasingMode::None;
        a.alphaToCoverage = false;
        a.anisotropicFiltering = 1;
        a.texFilter = TexFilterMode::Bilinear;
        a.uncappedFpsInterpolation = false;
        a.outlineThickness = 1.0f;
        a.toonBands = 2;
        a.toonSharpness = 1.0f;
        a.crispOutlines = false;
        a.softPcfShadows = false;
        a.classicCircleShadows = true;
        a.dynamicPointLights = false;
        a.fresnelRimLighting = false;
        a.hemisphereBounceLighting = false;
        a.volumetricGodRays = false;
        a.atmosphericHeightFog = false;
        a.ssao = false;
        a.bloom = false;
        a.depthOfField = false;
        a.motionBlur = false;
        a.toneMap = ToneMapMode::Neutral;
        a.softDepthParticles = false;
        a.emissiveGlow = false;
        a.waterReflections = false;
        break;

    case GraphicsPreset::VanillaPlusCrisp:
        a.resolutionScalePercent = 100;
        a.aaMode = AntiAliasingMode::MSAA2x;
        a.alphaToCoverage = true;
        a.anisotropicFiltering = 8;
        a.texFilter = TexFilterMode::Trilinear;
        a.uncappedFpsInterpolation = true;
        a.outlineThickness = 1.0f;
        a.toonBands = 2;
        a.toonSharpness = 0.9f;
        a.crispOutlines = true;
        a.softPcfShadows = false;
        a.classicCircleShadows = true;
        a.dynamicPointLights = false;
        a.fresnelRimLighting = false;
        a.hemisphereBounceLighting = false;
        a.volumetricGodRays = false;
        a.atmosphericHeightFog = false;
        a.ssao = false;
        a.bloom = false;
        a.depthOfField = false;
        a.motionBlur = false;
        a.toneMap = ToneMapMode::Neutral;
        a.softDepthParticles = true;
        a.emissiveGlow = false;
        a.waterReflections = false;
        break;

    case GraphicsPreset::ModernRemasteredGTX1060:
        a.resolutionScalePercent = 100;
        a.aaMode = AntiAliasingMode::MSAA2x;
        a.alphaToCoverage = true;
        a.anisotropicFiltering = 8;
        a.texFilter = TexFilterMode::Trilinear;
        a.uncappedFpsInterpolation = true;
        a.outlineThickness = 1.0f;
        a.toonBands = 3;
        a.toonSharpness = 0.75f;
        a.crispOutlines = true;
        a.softPcfShadows = true;
        a.classicCircleShadows = false;
        a.dynamicPointLights = true;
        a.fresnelRimLighting = true;
        a.hemisphereBounceLighting = true;
        a.volumetricGodRays = false;
        a.atmosphericHeightFog = true;
        a.ssao = true;
        a.bloom = true;
        a.depthOfField = false;
        a.motionBlur = false;
        a.toneMap = ToneMapMode::ACES;
        a.softDepthParticles = true;
        a.emissiveGlow = true;
        a.waterReflections = true;
        break;

    case GraphicsPreset::Ultra:
        a.resolutionScalePercent = 150;
        a.aaMode = AntiAliasingMode::MSAA4x;
        a.alphaToCoverage = true;
        a.anisotropicFiltering = 16;
        a.texFilter = TexFilterMode::Trilinear;
        a.uncappedFpsInterpolation = true;
        a.outlineThickness = 1.1f;
        a.toonBands = 4;
        a.toonSharpness = 0.7f;
        a.crispOutlines = true;
        a.softPcfShadows = true;
        a.classicCircleShadows = false;
        a.dynamicPointLights = true;
        a.fresnelRimLighting = true;
        a.hemisphereBounceLighting = true;
        a.volumetricGodRays = true;
        a.atmosphericHeightFog = true;
        a.ssao = true;
        a.bloom = true;
        a.depthOfField = true;
        a.motionBlur = false;
        a.toneMap = ToneMapMode::ACES;
        a.softDepthParticles = true;
        a.emissiveGlow = true;
        a.waterReflections = true;
        break;

    case GraphicsPreset::MobileBatterySaver:
        a.resolutionScalePercent = 75;
        a.aaMode = AntiAliasingMode::None;
        a.alphaToCoverage = false;
        a.anisotropicFiltering = 2;
        a.texFilter = TexFilterMode::Bilinear;
        a.uncappedFpsInterpolation = false;
        a.outlineThickness = 1.0f;
        a.toonBands = 2;
        a.toonSharpness = 0.9f;
        a.crispOutlines = false;
        a.softPcfShadows = false;
        a.classicCircleShadows = true;
        a.dynamicPointLights = false;
        a.fresnelRimLighting = true;
        a.hemisphereBounceLighting = true;
        a.volumetricGodRays = false;
        a.atmosphericHeightFog = false;
        a.ssao = false;
        a.bloom = false;
        a.depthOfField = false;
        a.motionBlur = false;
        a.toneMap = ToneMapMode::Neutral;
        a.softDepthParticles = false;
        a.emissiveGlow = false;
        a.waterReflections = false;
        break;
    }
}

std::string GraphicsOptions::ToJsonString(int indent) const {
    const auto& a = advanced;
    nlohmann::ordered_json j = {
        {"schema_version", schemaVersion},
        {"preset", GraphicsPresetName(preset)},
        {"graphics_api", GraphicsApiName(api)},
        {"width", width},
        {"height", height},
        {"borderless", borderless},
        {"vsync", vsync},
        {"fps_limit", fpsLimit},
        {"brightness", brightness},
        {"ui_alignment", UiAlignmentName(uiAlignment)},
        {"cutscene_aspect", CutsceneAspectName(cutsceneAspect)},
        {"advanced", {
            {"resolution_scale_percent", a.resolutionScalePercent},
            {"aa_mode", static_cast<int>(a.aaMode)},
            {"alpha_to_coverage", a.alphaToCoverage},
            {"anisotropic_filtering", a.anisotropicFiltering},
            {"tex_filter", static_cast<int>(a.texFilter)},
            {"uncapped_fps_interpolation", a.uncappedFpsInterpolation},
            {"outline_thickness", a.outlineThickness},
            {"outline_color_rgb", {a.outlineColorRgb[0], a.outlineColorRgb[1], a.outlineColorRgb[2]}},
            {"toon_bands", a.toonBands},
            {"toon_sharpness", a.toonSharpness},
            {"crisp_outlines", a.crispOutlines},
            {"allow_custom_mod_shaders", a.allowCustomModShaders},
            {"soft_pcf_shadows", a.softPcfShadows},
            {"classic_circle_shadows", a.classicCircleShadows},
            {"dynamic_point_lights", a.dynamicPointLights},
            {"fresnel_rim_lighting", a.fresnelRimLighting},
            {"hemisphere_bounce_lighting", a.hemisphereBounceLighting},
            {"volumetric_god_rays", a.volumetricGodRays},
            {"atmospheric_height_fog", a.atmosphericHeightFog},
            {"ssao", a.ssao},
            {"bloom", a.bloom},
            {"depth_of_field", a.depthOfField},
            {"motion_blur", a.motionBlur},
            {"tone_map", static_cast<int>(a.toneMap)},
            {"soft_depth_particles", a.softDepthParticles},
            {"emissive_glow", a.emissiveGlow},
            {"water_reflections", a.waterReflections},
            {"fov_degrees", a.fovDegrees},
            {"camera_distance_scale", a.cameraDistanceScale},
            {"mouse_camera_control", a.mouseCameraControl},
            {"camera_shake", a.cameraShake}
        }}
    };
    return j.dump(indent) + "\n";
}

bool GraphicsOptions::FromJsonString(const std::string& jsonText, GraphicsOptions& out, std::string& outError) {
    out = GraphicsOptions{};
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(jsonText);
    } catch (const std::exception& e) {
        outError = std::string("Invalid graphics JSON: ") + e.what();
        return false;
    }

    const std::string p = j.value("preset", "ModernRemasteredGTX1060");
    if (p == "Classic2004") out.preset = GraphicsPreset::Classic2004;
    else if (p == "VanillaPlusCrisp") out.preset = GraphicsPreset::VanillaPlusCrisp;
    else if (p == "Ultra") out.preset = GraphicsPreset::Ultra;
    else if (p == "MobileBatterySaver") out.preset = GraphicsPreset::MobileBatterySaver;
    else out.preset = GraphicsPreset::ModernRemasteredGTX1060;

    const std::string api = j.value("graphics_api", "Auto");
    if (api == "Vulkan") out.api = GraphicsApiPreference::Vulkan;
    else if (api == "OpenGL") out.api = GraphicsApiPreference::OpenGL;
    else out.api = GraphicsApiPreference::Auto;

    out.width = j.value("width", 1280);
    out.height = j.value("height", 720);
    out.borderless = j.value("borderless", false);
    out.vsync = j.value("vsync", true);
    out.fpsLimit = j.value("fps_limit", 0);
    out.brightness = j.value("brightness", 1.0f);
    out.uiAlignment = (j.value("ui_alignment", "Center4x3Safe") == "WidescreenEdge")
                          ? UiAlignment::WidescreenEdge : UiAlignment::Center4x3Safe;

    const std::string ca = j.value("cutscene_aspect", "FitWidescreen");
    if (ca == "Original4x3") out.cutsceneAspect = CutsceneAspect::Original4x3;
    else if (ca == "Stretch") out.cutsceneAspect = CutsceneAspect::Stretch;
    else out.cutsceneAspect = CutsceneAspect::FitWidescreen;

    if (j.contains("advanced") && j["advanced"].is_object()) {
        const auto& aj = j["advanced"];
        auto& a = out.advanced;
        a.resolutionScalePercent = aj.value("resolution_scale_percent", a.resolutionScalePercent);
        a.aaMode = static_cast<AntiAliasingMode>(aj.value("aa_mode", static_cast<int>(a.aaMode)));
        a.alphaToCoverage = aj.value("alpha_to_coverage", a.alphaToCoverage);
        a.anisotropicFiltering = aj.value("anisotropic_filtering", a.anisotropicFiltering);
        a.texFilter = static_cast<TexFilterMode>(aj.value("tex_filter", static_cast<int>(a.texFilter)));
        a.uncappedFpsInterpolation = aj.value("uncapped_fps_interpolation", a.uncappedFpsInterpolation);
        a.outlineThickness = aj.value("outline_thickness", a.outlineThickness);
        if (aj.contains("outline_color_rgb") && aj["outline_color_rgb"].is_array() && aj["outline_color_rgb"].size() == 3) {
            a.outlineColorRgb[0] = aj["outline_color_rgb"][0].get<float>();
            a.outlineColorRgb[1] = aj["outline_color_rgb"][1].get<float>();
            a.outlineColorRgb[2] = aj["outline_color_rgb"][2].get<float>();
        }
        a.toonBands = aj.value("toon_bands", a.toonBands);
        a.toonSharpness = aj.value("toon_sharpness", a.toonSharpness);
        a.crispOutlines = aj.value("crisp_outlines", a.crispOutlines);
        a.allowCustomModShaders = aj.value("allow_custom_mod_shaders", a.allowCustomModShaders);
        a.softPcfShadows = aj.value("soft_pcf_shadows", a.softPcfShadows);
        a.classicCircleShadows = aj.value("classic_circle_shadows", a.classicCircleShadows);
        a.dynamicPointLights = aj.value("dynamic_point_lights", a.dynamicPointLights);
        a.fresnelRimLighting = aj.value("fresnel_rim_lighting", a.fresnelRimLighting);
        a.hemisphereBounceLighting = aj.value("hemisphere_bounce_lighting", a.hemisphereBounceLighting);
        a.volumetricGodRays = aj.value("volumetric_god_rays", a.volumetricGodRays);
        a.atmosphericHeightFog = aj.value("atmospheric_height_fog", a.atmosphericHeightFog);
        a.ssao = aj.value("ssao", a.ssao);
        a.bloom = aj.value("bloom", a.bloom);
        a.depthOfField = aj.value("depth_of_field", a.depthOfField);
        a.motionBlur = aj.value("motion_blur", a.motionBlur);
        a.toneMap = static_cast<ToneMapMode>(aj.value("tone_map", static_cast<int>(a.toneMap)));
        a.softDepthParticles = aj.value("soft_depth_particles", a.softDepthParticles);
        a.emissiveGlow = aj.value("emissive_glow", a.emissiveGlow);
        a.waterReflections = aj.value("water_reflections", a.waterReflections);
        a.fovDegrees = aj.value("fov_degrees", a.fovDegrees);
        a.cameraDistanceScale = aj.value("camera_distance_scale", a.cameraDistanceScale);
        a.mouseCameraControl = aj.value("mouse_camera_control", a.mouseCameraControl);
        a.cameraShake = aj.value("camera_shake", a.cameraShake);
    }
    return true;
}

bool GraphicsOptions::LoadFromFile(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    GraphicsOptions parsed;
    std::string err;
    if (!FromJsonString(oss.str(), parsed, err)) return false;
    *this = parsed;
    return true;
}

bool GraphicsOptions::SaveToFile(const std::filesystem::path& path) const {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << ToJsonString(2);
    return ofs.good();
}

} // namespace opennexus
