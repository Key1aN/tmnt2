#include "Compat/RwCompat/rt2d.h"
#include "Compat/RwCompat/rt2danim.h"
#include "Assets/UiTimeline.hpp"
#include "Render/RenderBackend.hpp"

#include <cstring>
#include <vector>

namespace {

RwCamera* g_rt2dCam = nullptr;

} // namespace

RwBool Rt2dOpen(RwCamera* cam) { g_rt2dCam = cam; return rwTRUE; }
RwBool Rt2dClose(void) { g_rt2dCam = nullptr; return rwTRUE; }
void Rt2dCTMPush(void) {}
void Rt2dCTMPop(void) {}
void Rt2dCTMSetIdentity(void) {}
void Rt2dCTMTranslate(RwReal, RwReal) {}
void Rt2dCTMScale(RwReal, RwReal) {}

Rt2dMaestro* Rt2dMaestroStreamRead(RwStream* stream) {
    if (!stream || !stream->data || stream->position >= stream->size) return nullptr;
    std::vector<uint8_t> chunk(stream->data + stream->position, stream->data + stream->size);
    auto* tl = new opennexus::UiTimeline(opennexus::UiTimeline::FromMaestroChunk("maestro", chunk));
    auto* maestro = new Rt2dMaestro{};
    maestro->internalTimeline = tl;
    maestro->currentTime = 0.0f;
    return maestro;
}

RwBool Rt2dMaestroDestroy(Rt2dMaestro* maestro) {
    if (!maestro) return rwFALSE;
    delete static_cast<opennexus::UiTimeline*>(maestro->internalTimeline);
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

    for (const auto& elem : tl->elements) {
        if (elem.textureName.empty()) continue;
        RwTexture* tex = nullptr;
        if (RwTexDictionary* dict = RwTexDictionaryGetCurrent()) {
            tex = RwTexDictionaryFindNamedTexture(dict, elem.textureName.c_str());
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

Rt2dMaestro* Rt2dMaestroPostMessages(Rt2dMaestro* maestro, const Rt2dMessage*, RwInt32) { return maestro; }
Rt2dMaestro* Rt2dMaestroProcessMessages(Rt2dMaestro* maestro) { return maestro; }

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
