#pragma once

#include "Render/GraphicsOptions.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace opennexus {

enum class UiAnchor {
    Center,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight
};

struct UiKeyframe {
    float timeSec = 0.0f;
    float x = 0.0f;
    float y = 0.0f;
    float alpha = 1.0f;
};

struct UiLabel {
    std::string name;
    uint32_t entityType = 0;
    int32_t internalData = 0;
};

struct UiElement {
    std::string id;
    std::string textureName;
    UiAnchor anchor = UiAnchor::Center;
    float x = 0.0f;
    float y = 0.0f;
    float w = 100.0f;
    float h = 40.0f;
    uint8_t rgba[4]{255, 255, 255, 255};
    std::vector<UiKeyframe> keyframes;
};

struct UiRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    float alpha = 1.0f;
};

struct UiTimeline {
    int schemaVersion = 2;
    std::string name;
    uint32_t sourceSize = 0;
    float canvasW = 640.0f;
    float canvasH = 448.0f;
    uint32_t maestroVersion = 0;
    std::vector<std::string> extractedLabels;
    std::vector<UiLabel> labels;
    std::vector<std::string> referencedTextures;
    std::vector<UiElement> elements;

    static UiTimeline FromMaestroChunk(const std::string& name, const std::vector<uint8_t>& chunkBytes);
    static UiRect EvaluateElementRect(
        const UiElement& elem,
        float timeSec,
        float screenW,
        float screenH,
        UiAlignment alignment,
        float canvasW = 640.0f,
        float canvasH = 448.0f);

    std::string ToJsonString(int indent = 2) const;
    bool SaveToFile(const std::filesystem::path& path, std::string& outError) const;
};

} // namespace opennexus
