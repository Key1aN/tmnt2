#include "Assets/UiTimeline.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <unordered_set>

namespace opennexus {

namespace {

uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

int32_t ReadI32LE(const uint8_t* p) {
    return static_cast<int32_t>(ReadU32LE(p));
}

float ReadF32LE(const uint8_t* p) {
    float v = 0.0f;
    std::memcpy(&v, p, sizeof(float));
    return v;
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

    // Locate the 0x01B1 Rt2dMaestro payload (accept raw payload or full chunk with 12B RW header).
    const uint8_t* payload = chunkBytes.data();
    std::size_t payloadSize = chunkBytes.size();
    bool hasMaestroHeader = false;

    if (chunkBytes.size() >= 12 && ReadU32LE(chunkBytes.data()) == 0x01B1u) {
        const uint32_t chunkLen = ReadU32LE(chunkBytes.data() + 4);
        payload = chunkBytes.data() + 12;
        payloadSize = std::min<std::size_t>(chunkLen, chunkBytes.size() - 12);
        hasMaestroHeader = true;
    } else {
        // Scan for real 0x01B1 header in case a container buffer was passed.
        for (std::size_t p = 0; p + 36 <= chunkBytes.size(); p += 4) {
            if (ReadU32LE(chunkBytes.data() + p) == 0x01B1u) {
                const uint32_t chunkLen = ReadU32LE(chunkBytes.data() + p + 4);
                const uint32_t ver = ReadU32LE(chunkBytes.data() + p + 8);
                if (chunkLen >= 24 && p + 12 + chunkLen <= chunkBytes.size() && (ver & 0xFF000000u) == 0x1C000000u) {
                    payload = chunkBytes.data() + p + 12;
                    payloadSize = chunkLen;
                    hasMaestroHeader = true;
                    break;
                }
            }
        }
    }

    if (hasMaestroHeader && payloadSize >= 24) {
        tl.maestroVersion = ReadU32LE(payload + 0);
        const float bx = ReadF32LE(payload + 4);
        const float by = ReadF32LE(payload + 8);
        const float bw = ReadF32LE(payload + 12);
        const float bh = ReadF32LE(payload + 16);
        (void)bx; (void)by;
        if (std::isfinite(bw) && bw >= 160.0f && bw <= 4096.0f) {
            tl.canvasW = bw;
        }
        if (std::isfinite(bh) && bh >= 120.0f && bh <= 4096.0f) {
            tl.canvasH = bh;
        }

        const uint32_t labelCount = ReadU32LE(payload + 20);
        std::size_t cursor = 24;
        if (labelCount > 0 && labelCount <= 4096) {
            for (uint32_t i = 0; i < labelCount && cursor + 4 <= payloadSize; ++i) {
                const uint32_t strLen = ReadU32LE(payload + cursor);
                cursor += 4;
                if (strLen == 0 || strLen > 256 || cursor + strLen + 8 > payloadSize) {
                    break;
                }
                const char* s = reinterpret_cast<const char*>(payload + cursor);
                std::string labelName(s, strnlen(s, strLen));
                cursor += strLen;
                const uint32_t entityType = ReadU32LE(payload + cursor);
                const int32_t internalData = ReadI32LE(payload + cursor + 4);
                cursor += 8;

                if (IsPrintableAscii(labelName)) {
                    tl.labels.push_back(UiLabel{labelName, entityType, internalData});
                    tl.extractedLabels.push_back(labelName);
                }
            }
        }
    }

    // Also scan embedded RW string chunks (0x0002) for texture references & fallback labels.
    std::unordered_set<std::string> seenLabels(tl.extractedLabels.begin(), tl.extractedLabels.end());
    std::unordered_set<std::string> seenTextures;
    std::size_t pos = 0;
    while (pos + 12 <= chunkBytes.size() && (tl.extractedLabels.size() < 256 || tl.referencedTextures.size() < 128)) {
        const uint32_t id = ReadU32LE(chunkBytes.data() + pos);
        const uint32_t sz = ReadU32LE(chunkBytes.data() + pos + 4);
        if (id == 0x0006u && sz >= 16 && sz <= 1024 && pos + 12 + sz <= chunkBytes.size()) {
            // rwID_TEXTURE: first nested 0x0002 chunk is the texture name
            std::size_t tp = pos + 12;
            const std::size_t tend = pos + 12 + sz;
            while (tp + 12 <= tend) {
                const uint32_t cid = ReadU32LE(chunkBytes.data() + tp);
                const uint32_t csz = ReadU32LE(chunkBytes.data() + tp + 4);
                if (csz > tend - (tp + 12)) break;
                if (cid == 0x0002u && csz >= 2 && csz <= 128) {
                    const char* ts = reinterpret_cast<const char*>(chunkBytes.data() + tp + 12);
                    std::string texName(ts, strnlen(ts, csz));
                    if (IsPrintableAscii(texName) && seenTextures.insert(texName).second) {
                        tl.referencedTextures.push_back(texName);
                    }
                    break;
                }
                tp += 12 + csz;
            }
            pos += 12 + sz;
            continue;
        }
        if (id == 0x0002u && sz >= 2 && sz <= 128 && pos + 12 + sz <= chunkBytes.size()) {
            const char* s = reinterpret_cast<const char*>(chunkBytes.data() + pos + 12);
            std::string label(s, strnlen(s, sz));
            if (IsPrintableAscii(label) && seenLabels.insert(label).second && tl.extractedLabels.size() < 256) {
                tl.extractedLabels.push_back(label);
            }
            pos += 12 + sz;
            continue;
        }
        ++pos;
    }

    // Build root + texture-backed UI elements for immediate widescreen rendering.
    UiElement root;
    root.id = name + "_root";
    root.anchor = UiAnchor::Center;
    root.x = 0.0f;
    root.y = 0.0f;
    root.w = tl.canvasW;
    root.h = tl.canvasH;
    root.keyframes.push_back(UiKeyframe{0.0f, 0.0f, 0.0f, 1.0f});
    tl.elements.push_back(std::move(root));

    for (std::size_t i = 0; i < tl.referencedTextures.size() && i < 64; ++i) {
        UiElement el;
        el.id = tl.referencedTextures[i];
        el.textureName = tl.referencedTextures[i];
        el.anchor = UiAnchor::Center;
        el.x = 0.0f;
        el.y = 0.0f;
        el.w = tl.canvasW;
        el.h = tl.canvasH;
        el.keyframes.push_back(UiKeyframe{0.0f, 0.0f, 0.0f, 1.0f});
        tl.elements.push_back(std::move(el));
    }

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
            {"texture", e.textureName},
            {"anchor", AnchorName(e.anchor)},
            {"x", e.x},
            {"y", e.y},
            {"w", e.w},
            {"h", e.h},
            {"keyframes", kfs}
        });
    }
    nlohmann::ordered_json lbls = nlohmann::ordered_json::array();
    for (const auto& l : labels) {
        lbls.push_back({
            {"name", l.name},
            {"entity_type", l.entityType},
            {"internal_data", l.internalData}
        });
    }
    nlohmann::ordered_json j = {
        {"schema_version", schemaVersion},
        {"name", name},
        {"source_size", sourceSize},
        {"maestro_version", maestroVersion},
        {"canvas_w", canvasW},
        {"canvas_h", canvasH},
        {"labels", lbls},
        {"extracted_labels", extractedLabels},
        {"referenced_textures", referencedTextures},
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
