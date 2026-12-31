#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace opennexus {

struct GlyphQuad {
    uint32_t codepoint = 0;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    float u0 = 0.0f, v0 = 0.0f, u1 = 0.0f, v1 = 0.0f;
};

class FontEngine {
public:
    static std::vector<uint32_t> DecodeUtf8(const std::string& utf8);
    static std::string EncodeUtf8(const std::vector<uint32_t>& codepoints);

    static bool IsRtlCodepoint(uint32_t cp);
    static bool ContainsRtl(const std::vector<uint32_t>& codepoints);

    // Contextual Arabic & Persian (Farsi) shaping -> Unicode Presentation Forms-A/B.
    static std::vector<uint32_t> ShapeArabicPersian(const std::vector<uint32_t>& logical);

    // Visual bidirectional reordering (reverses RTL runs, preserves LTR words/digits).
    static std::vector<uint32_t> ReorderVisualBidi(const std::vector<uint32_t>& shaped);

    // Full UTF-8 -> shaped + visually reordered codepoint sequence.
    static std::vector<uint32_t> PrepareVisualText(const std::string& utf8);

    FontEngine();
    ~FontEngine();

    bool LoadTrueTypeBytes(std::vector<uint8_t> ttfBytes, int atlasWidth = 512, int atlasHeight = 512);
    bool LoadTrueTypeFile(const std::filesystem::path& ttfPath, int atlasWidth = 512, int atlasHeight = 512);

    bool LayoutText(
        const std::string& utf8,
        float pixelHeight,
        std::vector<GlyphQuad>& outQuads,
        float& outWidth);

    const std::vector<uint8_t>& AtlasRgbaPixels() const { return m_atlasRgba; }
    int AtlasWidth() const { return m_atlasW; }
    int AtlasHeight() const { return m_atlasH; }
    bool IsLoaded() const { return m_loaded; }

private:
    struct CachedGlyph {
        int x = 0, y = 0, w = 0, h = 0;
        int xoff = 0, yoff = 0;
        int advance = 0;
    };

    struct Impl;
    Impl* m_impl = nullptr;
    bool m_loaded = false;
    std::vector<uint8_t> m_ttfData;
    int m_atlasW = 512;
    int m_atlasH = 512;
    int m_penX = 1;
    int m_penY = 1;
    int m_rowH = 0;
    std::vector<uint8_t> m_atlasRgba;
    std::unordered_map<uint64_t, CachedGlyph> m_cache;
};

} // namespace opennexus
