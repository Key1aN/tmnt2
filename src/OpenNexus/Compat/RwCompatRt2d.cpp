#include "Compat/RwCompat/rt2d.h"
#include "Compat/RwCompat/rt2danim.h"
#include "Assets/UiTimeline.hpp"
#include "Render/RenderBackend.hpp"
#include "Text/FontEngine.hpp"

#include <cstring>
#include <filesystem>
#include <vector>

namespace {

RwCamera* g_rt2dCam = nullptr;
opennexus::FontEngine* g_fontEngine = nullptr;
opennexus::TextureHandle g_fontAtlasTex = 0;
bool g_fontInitTried = false;

opennexus::FontEngine* EnsureFontEngine() {
    if (g_fontEngine) return g_fontEngine;
    if (g_fontInitTried) return nullptr;
    g_fontInitTried = true;
    auto* fe = new opennexus::FontEngine();
    const char* candidates[] = {
        "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"
    };
    for (const char* p : candidates) {
        std::error_code ec;
        if (std::filesystem::exists(p, ec) && fe->LoadTrueTypeFile(p, 512, 512)) {
            g_fontEngine = fe;
            return g_fontEngine;
        }
    }
    delete fe;
    return nullptr;
}

void UploadOrUpdateFontAtlas(opennexus::IRenderBackend* backend, opennexus::FontEngine* fe) {
    if (!backend || !fe || !fe->IsLoaded()) return;
    const auto& px = fe->AtlasRgbaPixels();
    if (px.empty()) return;
    if (!g_fontAtlasTex) {
        opennexus::TextureDesc td;
        td.width = fe->AtlasWidth();
        td.height = fe->AtlasHeight();
        td.rgbaPixels = px;
        td.clampToEdge = true;
        g_fontAtlasTex = backend->CreateTexture(td);
    } else {
        backend->UpdateTextureRGBA(g_fontAtlasTex, fe->AtlasWidth(), fe->AtlasHeight(), px.data());
    }
}

void FreeScene(Rt2dScene* scene) {
    if (!scene) return;
    if (scene->children) {
        for (RwInt32 i = 0; i < scene->numChildren; ++i) {
            auto& child = scene->children[i];
            if (child.data.shape.rep) {
                if (child.data.shape.rep->nodes) {
                    rwSListDestroy(child.data.shape.rep->nodes);
                }
                delete child.data.shape.rep;
            }
            delete child.data.shape.shape;
        }
        delete[] scene->children;
    }
    delete scene;
}

} // namespace

RwBool Rt2dOpen(RwCamera* cam) { g_rt2dCam = cam; return rwTRUE; }
RwBool Rt2dClose(void) {
    if (g_fontAtlasTex) {
        if (auto* b = OnxRwCompat_GetRenderBackend()) b->DestroyTexture(g_fontAtlasTex);
        g_fontAtlasTex = 0;
    }
    delete g_fontEngine;
    g_fontEngine = nullptr;
    g_fontInitTried = false;
    g_rt2dCam = nullptr;
    return rwTRUE;
}
void Rt2dCTMPush(void) {}
void Rt2dCTMPop(void) {}
void Rt2dCTMSetIdentity(void) {}
void Rt2dCTMTranslate(RwReal, RwReal) {}
void Rt2dCTMScale(RwReal, RwReal) {}

Rt2dFont* Rt2dFontRead(const RwChar*) {
    EnsureFontEngine();
    return new Rt2dFont{16.0f};
}

RwBool Rt2dFontDestroy(Rt2dFont* font) {
    delete font;
    return rwTRUE;
}

Rt2dFont* Rt2dFontGetFont(const RwChar*) {
    static Rt2dFont s_defaultFont{16.0f};
    EnsureFontEngine();
    return &s_defaultFont;
}

RwReal Rt2dFontGetStringWidth(Rt2dFont*, const RwChar* str, RwReal height) {
    if (!str || !str[0]) return 0.0f;
    if (auto* fe = EnsureFontEngine()) {
        std::vector<opennexus::GlyphQuad> quads;
        float w = 0.0f;
        if (fe->LayoutText(str, height > 1.0f ? height : 16.0f, quads, w)) return w;
    }
    return static_cast<float>(std::strlen(str)) * (height > 1.0f ? height * 0.55f : 9.0f);
}

Rt2dFont* Rt2dFontShow(Rt2dFont* font, const RwChar* str, RwReal height, RwV2d* anchor, Rt2dBrush* brush) {
    if (!str || !str[0] || !anchor) return font;
    auto* backend = OnxRwCompat_GetRenderBackend();
    auto* fe = EnsureFontEngine();
    if (!backend || !fe) return font;

    std::vector<opennexus::GlyphQuad> quads;
    float width = 0.0f;
    if (!fe->LayoutText(str, height > 1.0f ? height : 16.0f, quads, width) || quads.empty()) return font;
    UploadOrUpdateFontAtlas(backend, fe);
    if (!g_fontAtlasTex) return font;

    const float r = brush ? (brush->color.red / 255.0f) : 1.0f;
    const float g = brush ? (brush->color.green / 255.0f) : 1.0f;
    const float b = brush ? (brush->color.blue / 255.0f) : 1.0f;
    const float a = brush ? (brush->color.alpha / 255.0f) : 1.0f;

    std::vector<opennexus::Im2DVertex> verts;
    verts.reserve(quads.size() * 6);
    for (const auto& q : quads) {
        const float x0 = anchor->x + q.x0, y0 = anchor->y + q.y0;
        const float x1 = anchor->x + q.x1, y1 = anchor->y + q.y1;
        verts.push_back({x0, y0, 0.0f, q.u0, q.v0, r, g, b, a});
        verts.push_back({x1, y0, 0.0f, q.u1, q.v0, r, g, b, a});
        verts.push_back({x1, y1, 0.0f, q.u1, q.v1, r, g, b, a});
        verts.push_back({x0, y0, 0.0f, q.u0, q.v0, r, g, b, a});
        verts.push_back({x1, y1, 0.0f, q.u1, q.v1, r, g, b, a});
        verts.push_back({x0, y1, 0.0f, q.u0, q.v1, r, g, b, a});
    }
    backend->DrawIm2D(opennexus::PrimType::Triangles, verts.data(), static_cast<uint32_t>(verts.size()), nullptr, 0, g_fontAtlasTex);
    return font;
}

Rt2dFont* Rt2dFontFlow(Rt2dFont* font, RwChar* str, RwReal height, Rt2dBBox* bbox, Rt2dJustificationType just, Rt2dBrush* brush) {
    if (!str || !bbox) return font;
    RwV2d anchor{bbox->x, bbox->y};
    if (just == rt2dJUSTIFYCENTER || just == rt2dJUSTIFYRIGHT) {
        const float w = Rt2dFontGetStringWidth(font, str, height);
        if (just == rt2dJUSTIFYCENTER) anchor.x = bbox->x + (bbox->w - w) * 0.5f;
        else anchor.x = bbox->x + bbox->w - w;
    }
    return Rt2dFontShow(font, str, height, &anchor, brush);
}

Rt2dMaestro* Rt2dMaestroStreamRead(RwStream* stream) {
    const RwUInt8* ptr = nullptr;
    RwUInt32 len = 0;
    if (!OnxRwCompat_ExtractChunk(stream, rwID_2DMAESTRO, 0, ptr, len)) return nullptr;
    std::vector<uint8_t> chunk(ptr, ptr + len);
    auto* tl = new opennexus::UiTimeline(opennexus::UiTimeline::FromMaestroChunk("maestro", chunk));
    auto* maestro = new Rt2dMaestro{};
    maestro->internalTimeline = tl;
    maestro->currentTime = 0.0f;
    maestro->internalMsgQueue = new std::vector<Rt2dMessage>();

    auto* scene = new Rt2dScene{};
    scene->type = rt2DOBJECTTYPESCENE;
    RwMatrixSetIdentity(&scene->mtm);
    if (!tl->elements.empty()) {
        scene->numChildren = static_cast<RwInt32>(tl->elements.size());
        scene->children = new Rt2dObject[tl->elements.size()];
        for (std::size_t i = 0; i < tl->elements.size(); ++i) {
            auto& child = scene->children[i];
            child.type = rt2DOBJECTTYPESHAPE;
            RwMatrixSetIdentity(&child.mtm);
            child.data.shape.shape = new Rt2dShape{};
            child.data.shape.shape->nodeCount = 1;
            child.data.shape.rep = new Rt2dShapeRep{};
            child.data.shape.rep->nodes = rwSListCreate(static_cast<RwInt32>(sizeof(Rt2dBrush*)));
            auto* slot = static_cast<Rt2dBrush**>(rwSListGetNewEntry(child.data.shape.rep->nodes));
            if (slot) {
                auto* brush = new Rt2dBrush{};
                brush->texture = OnxRwCompat_FindTextureAnyDict(tl->elements[i].textureName.c_str());
                brush->color = {tl->elements[i].rgba[0], tl->elements[i].rgba[1], tl->elements[i].rgba[2], tl->elements[i].rgba[3]};
                *slot = brush;
            }
        }
    }
    maestro->scene = scene;
    return maestro;
}

RwBool Rt2dMaestroDestroy(Rt2dMaestro* maestro) {
    if (!maestro) return rwFALSE;
    FreeScene(maestro->scene);
    maestro->scene = nullptr;
    delete static_cast<std::vector<Rt2dMessage>*>(maestro->internalMsgQueue);
    maestro->internalMsgQueue = nullptr;
    delete static_cast<opennexus::UiTimeline*>(maestro->internalTimeline);
    maestro->internalTimeline = nullptr;
    delete maestro;
    return rwTRUE;
}

Rt2dMaestro* Rt2dMaestroAddDeltaTime(Rt2dMaestro* maestro, RwReal deltaTime) {
    if (maestro) maestro->currentTime += deltaTime;
    return maestro;
}

Rt2dMaestro* Rt2dMaestroUpdateAnimations(Rt2dMaestro* maestro) { return maestro; }

Rt2dMaestro* Rt2dMaestroRender(Rt2dMaestro* maestro) {
    if (!maestro || !maestro->internalTimeline) return maestro;
    auto* backend = OnxRwCompat_GetRenderBackend();
    if (!backend) return maestro;
    auto* tl = static_cast<opennexus::UiTimeline*>(maestro->internalTimeline);
    const float sw = static_cast<float>(backend->Width());
    const float sh = static_cast<float>(backend->Height());

    for (std::size_t i = 0; i < tl->elements.size(); ++i) {
        const auto& elem = tl->elements[i];
        if (elem.textureName.empty()) continue;
        RwTexture* tex = nullptr;
        if (maestro->scene && i < static_cast<std::size_t>(maestro->scene->numChildren)) {
            auto* rep = maestro->scene->children[i].data.shape.rep;
            if (rep && rep->nodes && rep->nodes->numEntries > 0) {
                auto* brushPtr = *static_cast<Rt2dBrush**>(_rwSListGetEntry(rep->nodes, 0));
                if (brushPtr && brushPtr->texture) tex = brushPtr->texture;
            }
        }
        if (!tex) {
            tex = OnxRwCompat_FindTextureAnyDict(elem.textureName.c_str());
        }
        if (!tex || !tex->raster || !tex->raster->gpuHandle) continue;
        const auto rect = opennexus::UiTimeline::EvaluateElementRect(
            elem, maestro->currentTime, sw, sh,
            opennexus::UiAlignment::Center4x3Safe,
            tl->canvasW, tl->canvasH);
        opennexus::DrawQuad2DCmd q{};
        q.x = rect.x;
        q.y = rect.y;
        q.w = rect.w;
        q.h = rect.h;
        q.texture = tex->raster->gpuHandle;
        q.colorRgba[0] = elem.rgba[0] / 255.0f;
        q.colorRgba[1] = elem.rgba[1] / 255.0f;
        q.colorRgba[2] = elem.rgba[2] / 255.0f;
        q.colorRgba[3] = (elem.rgba[3] / 255.0f) * rect.alpha;
        backend->DrawQuad2D(q);
    }
    return maestro;
}

Rt2dMaestro* Rt2dMaestroPostMessages(Rt2dMaestro* maestro, const Rt2dMessage* messages, RwInt32 numMessages) {
    if (!maestro || !messages || numMessages <= 0 || !maestro->internalMsgQueue) return maestro;
    auto* q = static_cast<std::vector<Rt2dMessage>*>(maestro->internalMsgQueue);
    for (RwInt32 i = 0; i < numMessages; ++i) {
        q->push_back(messages[i]);
    }
    return maestro;
}

Rt2dMaestro* Rt2dMaestroProcessMessages(Rt2dMaestro* maestro) {
    if (!maestro || !maestro->internalMsgQueue) return maestro;
    auto* q = static_cast<std::vector<Rt2dMessage>*>(maestro->internalMsgQueue);
    if (q->empty()) return maestro;
    std::vector<Rt2dMessage> local;
    local.swap(*q);
    if (maestro->messageHandler) {
        for (auto& msg : local) {
            maestro->messageHandler(maestro, &msg);
        }
    }
    return maestro;
}

RwInt32 Rt2dMaestroFindStringLabel(const Rt2dMaestro* maestro, RwUInt32, const RwChar* name, RwInt32* indexOut) {
    if (!maestro || !maestro->internalTimeline || !name) return -1;
    auto* tl = static_cast<opennexus::UiTimeline*>(maestro->internalTimeline);
    for (std::size_t i = 0; i < tl->labels.size(); ++i) {
        if (tl->labels[i].name == name) {
            if (indexOut) *indexOut = tl->labels[i].internalData;
            return static_cast<RwInt32>(i);
        }
    }
    return -1;
}
