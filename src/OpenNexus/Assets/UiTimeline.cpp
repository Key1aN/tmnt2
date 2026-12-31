#include "Assets/UiTimeline.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>

namespace opennexus {

namespace {

uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

const char* AnchorName(UiAnchor a) {
    switch (a) {
    case UiAnchor::Center:      return "center";
    case UiAnchor::TopLeft:     return "top_left";
    case UiAnchor::TopRight:    return "top_right";
    case UiAnchor::BottomLeft:  return "bottom_left";
    case UiAnchor::BottomRight: return "bottom_right";
    }
    return "center";
}

bool IsPrintableAscii(const std::string& s) {
    if (s.size() < 2) return false;
    for (unsigned char c : s) {
        if (c < 32 || c > 126) return false;
    }
    return true;
}

} // namespace

UiTimeline UiTimeline::FromMaestroChunk(const std::string& name, const std::vector<uint8_t>& chunkBytes) {
    UiTimeline tl;
    tl.name = name;
    tl.sourceSize = static_cast<uint32_t>(chunkBytes.size());

    // Scan embedded RenderWare string chunks (0x0002) for readable Maestro labels
    std::size_t pos = 0;
    while (pos + 12 <= chunkBytes.size() && tl.extractedLabels.size() < 64) {
        const uint32_t id = ReadU32LE(chunkBytes.data() + pos);
        const uint32_t sz = ReadU32LE(chunkBytes.data() + pos + 4);
        if (id == 0x0002u && sz >= 2 && sz <= 128 && pos + 12 + sz <= chunkBytes.size()) {
            const char* s = reinterpret_cast<const char*>(chunkBytes.data() + pos + 12);
            std::string label(s, strnlen(s, sz));
            if (IsPrintableAscii(label)) {
                tl.extractedLabels.push_back(label);
            }
            pos += 12 + sz;
            continue;
        }
        ++pos;
    }

    UiElement root;
    root.id = name + "_root";
    root.anchor = UiAnchor::Center;
    root.x = 0.0f;
    root.y = 0.0f;
    root.w = tl.canvasW;
    root.h = tl.canvasH;
    root.keyframes.push_back(UiKeyframe{0.0f, 0.0f, 0.0f, 1.0f});
    tl.elements.push_back(std::move(root));
    return tl;
}

UiRect UiTimeline::EvaluateElementRect(
    const UiElement& elem,
    float timeSec,
    float screenW,
    float screenH,
    UiAlignment alignment,
    float canvasW,
    float canvasH) {
    float lx = elem.x;
    float ly = elem.y;
    float alpha = 1.0f;

    if (!elem.keyframes.empty()) {
        if (timeSec <= elem.keyframes.front().timeSec) {
            lx = elem.keyframes.front().x;
            ly = elem.keyframes.front().y;
            alpha = elem.keyframes.front().alpha;
        } else if (timeSec >= elem.keyframes.back().timeSec) {
            lx = elem.keyframes.back().x;
            ly = elem.keyframes.back().y;
            alpha = elem.keyframes.back().alpha;
        } else {
            for (std::size_t i = 0; i + 1 < elem.keyframes.size(); ++i) {
                const auto& k0 = elem.keyframes[i];
                const auto& k1 = elem.keyframes[i + 1];
                if (timeSec >= k0.timeSec && timeSec <= k1.timeSec) {
                    const float t = (k1.timeSec > k0.timeSec) ? ((timeSec - k0.timeSec) / (k1.timeSec - k0.timeSec)) : 0.0f;
                    lx = k0.x + (k1.x - k0.x) * t;
                    ly = k0.y + (k1.y - k0.y) * t;
                    alpha = k0.alpha + (k1.alpha - k0.alpha) * t;
                    break;
                }
            }
        }
    }

    const float scale = screenH / canvasH;
    const float safeW = canvasW * scale;
    const float offsetX = (screenW - safeW) * 0.5f;

    UiRect out;
    out.w = elem.w * scale;
    out.h = elem.h * scale;
    out.alpha = alpha;

    if (alignment == UiAlignment::Center4x3Safe) {
        out.x = offsetX + lx * scale;
        out.y = ly * scale;
    } else {
        switch (elem.anchor) {
        case UiAnchor::TopLeft:
        case UiAnchor::BottomLeft:
            out.x = lx * scale;
            break;
        case UiAnchor::TopRight:
        case UiAnchor::BottomRight:
            out.x = screenW - ((canvasW - lx) * scale);
            break;
        case UiAnchor::Center:
            out.x = offsetX + lx * scale;
            break;
        }
        out.y = ly * scale;
    }
    return out;
}

std::string UiTimeline::ToJsonString(int indent) const {
    nlohmann::ordered_json elems = nlohmann::ordered_json::array();
    for (const auto& e : elements) {
        nlohmann::ordered_json kfs = nlohmann::ordered_json::array();
        for (const auto& k : e.keyframes) {
            kfs.push_back({{"t", k.timeSec}, {"x", k.x}, {"y", k.y}, {"alpha", k.alpha}});
        }
        elems.push_back({
            {"id", e.id},
            {"anchor", AnchorName(e.anchor)},
            {"x", e.x},
            {"y", e.y},
            {"w", e.w},
            {"h", e.h},
            {"keyframes", kfs}
        });
    }
    nlohmann::ordered_json j = {
        {"schema_version", schemaVersion},
        {"name", name},
        {"source_size", sourceSize},
        {"canvas_w", canvasW},
        {"canvas_h", canvasH},
        {"extracted_labels", extractedLabels},
        {"elements", elems}
    };
    return j.dump(indent) + "\n";
}

bool UiTimeline::SaveToFile(const std::filesystem::path& path, std::string& outError) const {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        outError = "Failed writing UI timeline JSON: " + path.string();
        return false;
    }
    ofs << ToJsonString(2);
    return ofs.good();
}

} // namespace opennexus
