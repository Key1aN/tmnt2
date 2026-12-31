#include "Text/FontEngine.hpp"

#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <algorithm>
#include <cstring>
#include <fstream>

namespace opennexus {

namespace {

struct ShapeForm {
    uint32_t base;
    uint32_t isolated;
    uint32_t finalForm;
    uint32_t initial;
    uint32_t medial;
    bool joinsNext; // dual-joining if true, right-joining only if false
};

// Standard Arabic + Persian/Farsi contextual shaping table (Presentation Forms-A/B).
constexpr ShapeForm kShapeTable[] = {
    {0x0621, 0xFE80, 0xFE80, 0xFE80, 0xFE80, false}, // HAMZA
    {0x0622, 0xFE81, 0xFE82, 0xFE81, 0xFE82, false}, // ALEF MADDA
    {0x0623, 0xFE83, 0xFE84, 0xFE83, 0xFE84, false}, // ALEF HAMZA ABOVE
    {0x0624, 0xFE85, 0xFE86, 0xFE85, 0xFE86, false}, // WAW HAMZA
    {0x0625, 0xFE87, 0xFE88, 0xFE87, 0xFE88, false}, // ALEF HAMZA BELOW
    {0x0626, 0xFE89, 0xFE8A, 0xFE8B, 0xFE8C, true},  // YEH HAMZA
    {0x0627, 0xFE8D, 0xFE8E, 0xFE8D, 0xFE8E, false}, // ALEF
    {0x0628, 0xFE8F, 0xFE90, 0xFE91, 0xFE92, true},  // BEH
    {0x0629, 0xFE93, 0xFE94, 0xFE93, 0xFE94, false}, // TEH MARBUTA
    {0x062A, 0xFE95, 0xFE96, 0xFE97, 0xFE98, true},  // TEH
    {0x062B, 0xFE99, 0xFE9A, 0xFE9B, 0xFE9C, true},  // THEH
    {0x062C, 0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0, true},  // JEEM
    {0x062D, 0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4, true},  // HAH
    {0x062E, 0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8, true},  // KHAH
    {0x062F, 0xFEA9, 0xFEAA, 0xFEA9, 0xFEAA, false}, // DAL
    {0x0630, 0xFEAB, 0xFEAC, 0xFEAB, 0xFEAC, false}, // THAL
    {0x0631, 0xFEAD, 0xFEAE, 0xFEAD, 0xFEAE, false}, // REH
    {0x0632, 0xFEAF, 0xFEB0, 0xFEAF, 0xFEB0, false}, // ZAIN
    {0x0633, 0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4, true},  // SEEN
    {0x0634, 0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8, true},  // SHEEN
    {0x0635, 0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC, true},  // SAD
    {0x0636, 0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0, true},  // DAD
    {0x0637, 0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4, true},  // TAH
    {0x0638, 0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8, true},  // ZAH
    {0x0639, 0xFEC9, 0xFECA, 0xFECB, 0xFECC, true},  // AIN
    {0x063A, 0xFECD, 0xFECE, 0xFECF, 0xFED0, true},  // GHAIN
    {0x0641, 0xFED1, 0xFED2, 0xFED3, 0xFED4, true},  // FEH
    {0x0642, 0xFED5, 0xFED6, 0xFED7, 0xFED8, true},  // QAF
    {0x0643, 0xFED9, 0xFEDA, 0xFEDB, 0xFEDC, true},  // ARABIC KAF
    {0x0644, 0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0, true},  // LAM
    {0x0645, 0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4, true},  // MEEM
    {0x0646, 0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8, true},  // NOON
    {0x0647, 0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC, true},  // HEH
    {0x0648, 0xFEED, 0xFEEE, 0xFEED, 0xFEEE, false}, // WAW
    {0x0649, 0xFEEF, 0xFEF0, 0xFEEF, 0xFEF0, false}, // ALEF MAKSURA
    {0x064A, 0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4, true},  // ARABIC YEH
    // Persian / Farsi extensions
    {0x067E, 0xFB56, 0xFB57, 0xFB58, 0xFB59, true},  // PEH
    {0x0686, 0xFB7A, 0xFB7B, 0xFB7C, 0xFB7D, true},  // TCHEH
    {0x0698, 0xFB8A, 0xFB8B, 0xFB8A, 0xFB8B, false}, // JEH
    {0x06A9, 0xFB8E, 0xFB8F, 0xFB90, 0xFB91, true},  // KEHEH (Persian Kaf)
    {0x06AF, 0xFB92, 0xFB93, 0xFB94, 0xFB95, true},  // GAF
    {0x06CC, 0xFBFC, 0xFBFD, 0xFBFE, 0xFBFF, true},  // FARSI YEH
};

const ShapeForm* FindShapeForm(uint32_t cp) {
    for (const auto& f : kShapeTable) {
        if (f.base == cp) return &f;
    }
    return nullptr;
}

uint32_t LamAlefLigature(uint32_t alef, bool joinPrev) {
    switch (alef) {
    case 0x0622: return joinPrev ? 0xFEF6u : 0xFEF5u; // LAM WITH ALEF MADDA
    case 0x0623: return joinPrev ? 0xFEF8u : 0xFEF7u; // LAM WITH ALEF HAMZA ABOVE
    case 0x0625: return joinPrev ? 0xFEFAu : 0xFEF9u; // LAM WITH ALEF HAMZA BELOW
    case 0x0627: return joinPrev ? 0xFEFCu : 0xFEFBu; // LAM WITH ALEF
    default:     return 0u;
    }
}

bool IsLtrWordOrDigit(uint32_t cp) {
    return (cp >= '0' && cp <= '9') ||
           (cp >= 'A' && cp <= 'Z') ||
           (cp >= 'a' && cp <= 'z') ||
           (cp >= 0x06F0 && cp <= 0x06F9); // Persian digits read LTR
}

} // namespace

struct FontEngine::Impl {
    stbtt_fontinfo info{};
};

std::vector<uint32_t> FontEngine::DecodeUtf8(const std::string& utf8) {
    std::vector<uint32_t> out;
    std::size_t i = 0;
    while (i < utf8.size()) {
        const uint8_t b0 = static_cast<uint8_t>(utf8[i]);
        if (b0 < 0x80u) {
            out.push_back(b0);
            ++i;
        } else if ((b0 & 0xE0u) == 0xC0u && i + 1 < utf8.size()) {
            uint32_t cp = ((b0 & 0x1Fu) << 6) | (static_cast<uint8_t>(utf8[i + 1]) & 0x3Fu);
            out.push_back(cp);
            i += 2;
        } else if ((b0 & 0xF0u) == 0xE0u && i + 2 < utf8.size()) {
            uint32_t cp = ((b0 & 0x0Fu) << 12) |
                          ((static_cast<uint8_t>(utf8[i + 1]) & 0x3Fu) << 6) |
                          (static_cast<uint8_t>(utf8[i + 2]) & 0x3Fu);
            out.push_back(cp);
            i += 3;
        } else if ((b0 & 0xF8u) == 0xF0u && i + 3 < utf8.size()) {
            uint32_t cp = ((b0 & 0x07u) << 18) |
                          ((static_cast<uint8_t>(utf8[i + 1]) & 0x3Fu) << 12) |
                          ((static_cast<uint8_t>(utf8[i + 2]) & 0x3Fu) << 6) |
                          (static_cast<uint8_t>(utf8[i + 3]) & 0x3Fu);
            out.push_back(cp);
            i += 4;
        } else {
            out.push_back(0xFFFDu);
            ++i;
        }
    }
    return out;
}

std::string FontEngine::EncodeUtf8(const std::vector<uint32_t>& codepoints) {
    std::string out;
    for (uint32_t cp : codepoints) {
        if (cp < 0x80u) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800u) {
            out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else if (cp < 0x10000u) {
            out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else {
            out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        }
    }
    return out;
}

bool FontEngine::IsRtlCodepoint(uint32_t cp) {
    return (cp >= 0x0590u && cp <= 0x06EFu) ||
           (cp >= 0x0750u && cp <= 0x077Fu) ||
           (cp >= 0xFB50u && cp <= 0xFDFFu) ||
           (cp >= 0xFE70u && cp <= 0xFEFFu);
}

bool FontEngine::ContainsRtl(const std::vector<uint32_t>& codepoints) {
    for (uint32_t cp : codepoints) {
        if (IsRtlCodepoint(cp)) return true;
    }
    return false;
}

std::vector<uint32_t> FontEngine::ShapeArabicPersian(const std::vector<uint32_t>& logical) {
    std::vector<uint32_t> out;
    out.reserve(logical.size());

    for (std::size_t i = 0; i < logical.size(); ++i) {
        const uint32_t cur = logical[i];
        const ShapeForm* fCur = FindShapeForm(cur);
        if (!fCur) {
            out.push_back(cur);
            continue;
        }

        const ShapeForm* fPrev = (i > 0) ? FindShapeForm(logical[i - 1]) : nullptr;
        const bool joinPrev = (fPrev != nullptr && fPrev->joinsNext);

        // Handle Lam-Alef ligatures
        if (cur == 0x0644u && i + 1 < logical.size()) {
            const uint32_t lig = LamAlefLigature(logical[i + 1], joinPrev);
            if (lig != 0u) {
                out.push_back(lig);
                ++i;
                continue;
            }
        }

        const ShapeForm* fNext = (i + 1 < logical.size()) ? FindShapeForm(logical[i + 1]) : nullptr;
        const bool joinNext = (fCur->joinsNext && fNext != nullptr);

        if (joinPrev && joinNext) out.push_back(fCur->medial);
        else if (joinPrev)        out.push_back(fCur->finalForm);
        else if (joinNext)        out.push_back(fCur->initial);
        else                      out.push_back(fCur->isolated);
    }
    return out;
}

std::vector<uint32_t> FontEngine::ReorderVisualBidi(const std::vector<uint32_t>& shaped) {
    if (!ContainsRtl(shaped)) return shaped;

    std::vector<uint32_t> visual = shaped;
    std::reverse(visual.begin(), visual.end());

    // Re-reverse embedded LTR runs (Latin words & numbers) so they read left-to-right.
    std::size_t i = 0;
    while (i < visual.size()) {
        if (IsLtrWordOrDigit(visual[i])) {
            std::size_t j = i + 1;
            while (j < visual.size() && (IsLtrWordOrDigit(visual[j]) || visual[j] == '.' || visual[j] == ':')) {
                ++j;
            }
            std::reverse(visual.begin() + static_cast<std::ptrdiff_t>(i),
                         visual.begin() + static_cast<std::ptrdiff_t>(j));
            i = j;
        } else {
            ++i;
        }
    }
    return visual;
}

std::vector<uint32_t> FontEngine::PrepareVisualText(const std::string& utf8) {
    return ReorderVisualBidi(ShapeArabicPersian(DecodeUtf8(utf8)));
}

FontEngine::FontEngine() : m_impl(new Impl()) {}

FontEngine::~FontEngine() {
    delete m_impl;
    m_impl = nullptr;
}

bool FontEngine::LoadTrueTypeBytes(std::vector<uint8_t> ttfBytes, int atlasWidth, int atlasHeight) {
    m_ttfData = std::move(ttfBytes);
    if (m_ttfData.empty()) return false;
    const int offset = stbtt_GetFontOffsetForIndex(m_ttfData.data(), 0);
    if (offset < 0 || !stbtt_InitFont(&m_impl->info, m_ttfData.data(), offset)) {
        return false;
    }
    m_atlasW = atlasWidth > 64 ? atlasWidth : 512;
    m_atlasH = atlasHeight > 64 ? atlasHeight : 512;
    m_atlasRgba.assign(static_cast<std::size_t>(m_atlasW * m_atlasH * 4), 0);
    m_cache.clear();
    m_penX = 1;
    m_penY = 1;
    m_rowH = 0;
    m_loaded = true;
    return true;
}

bool FontEngine::LoadTrueTypeFile(const std::filesystem::path& ttfPath, int atlasWidth, int atlasHeight) {
    std::ifstream ifs(ttfPath, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) return false;
    const std::streamsize sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<std::size_t>(sz > 0 ? sz : 0));
    if (sz > 0) ifs.read(reinterpret_cast<char*>(buf.data()), sz);
    return LoadTrueTypeBytes(std::move(buf), atlasWidth, atlasHeight);
}

bool FontEngine::LayoutText(
    const std::string& utf8,
    float pixelHeight,
    std::vector<GlyphQuad>& outQuads,
    float& outWidth) {
    outQuads.clear();
    outWidth = 0.0f;
    if (!m_loaded) return false;

    const float scale = stbtt_ScaleForPixelHeight(&m_impl->info, pixelHeight);
    int ascent = 0, descent = 0, lineGap = 0;
    stbtt_GetFontVMetrics(&m_impl->info, &ascent, &descent, &lineGap);
    const float baseline = static_cast<float>(ascent) * scale;

    const auto visual = PrepareVisualText(utf8);
    const uint32_t pxKey = static_cast<uint32_t>(pixelHeight);
    float penX = 0.0f;

    for (uint32_t cp : visual) {
        const uint64_t key = (static_cast<uint64_t>(pxKey) << 32) | cp;
        auto it = m_cache.find(key);
        if (it == m_cache.end()) {
            int gw = 0, gh = 0, xoff = 0, yoff = 0;
            unsigned char* bmp = stbtt_GetCodepointBitmap(&m_impl->info, scale, scale, static_cast<int>(cp), &gw, &gh, &xoff, &yoff);
            int adv = 0, lsb = 0;
            stbtt_GetCodepointHMetrics(&m_impl->info, static_cast<int>(cp), &adv, &lsb);

            CachedGlyph g{};
            g.w = gw;
            g.h = gh;
            g.xoff = xoff;
            g.yoff = yoff;
            g.advance = static_cast<int>(adv * scale);

            if (gw > 0 && gh > 0 && bmp) {
                if (m_penX + gw + 1 >= m_atlasW) {
                    m_penX = 1;
                    m_penY += m_rowH + 1;
                    m_rowH = 0;
                }
                if (m_penY + gh + 1 < m_atlasH) {
                    g.x = m_penX;
                    g.y = m_penY;
                    for (int y = 0; y < gh; ++y) {
                        for (int x = 0; x < gw; ++x) {
                            const std::size_t dst = static_cast<std::size_t>(((g.y + y) * m_atlasW + (g.x + x)) * 4);
                            const uint8_t a = bmp[y * gw + x];
                            m_atlasRgba[dst + 0] = 255;
                            m_atlasRgba[dst + 1] = 255;
                            m_atlasRgba[dst + 2] = 255;
                            m_atlasRgba[dst + 3] = a;
                        }
                    }
                    m_penX += gw + 1;
                    m_rowH = std::max(m_rowH, gh);
                }
            }
            if (bmp) stbtt_FreeBitmap(bmp, nullptr);
            it = m_cache.emplace(key, g).first;
        }

        const CachedGlyph& g = it->second;
        if (g.w > 0 && g.h > 0) {
            GlyphQuad q;
            q.codepoint = cp;
            q.x0 = penX + static_cast<float>(g.xoff);
            q.y0 = baseline + static_cast<float>(g.yoff);
            q.x1 = q.x0 + static_cast<float>(g.w);
            q.y1 = q.y0 + static_cast<float>(g.h);
            q.u0 = static_cast<float>(g.x) / static_cast<float>(m_atlasW);
            q.v0 = static_cast<float>(g.y) / static_cast<float>(m_atlasH);
            q.u1 = static_cast<float>(g.x + g.w) / static_cast<float>(m_atlasW);
            q.v1 = static_cast<float>(g.y + g.h) / static_cast<float>(m_atlasH);
            outQuads.push_back(q);
        }
        penX += static_cast<float>(g.advance);
    }

    outWidth = penX;
    return true;
}

} // namespace opennexus
