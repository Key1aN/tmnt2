#include "Compat/RwCompat/rwcore.h"
#include "Compat/RwCompat/rtpitexd.h"
#include "Compat/RwCompat/rtpng.h"
#include "Compat/RwCompat/rtcharse.h"
#include "Compat/RwCompat/rtfsyst.h"
#include "Compat/RwCompat/rtintsec.h"
#include "Compat/RwCompat/rplogo.h"
#include "Assets/RwTextureToPng.hpp"
#include "Render/RenderBackend.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

opennexus::IRenderBackend* g_backend = nullptr;
opennexus::VirtualFileSystem* g_vfs = nullptr;
bool g_logoEnabled = false; // Unconditionally disabled in OpenNexus
RwCamera* g_currentCamera = nullptr;
RwTexDictionary* g_currentTexDict = nullptr;
std::vector<RwTexDictionary*> g_allTexDicts;
RwDebugHandler g_debugHandler = nullptr;
RtFileSystem* g_defaultFs = nullptr;

bool StrEqI(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b))) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

opennexus::TextureHandle EnsureRasterGpuHandle(RwRaster* r) {
    if (!r) return 0;
    if (r->gpuHandle) return r->gpuHandle;
    if (g_backend && r->pixels && r->width > 0 && r->height > 0) {
        opennexus::TextureDesc td;
        td.width = r->width;
        td.height = r->height;
        td.rgbaPixels.assign(r->pixels, r->pixels + static_cast<std::size_t>(r->width * r->height * 4));
        r->gpuHandle = g_backend->CreateTexture(td);
    }
    return r->gpuHandle;
}

// Render state mirror
opennexus::RenderPipelineState g_pipeState{};
RwTexture* g_boundTexture = nullptr;
RwRaster* g_boundRaster = nullptr;
RwUInt32 g_renderStates[64]{};

// Im3D staging buffer
std::vector<opennexus::Im3DVertex> g_im3dVerts;
float g_im3dModel[16]{
    1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1
};

uint32_t RwBlendToGl(RwBlendFunction b) {
    switch (b) {
    case rwBLENDZERO:         return 0;      // GL_ZERO
    case rwBLENDONE:          return 1;      // GL_ONE
    case rwBLENDSRCCOLOR:     return 0x0300; // GL_SRC_COLOR
    case rwBLENDINVSRCCOLOR:  return 0x0301; // GL_ONE_MINUS_SRC_COLOR
    case rwBLENDSRCALPHA:     return 0x0302; // GL_SRC_ALPHA
    case rwBLENDINVSRCALPHA:  return 0x0303; // GL_ONE_MINUS_SRC_ALPHA
    case rwBLENDDESTALPHA:    return 0x0304; // GL_DST_ALPHA
    case rwBLENDINVDESTALPHA: return 0x0305; // GL_ONE_MINUS_DST_ALPHA
    case rwBLENDDESTCOLOR:    return 0x0306; // GL_DST_COLOR
    case rwBLENDINVDESTCOLOR: return 0x0307; // GL_ONE_MINUS_DST_COLOR
    default:                  return 0x0302;
    }
}

opennexus::PrimType ToPrimType(RwPrimitiveType pt) {
    switch (pt) {
    case rwPRIMTYPELINELIST: return opennexus::PrimType::Lines;
    case rwPRIMTYPEPOLYLINE: return opennexus::PrimType::LineStrip;
    case rwPRIMTYPETRILIST:  return opennexus::PrimType::Triangles;
    case rwPRIMTYPETRISTRIP: return opennexus::PrimType::TriangleStrip;
    case rwPRIMTYPETRIFAN:   return opennexus::PrimType::TriangleFan;
    default:                 return opennexus::PrimType::Triangles;
    }
}

void RwMatrixToColMajor(float out[16], const RwMatrix* m) {
    if (!m) {
        std::memset(out, 0, sizeof(float) * 16);
        out[0] = out[5] = out[10] = out[15] = 1.0f;
        return;
    }
    out[0]  = m->right.x; out[1]  = m->right.y; out[2]  = m->right.z; out[3]  = 0.0f;
    out[4]  = m->up.x;    out[5]  = m->up.y;    out[6]  = m->up.z;    out[7]  = 0.0f;
    out[8]  = m->at.x;    out[9]  = m->at.y;    out[10] = m->at.z;    out[11] = 0.0f;
    out[12] = m->pos.x;   out[13] = m->pos.y;   out[14] = m->pos.z;   out[15] = 1.0f;
}

void MulMat4(float out[16], const float a[16], const float b[16]) {
    float r[16]{};
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            r[col * 4 + row] =
                a[0 * 4 + row] * b[col * 4 + 0] +
                a[1 * 4 + row] * b[col * 4 + 1] +
                a[2 * 4 + row] * b[col * 4 + 2] +
                a[3 * 4 + row] * b[col * 4 + 3];
        }
    }
    std::memcpy(out, r, sizeof(r));
}

void UpdateFrameLtmRecursive(RwFrame* f, const RwMatrix* parentLtm) {
    if (!f) return;
    if (parentLtm) {
        RwMatrixMultiply(&f->ltm, &f->modelling, parentLtm);
    } else {
        f->ltm = f->modelling;
    }
    for (RwFrame* c = f->child; c; c = c->next) {
        UpdateFrameLtmRecursive(c, &f->ltm);
    }
}

uint32_t ReadU32LE(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

} // namespace

void OnxRwCompat_SetRenderBackend(opennexus::IRenderBackend* backend) { g_backend = backend; }
opennexus::IRenderBackend* OnxRwCompat_GetRenderBackend(void) { return g_backend; }
void OnxRwCompat_SetVfs(opennexus::VirtualFileSystem* vfs) { g_vfs = vfs; }
void OnxRwCompat_SetLogoEnabled(bool /*enabled*/) { g_logoEnabled = false; }

// Vector / Matrix
RwV3d* RwV3dTransformPoint(RwV3d* pointOut, const RwV3d* pointIn, const RwMatrix* matrix) {
    return RwV3dTransformPoints(pointOut, pointIn, 1, matrix);
}

RwV3d* RwV3dTransformVector(RwV3d* vectorOut, const RwV3d* vectorIn, const RwMatrix* matrix) {
    return RwV3dTransformVectors(vectorOut, vectorIn, 1, matrix);
}

RwMatrix* RwMatrixCreate(void) {
    auto* m = new RwMatrix{};
    RwMatrixSetIdentity(m);
    return m;
}

RwBool RwMatrixDestroy(RwMatrix* mpMat) {
    delete mpMat;
    return rwTRUE;
}

RwMatrix* RwMatrixTransform(RwMatrix* matrix, const RwMatrix* transform, RwOpCombineType combineOp) {
    if (!matrix || !transform) return matrix;
    RwMatrix tmp{};
    switch (combineOp) {
    case rwCOMBINEREPLACE:
        *matrix = *transform;
        break;
    case rwCOMBINEPRECONCAT:
        RwMatrixMultiply(&tmp, transform, matrix);
        *matrix = tmp;
        break;
    case rwCOMBINEPOSTCONCAT:
        RwMatrixMultiply(&tmp, matrix, transform);
        *matrix = tmp;
        break;
    }
    return matrix;
}

RwV3d* RwMatrixGetRight(RwMatrix* m) { return m ? &m->right : nullptr; }
RwV3d* RwMatrixGetUp(RwMatrix* m)    { return m ? &m->up : nullptr; }
RwV3d* RwMatrixGetAt(RwMatrix* m)    { return m ? &m->at : nullptr; }
RwV3d* RwMatrixGetPos(RwMatrix* m)   { return m ? &m->pos : nullptr; }

// Engine lifecycle
RwBool RwEngineInit(const RwMemoryFunctions*, RwUInt32, RwUInt32) {
    g_renderStates[rwRENDERSTATEZTESTENABLE] = rwTRUE;
    g_renderStates[rwRENDERSTATEZWRITEENABLE] = rwTRUE;
    g_renderStates[rwRENDERSTATEVERTEXALPHAENABLE] = rwTRUE;
    g_renderStates[rwRENDERSTATESRCBLEND] = rwBLENDSRCALPHA;
    g_renderStates[rwRENDERSTATEDESTBLEND] = rwBLENDINVSRCALPHA;
    g_renderStates[rwRENDERSTATECULLMODE] = rwCULLMODECULLNONE;
    return rwTRUE;
}
RwBool RwEngineOpen(RwEngineOpenParams*) { return rwTRUE; }
RwBool RwEngineSetSubSystem(RwInt32) { return rwTRUE; }
RwBool RwEngineStart(void) { return rwTRUE; }
RwBool RwEngineStop(void) { return rwTRUE; }
RwBool RwEngineClose(void) { return rwTRUE; }
RwBool RwEngineTerm(void) { return rwTRUE; }

RwVideoMode* RwEngineGetVideoModeInfo(RwVideoMode* modeinfo, RwInt32) {
    if (!modeinfo) return nullptr;
    modeinfo->width = g_backend ? g_backend->Width() : 1280;
    modeinfo->height = g_backend ? g_backend->Height() : 720;
    modeinfo->depth = 32;
    modeinfo->flags = 0;
    modeinfo->refRate = 60;
    modeinfo->format = rwRASTERFORMAT8888;
    return modeinfo;
}

RwDebugHandler RwDebugSetHandler(RwDebugHandler handler) {
    RwDebugHandler prev = g_debugHandler;
    g_debugHandler = handler;
    return prev;
}

// Memory / File
void* RwMalloc(size_t size, RwUInt32) { return std::malloc(size ? size : 1); }
void  RwFree(void* mem) { std::free(mem); }

void* RwFopen(const RwChar* name, const RwChar* access) { return name ? std::fopen(name, access ? access : "rb") : nullptr; }
int   RwFclose(void* fptr) { return fptr ? std::fclose(static_cast<FILE*>(fptr)) : -1; }
size_t RwFread(void* addr, size_t size, size_t count, void* fptr) { return fptr ? std::fread(addr, size, count, static_cast<FILE*>(fptr)) : 0; }
size_t RwFwrite(const void* addr, size_t size, size_t count, void* fptr) { return fptr ? std::fwrite(addr, size, count, static_cast<FILE*>(fptr)) : 0; }
int   RwFseek(void* fptr, long offset, int origin) { return fptr ? std::fseek(static_cast<FILE*>(fptr), offset, origin) : -1; }
int   RwFeof(void* fptr) { return fptr ? std::feof(static_cast<FILE*>(fptr)) : 1; }

// SList
RwSList* rwSListCreate(RwInt32 size, RwUInt32) {
    auto* sl = new RwSList{};
    sl->entrySize = size > 0 ? size : 1;
    return sl;
}
RwBool rwSListDestroy(RwSList* sList) {
    if (!sList) return rwFALSE;
    std::free(sList->data);
    delete sList;
    return rwTRUE;
}
void* rwSListGetBegin(RwSList* sList) { return sList ? sList->data : nullptr; }
void* rwSListGetEnd(RwSList* sList) {
    return (sList && sList->data) ? (sList->data + static_cast<std::size_t>(sList->numEntries) * sList->entrySize) : nullptr;
}
void* rwSListGetNewEntry(RwSList* sList, RwUInt32) {
    if (!sList) return nullptr;
    const std::size_t newCount = static_cast<std::size_t>(sList->numEntries + 1);
    void* p = std::realloc(sList->data, newCount * static_cast<std::size_t>(sList->entrySize));
    if (!p) return nullptr;
    sList->data = static_cast<RwUInt8*>(p);
    void* slot = sList->data + static_cast<std::size_t>(sList->numEntries) * sList->entrySize;
    std::memset(slot, 0, static_cast<std::size_t>(sList->entrySize));
    ++sList->numEntries;
    return slot;
}

// Stream
RwStream* RwStreamOpen(RwStreamType type, RwStreamAccessType accessType, const void* pData) {
    if (!pData) return nullptr;
    auto* s = new RwStream{};
    s->type = type;
    s->accessType = accessType;
    if (type == rwSTREAMMEMORY) {
        const auto* mem = static_cast<const RwMemory*>(pData);
        s->data = mem->start;
        s->size = mem->length;
        s->position = 0;
        s->ownsData = false;
    } else if (type == rwSTREAMFILENAME) {
        const char* path = static_cast<const char*>(pData);
        if (FILE* f = std::fopen(path, "rb")) {
            std::fseek(f, 0, SEEK_END);
            const long sz = std::ftell(f);
            std::fseek(f, 0, SEEK_SET);
            if (sz > 0) {
                s->data = static_cast<RwUInt8*>(std::malloc(static_cast<std::size_t>(sz)));
                s->size = static_cast<RwUInt32>(std::fread(s->data, 1, static_cast<std::size_t>(sz), f));
                s->ownsData = true;
            }
            std::fclose(f);
        }
    }
    return s;
}

RwBool RwStreamClose(RwStream* stream, void*) {
    if (!stream) return rwFALSE;
    if (stream->ownsData && stream->data) {
        std::free(stream->data);
    }
    delete stream;
    return rwTRUE;
}

RwUInt32 RwStreamRead(RwStream* stream, void* buffer, RwUInt32 length) {
    if (!stream || !buffer || !stream->data || stream->position >= stream->size) return 0;
    const RwUInt32 avail = stream->size - stream->position;
    const RwUInt32 toRead = (length < avail) ? length : avail;
    std::memcpy(buffer, stream->data + stream->position, toRead);
    stream->position += toRead;
    return toRead;
}

RwBool RwStreamReadChunkHeaderInfo(RwStream* stream, RwChunkHeaderInfo* info) {
    if (!stream || !info || stream->position + 12 > stream->size) return rwFALSE;
    const uint8_t* p = stream->data + stream->position;
    info->type = ReadU32LE(p + 0);
    info->length = ReadU32LE(p + 4);
    const uint32_t libId = ReadU32LE(p + 8);
    info->version = ((libId >> 14) & 0x3FF00u) + 0x30000u;
    info->buildNum = libId & 0xFFFFu;
    info->isComplex = rwTRUE;
    stream->position += 12;
    return rwTRUE;
}

RwBool RwStreamFindChunk(RwStream* stream, RwUInt32 type, RwUInt32* lengthOut, RwUInt32* versionOut) {
    if (!stream || !stream->data) return rwFALSE;
    while (stream->position + 12 <= stream->size) {
        RwChunkHeaderInfo info{};
        if (!RwStreamReadChunkHeaderInfo(stream, &info)) return rwFALSE;
        if (info.type == type) {
            if (lengthOut) *lengthOut = info.length;
            if (versionOut) *versionOut = info.version;
            return rwTRUE;
        }
        if (info.length > stream->size - stream->position) return rwFALSE;
        stream->position += info.length;
    }
    return rwFALSE;
}

// Frame
RwFrame* RwFrameCreate(void) {
    auto* f = new RwFrame{};
    RwMatrixSetIdentity(&f->modelling);
    RwMatrixSetIdentity(&f->ltm);
    return f;
}
RwBool RwFrameDestroy(RwFrame* frame) {
    delete frame;
    return rwTRUE;
}
RwMatrix* RwFrameGetMatrix(RwFrame* frame) { return frame ? &frame->modelling : nullptr; }
RwMatrix* RwFrameGetLTM(RwFrame* frame) {
    if (!frame) return nullptr;
    RwFrameUpdateObjects(RwFrameGetRoot(frame));
    return &frame->ltm;
}
RwFrame* RwFrameGetRoot(const RwFrame* frame) {
    if (!frame) return nullptr;
    const RwFrame* r = frame;
    while (r->parent) r = r->parent;
    return const_cast<RwFrame*>(r);
}
RwFrame* RwFrameSetIdentity(RwFrame* frame) {
    if (!frame) return nullptr;
    RwMatrixSetIdentity(&frame->modelling);
    RwMatrixSetIdentity(&frame->ltm);
    return frame;
}
RwFrame* RwFrameTransform(RwFrame* frame, const RwMatrix* transform, RwOpCombineType combine) {
    if (!frame || !transform) return frame;
    RwMatrixTransform(&frame->modelling, transform, combine);
    return frame;
}
RwFrame* RwFrameRotate(RwFrame* frame, const RwV3d* axis, RwReal angle, RwOpCombineType combine) {
    if (!frame || !axis) return frame;
    RwMatrixRotate(&frame->modelling, axis, angle, combine);
    return frame;
}
RwFrame* RwFrameUpdateObjects(RwFrame* frame) {
    if (!frame) return nullptr;
    UpdateFrameLtmRecursive(frame, frame->parent ? &frame->parent->ltm : nullptr);
    return frame;
}
RwFrame* RwFrameForAllChildren(RwFrame* frame, RwFrameCallBack callBack, void* data) {
    if (!frame || !callBack) return frame;
    for (RwFrame* c = frame->child; c; c = c->next) {
        if (!callBack(c, data)) break;
    }
    return frame;
}
RwFrame* RwFrameAddChild(RwFrame* parent, RwFrame* child) {
    if (!parent || !child) return parent;
    child->parent = parent;
    child->next = parent->child;
    parent->child = child;
    return parent;
}

// Raster / Texture / TexDictionary
RwRaster* RwRasterCreate(RwInt32 width, RwInt32 height, RwInt32 depth, RwInt32 flags) {
    auto* r = new RwRaster{};
    r->width = width;
    r->height = height;
    r->depth = depth > 0 ? depth : 32;
    r->stride = width * 4;
    r->type = flags & rwRASTERTYPEMASK;
    r->format = flags & rwRASTERFORMATPIXELFORMATMASK;
    if (width > 0 && height > 0 && r->type != rwRASTERTYPECAMERA && r->type != rwRASTERTYPEZBUFFER) {
        r->pixels = static_cast<RwUInt8*>(std::calloc(static_cast<std::size_t>(width * height * 4), 1));
    }
    return r;
}

RwBool RwRasterDestroy(RwRaster* raster) {
    if (!raster) return rwFALSE;
    if (raster->gpuHandle && g_backend) {
        g_backend->DestroyTexture(raster->gpuHandle);
    }
    std::free(raster->pixels);
    delete raster;
    return rwTRUE;
}

RwInt32 RwRasterGetWidth(const RwRaster* raster) { return raster ? raster->width : 0; }
RwInt32 RwRasterGetHeight(const RwRaster* raster) { return raster ? raster->height : 0; }

RwUInt8* RwRasterLock(RwRaster* raster, RwUInt8, RwInt32) {
    if (!raster) return nullptr;
    if (!raster->pixels && raster->width > 0 && raster->height > 0) {
        raster->pixels = static_cast<RwUInt8*>(std::calloc(static_cast<std::size_t>(raster->width * raster->height * 4), 1));
    }
    raster->locked = true;
    return raster->pixels;
}

RwRaster* RwRasterUnlock(RwRaster* raster) {
    if (!raster) return nullptr;
    raster->locked = false;
    if (raster->pixels && raster->width > 0 && raster->height > 0 && g_backend) {
        if (!raster->gpuHandle) {
            opennexus::TextureDesc td;
            td.width = raster->width;
            td.height = raster->height;
            td.rgbaPixels.assign(raster->pixels, raster->pixels + static_cast<std::size_t>(raster->width * raster->height * 4));
            raster->gpuHandle = g_backend->CreateTexture(td);
        } else {
            g_backend->UpdateTextureRGBA(raster->gpuHandle, raster->width, raster->height, raster->pixels);
        }
    }
    return raster;
}

RwTexture* RwTextureCreate(RwRaster* raster) {
    auto* t = new RwTexture{};
    t->raster = raster;
    return t;
}
RwBool RwTextureDestroy(RwTexture* texture) {
    if (!texture) return rwFALSE;
    if (texture->raster) RwRasterDestroy(texture->raster);
    delete texture;
    return rwTRUE;
}
RwRaster* RwTextureGetRaster(const RwTexture* texture) { return texture ? texture->raster : nullptr; }
const RwChar* RwTextureGetName(const RwTexture* texture) { return texture ? texture->name : ""; }
RwTexture* RwTextureSetName(RwTexture* texture, const RwChar* name) {
    if (!texture || !name) return texture;
    std::strncpy(texture->name, name, sizeof(texture->name) - 1);
    texture->name[sizeof(texture->name) - 1] = '\0';
    return texture;
}

bool OnxRwCompat_ExtractChunk(RwStream* stream, RwUInt32 expectedType1, RwUInt32 expectedType2, const RwUInt8*& outData, RwUInt32& outSize) {
    outData = nullptr;
    outSize = 0;
    if (!stream || !stream->data) return false;

    auto matches = [&](RwUInt32 t) {
        return t == expectedType1 || (expectedType2 != 0 && t == expectedType2);
    };

    // Case 1: Caller already invoked RwStreamFindChunk / RwStreamReadChunkHeaderInfo,
    // advancing stream->position 12 bytes past the chunk header.
    if (stream->position >= 12 && stream->position <= stream->size) {
        const RwUInt32 hdrPos = stream->position - 12;
        const RwUInt32 hdrType = ReadU32LE(stream->data + hdrPos);
        const RwUInt32 hdrLen = ReadU32LE(stream->data + hdrPos + 4);
        if (matches(hdrType)) {
            const RwUInt32 endPos = (hdrLen <= stream->size - stream->position)
                ? (stream->position + hdrLen)
                : stream->size;
            outData = stream->data + hdrPos;
            outSize = endPos - hdrPos;
            stream->position = endPos;
            return true;
        }
    }

    // Case 2: stream->position sits at the start of the 12-byte chunk header.
    if (stream->position + 12 <= stream->size) {
        const RwUInt32 hdrType = ReadU32LE(stream->data + stream->position);
        const RwUInt32 hdrLen = ReadU32LE(stream->data + stream->position + 4);
        if (matches(hdrType)) {
            const RwUInt32 availPayload = stream->size - (stream->position + 12);
            const RwUInt32 endPos = (hdrLen <= availPayload)
                ? (stream->position + 12 + hdrLen)
                : stream->size;
            outData = stream->data + stream->position;
            outSize = endPos - stream->position;
            stream->position = endPos;
            return true;
        }
    }

    // Fallback: return remaining slice.
    if (stream->position < stream->size) {
        outData = stream->data + stream->position;
        outSize = stream->size - stream->position;
        stream->position = stream->size;
        return true;
    }
    return false;
}

RwTexDictionary* RwTexDictionaryCreate(void) {
    auto* dict = new RwTexDictionary{};
    g_allTexDicts.push_back(dict);
    return dict;
}
RwBool RwTexDictionaryDestroy(RwTexDictionary* dict) {
    if (!dict) return rwFALSE;
    if (g_currentTexDict == dict) g_currentTexDict = nullptr;
    g_allTexDicts.erase(std::remove(g_allTexDicts.begin(), g_allTexDicts.end(), dict), g_allTexDicts.end());
    for (RwInt32 i = 0; i < dict->count; ++i) {
        if (dict->textures[i]) {
            dict->textures[i]->dict = nullptr;
            RwTextureDestroy(dict->textures[i]);
        }
    }
    std::free(dict->textures);
    delete dict;
    return rwTRUE;
}
RwTexDictionary* RwTexDictionarySetCurrent(RwTexDictionary* dict) {
    g_currentTexDict = dict;
    return dict;
}
RwTexDictionary* RwTexDictionaryGetCurrent(void) { return g_currentTexDict; }

RwTexture* RwTexDictionaryAddTexture(RwTexDictionary* dict, RwTexture* texture) {
    if (!dict || !texture) return texture;
    if (texture->dict == dict) return texture;

    // Detach from previous owner dictionary to prevent double-free / dangling pointers.
    if (texture->dict) {
        RwTexDictionary* prev = texture->dict;
        for (RwInt32 i = 0; i < prev->count; ++i) {
            if (prev->textures[i] == texture) {
                for (RwInt32 j = i; j + 1 < prev->count; ++j) {
                    prev->textures[j] = prev->textures[j + 1];
                }
                prev->textures[--prev->count] = nullptr;
                break;
            }
        }
        texture->dict = nullptr;
    }

    if (dict->count >= dict->capacity) {
        const RwInt32 newCap = dict->capacity > 0 ? dict->capacity * 2 : 16;
        void* p = std::realloc(dict->textures, static_cast<std::size_t>(newCap) * sizeof(RwTexture*));
        if (!p) return texture;
        dict->textures = static_cast<RwTexture**>(p);
        dict->capacity = newCap;
    }
    dict->textures[dict->count++] = texture;
    texture->dict = dict;
    return texture;
}

RwTexture* RwTexDictionaryFindNamedTexture(RwTexDictionary* dict, const RwChar* name) {
    if (!dict || !name || !name[0]) return nullptr;
    for (RwInt32 i = 0; i < dict->count; ++i) {
        if (dict->textures[i] && StrEqI(dict->textures[i]->name, name)) {
            return dict->textures[i];
        }
    }
    return nullptr;
}

RwTexture* OnxRwCompat_FindTextureAnyDict(const RwChar* name) {
    if (!name || !name[0]) return nullptr;
    if (g_currentTexDict) {
        if (RwTexture* t = RwTexDictionaryFindNamedTexture(g_currentTexDict, name)) {
            return t;
        }
    }
    for (auto it = g_allTexDicts.rbegin(); it != g_allTexDicts.rend(); ++it) {
        if (*it == g_currentTexDict) continue;
        if (RwTexture* t = RwTexDictionaryFindNamedTexture(*it, name)) {
            return t;
        }
    }
    return nullptr;
}

const RwTexDictionary* RwTexDictionaryForAllTextures(const RwTexDictionary* dict, RwTextureCallBack fpCallBack, void* pData) {
    if (!dict || !fpCallBack || dict->count <= 0) return dict;
    std::vector<RwTexture*> snapshot(dict->textures, dict->textures + dict->count);
    for (RwTexture* tex : snapshot) {
        if (!fpCallBack(tex, pData)) break;
    }
    return dict;
}

RwTexDictionary* RtPITexDictionaryStreamRead(RwStream* stream) {
    const RwUInt8* ptr = nullptr;
    RwUInt32 len = 0;
    if (!OnxRwCompat_ExtractChunk(stream, rwID_PITEXDICTIONARY, rwID_TEXDICTIONARY, ptr, len)) return nullptr;
    std::vector<uint8_t> chunk(ptr, ptr + len);
    std::vector<opennexus::DecodedTexture> decoded;
    std::string err;
    RwTexDictionary* dict = RwTexDictionaryCreate();
    if (opennexus::RwTextureToPng::DecodePITexDictionary(chunk, decoded, err)) {
        for (const auto& dt : decoded) {
            RwRaster* r = RwRasterCreate(dt.width, dt.height, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
            if (r->pixels && dt.rgbaPixels.size() == static_cast<std::size_t>(dt.width * dt.height * 4)) {
                std::memcpy(r->pixels, dt.rgbaPixels.data(), dt.rgbaPixels.size());
                RwRasterUnlock(r);
            }
            RwTexture* t = RwTextureCreate(r);
            RwTextureSetName(t, dt.name.c_str());
            std::strncpy(t->mask, dt.maskName.c_str(), sizeof(t->mask) - 1);
            t->filterAddressing = dt.filterFlags;
            RwTexDictionaryAddTexture(dict, t);
        }
    }
    return dict;
}

RwTexDictionary* RwTexDictionaryStreamRead(RwStream* stream) {
    return RtPITexDictionaryStreamRead(stream);
}

// Camera
RwCamera* RwCameraCreate(void) {
    auto* c = new RwCamera{};
    RwMatrixSetIdentity(&c->viewMatrix);
    return c;
}
RwBool RwCameraDestroy(RwCamera* camera) {
    if (g_currentCamera == camera) g_currentCamera = nullptr;
    delete camera;
    return rwTRUE;
}
RwCamera* RwCameraClone(RwCamera* camera) {
    if (!camera) return nullptr;
    auto* copy = new RwCamera(*camera);
    return copy;
}
RwCamera* RwCameraBeginUpdate(RwCamera* camera) {
    g_currentCamera = camera;
    if (camera && g_backend) {
        // Compute view & perspective projection matrices from RwCamera
        float view[16]{};
        if (camera->frame) {
            RwMatrix ltm = *RwFrameGetLTM(camera->frame);
            RwMatrix inv{};
            RwMatrixInvert(&inv, &ltm);
            RwMatrixToColMajor(view, &inv);
            // Convert RenderWare (+Z forward) camera space to OpenGL (-Z forward).
            view[2]  = -view[2];
            view[6]  = -view[6];
            view[10] = -view[10];
            view[14] = -view[14];
            // Sync RwCamera viewMatrix
            camera->viewMatrix = inv;
        } else {
            RwMatrixToColMajor(view, nullptr);
        }

        const float n = camera->nearPlane > 0.01f ? camera->nearPlane : 0.1f;
        const float f = camera->farPlane > n ? camera->farPlane : 100.0f;
        const float vw = camera->viewWindow.x > 0.01f ? camera->viewWindow.x : 0.5f;
        const float vh = camera->viewWindow.y > 0.01f ? camera->viewWindow.y : 0.5f;

        float proj[16]{};
        proj[0]  = 1.0f / vw;
        proj[5]  = 1.0f / vh;
        proj[10] = -(f + n) / (f - n);
        proj[11] = -1.0f;
        proj[14] = -(2.0f * f * n) / (f - n);

        opennexus::CameraState cs{};
        MulMat4(cs.viewProj, proj, view);
        if (camera->frame) {
            cs.eyePos[0] = camera->frame->ltm.pos.x;
            cs.eyePos[1] = camera->frame->ltm.pos.y;
            cs.eyePos[2] = camera->frame->ltm.pos.z;
        }
        g_backend->SetCameraMatrices(cs);
    }
    return camera;
}
RwCamera* RwCameraEndUpdate(RwCamera* camera) {
    if (camera && camera->endUpdate) {
        auto fn = reinterpret_cast<RwCameraEndUpdateFunc>(camera->endUpdate);
        return fn(camera);
    }
    return camera;
}
RwCamera* RwCameraClear(RwCamera* camera, RwRGBA* colour, RwInt32 clearMode) {
    if (g_backend) {
        float rgba[4] = {0.08f, 0.10f, 0.14f, 1.0f};
        if (colour) {
            rgba[0] = colour->red / 255.0f;
            rgba[1] = colour->green / 255.0f;
            rgba[2] = colour->blue / 255.0f;
            rgba[3] = colour->alpha / 255.0f;
        }
        g_backend->ClearBuffers((clearMode & rwCAMERACLEARIMAGE) != 0,
                                (clearMode & rwCAMERACLEARZ) != 0,
                                rgba);
    }
    return camera;
}
RwCamera* RwCameraShowRaster(RwCamera* camera, void*, RwUInt32) {
    if (g_backend) {
        g_backend->EndFrame();
    }
    return camera;
}
RwCamera* RwCameraGetCurrentCamera(void) { return g_currentCamera; }
RwCamera* RwCameraSetFrame(RwCamera* camera, RwFrame* frame) { if (camera) camera->frame = frame; return camera; }
RwFrame*  RwCameraGetFrame(const RwCamera* camera) { return camera ? camera->frame : nullptr; }
RwCamera* RwCameraSetRaster(RwCamera* camera, RwRaster* raster) { if (camera) camera->frameBuffer = raster; return camera; }
RwRaster* RwCameraGetRaster(const RwCamera* camera) { return camera ? camera->frameBuffer : nullptr; }
RwCamera* RwCameraSetZRaster(RwCamera* camera, RwRaster* zRaster) { if (camera) camera->zBuffer = zRaster; return camera; }
RwRaster* RwCameraGetZRaster(const RwCamera* camera) { return camera ? camera->zBuffer : nullptr; }
RwCamera* RwCameraSetViewWindow(RwCamera* camera, const RwV2d* vw) {
    if (camera && vw) {
        camera->viewWindow = *vw;
        camera->recipViewWindow.x = vw->x != 0.0f ? 1.0f / vw->x : 1.0f;
        camera->recipViewWindow.y = vw->y != 0.0f ? 1.0f / vw->y : 1.0f;
    }
    return camera;
}
const RwV2d* RwCameraGetViewWindow(const RwCamera* camera) { return camera ? &camera->viewWindow : nullptr; }
RwCamera* RwCameraSetNearClipPlane(RwCamera* camera, RwReal n) { if (camera) camera->nearPlane = n; return camera; }
RwReal    RwCameraGetNearClipPlane(const RwCamera* camera) { return camera ? camera->nearPlane : 0.1f; }
RwCamera* RwCameraSetFarClipPlane(RwCamera* camera, RwReal f) { if (camera) camera->farPlane = f; return camera; }
RwReal    RwCameraGetFarClipPlane(const RwCamera* camera) { return camera ? camera->farPlane : 100.0f; }
RwCamera* RwCameraSetFogDistance(RwCamera* camera, RwReal fd) { if (camera) camera->fogPlane = fd; return camera; }
RwMatrix* RwCameraGetViewMatrix(RwCamera* camera) { return camera ? &camera->viewMatrix : nullptr; }
RpWorld*  RwCameraGetWorld(const RwCamera* camera) { return camera ? camera->world : nullptr; }
RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera*, const RwSphere*) { return rwSPHEREINSIDE; }

// RenderState
RwBool RwRenderStateSet(RwRenderState state, void* value) {
    const auto idx = static_cast<std::size_t>(state);
    if (idx < 64) {
        g_renderStates[idx] = static_cast<RwUInt32>(reinterpret_cast<uintptr_t>(value));
    }
    switch (state) {
    case rwRENDERSTATETEXTURERASTER:
        g_boundRaster = static_cast<RwRaster*>(value);
        g_boundTexture = nullptr;
        break;
    case rwRENDERSTATEZTESTENABLE:
        g_pipeState.depthTest = (value != nullptr);
        break;
    case rwRENDERSTATEZWRITEENABLE:
        g_pipeState.depthWrite = (value != nullptr);
        break;
    case rwRENDERSTATEVERTEXALPHAENABLE:
        g_pipeState.blend = (value != nullptr);
        break;
    case rwRENDERSTATESRCBLEND:
        g_pipeState.srcBlend = RwBlendToGl(static_cast<RwBlendFunction>(reinterpret_cast<uintptr_t>(value)));
        break;
    case rwRENDERSTATEDESTBLEND:
        g_pipeState.dstBlend = RwBlendToGl(static_cast<RwBlendFunction>(reinterpret_cast<uintptr_t>(value)));
        break;
    case rwRENDERSTATECULLMODE:
        g_pipeState.cullBack = (static_cast<RwCullMode>(reinterpret_cast<uintptr_t>(value)) == rwCULLMODECULLBACK);
        break;
    case rwRENDERSTATEALPHATESTFUNCTIONREF:
        g_pipeState.alphaRef = static_cast<float>(reinterpret_cast<uintptr_t>(value)) / 255.0f;
        g_pipeState.alphaTest = (g_pipeState.alphaRef > 0.0f);
        break;
    default:
        break;
    }
    if (g_backend) g_backend->SetPipelineState(g_pipeState);
    return rwTRUE;
}

RwBool RwRenderStateGet(RwRenderState state, void* value) {
    if (!value) return rwFALSE;
    const auto idx = static_cast<std::size_t>(state);
    if (state == rwRENDERSTATETEXTURERASTER) {
        *static_cast<RwRaster**>(value) = g_boundRaster;
        return rwTRUE;
    }
    if (idx < 64) {
        *static_cast<RwUInt32*>(value) = g_renderStates[idx];
        return rwTRUE;
    }
    return rwFALSE;
}

// Immediate 2D/3D
RwReal RwIm2DGetNearScreenZ(void) { return 0.0f; }
RwReal RwIm2DGetFarScreenZ(void)  { return 1.0f; }

RwBool RwIm2DRenderPrimitive(RwPrimitiveType primType, RwIm2DVertex* vertices, RwInt32 numVertices) {
    if (!g_backend || !vertices || numVertices <= 0) return rwFALSE;
    std::vector<opennexus::Im2DVertex> out(static_cast<std::size_t>(numVertices));
    for (RwInt32 i = 0; i < numVertices; ++i) {
        const auto& v = vertices[i];
        auto& o = out[static_cast<std::size_t>(i)];
        o.x = v.x; o.y = v.y; o.z = v.z;
        o.u = v.u; o.v = v.v;
        o.r = static_cast<float>((v.emissiveColor >>  0) & 0xFF) / 255.0f;
        o.g = static_cast<float>((v.emissiveColor >>  8) & 0xFF) / 255.0f;
        o.b = static_cast<float>((v.emissiveColor >> 16) & 0xFF) / 255.0f;
        o.a = static_cast<float>((v.emissiveColor >> 24) & 0xFF) / 255.0f;
    }
    opennexus::TextureHandle tex = EnsureRasterGpuHandle(g_boundRaster);
    g_backend->DrawIm2D(ToPrimType(primType), out.data(), static_cast<uint32_t>(out.size()), nullptr, 0, tex);
    return rwTRUE;
}

void* RwIm3DTransform(RwIm3DVertex* pVerts, RwUInt32 numVerts, RwMatrix* ltm, RwUInt32) {
    if (!pVerts || numVerts == 0) return nullptr;
    g_im3dVerts.resize(numVerts);
    for (RwUInt32 i = 0; i < numVerts; ++i) {
        const auto& v = pVerts[i];
        auto& o = g_im3dVerts[i];
        o.x = v.objVertex.x; o.y = v.objVertex.y; o.z = v.objVertex.z;
        o.u = v.u; o.v = v.v;
        o.r = static_cast<float>((v.color >>  0) & 0xFF) / 255.0f;
        o.g = static_cast<float>((v.color >>  8) & 0xFF) / 255.0f;
        o.b = static_cast<float>((v.color >> 16) & 0xFF) / 255.0f;
        o.a = static_cast<float>((v.color >> 24) & 0xFF) / 255.0f;
    }
    RwMatrixToColMajor(g_im3dModel, ltm);
    return g_im3dVerts.data();
}

RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType) {
    if (!g_backend || g_im3dVerts.empty()) return rwFALSE;
    opennexus::TextureHandle tex = EnsureRasterGpuHandle(g_boundRaster);
    g_backend->DrawIm3D(ToPrimType(primType), g_im3dVerts.data(), static_cast<uint32_t>(g_im3dVerts.size()), nullptr, 0, g_im3dModel, tex);
    return rwTRUE;
}

RwBool RwIm3DRenderIndexedPrimitive(RwPrimitiveType primType, RwImVertexIndex* indices, RwInt32 numIndices) {
    if (!g_backend || g_im3dVerts.empty() || !indices || numIndices <= 0) return rwFALSE;
    opennexus::TextureHandle tex = EnsureRasterGpuHandle(g_boundRaster);
    g_backend->DrawIm3D(ToPrimType(primType), g_im3dVerts.data(), static_cast<uint32_t>(g_im3dVerts.size()), indices, static_cast<uint32_t>(numIndices), g_im3dModel, tex);
    return rwTRUE;
}

RwBool RwIm3DEnd(void) {
    g_im3dVerts.clear();
    return rwTRUE;
}

// Tool helpers
RwBool RtIntersectionLineTriangle(const RwV3d* lineStart, const RwV3d* lineDelta,
                                  const RwV3d* v0, const RwV3d* v1, const RwV3d* v2, RwReal* distance) {
    if (!lineStart || !lineDelta || !v0 || !v1 || !v2) return rwFALSE;
    auto sub = [](const RwV3d& a, const RwV3d& b) -> RwV3d { return {a.x - b.x, a.y - b.y, a.z - b.z}; };
    auto cross = [](const RwV3d& a, const RwV3d& b) -> RwV3d {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    };
    auto dot = [](const RwV3d& a, const RwV3d& b) -> float { return a.x * b.x + a.y * b.y + a.z * b.z; };
    const RwV3d e1 = sub(*v1, *v0);
    const RwV3d e2 = sub(*v2, *v0);
    const RwV3d h = cross(*lineDelta, e2);
    const float a = dot(e1, h);
    if (std::fabs(a) < 1e-6f) return rwFALSE;
    const float f = 1.0f / a;
    const RwV3d s = sub(*lineStart, *v0);
    const float u = f * dot(s, h);
    if (u < 0.0f || u > 1.0f) return rwFALSE;
    const RwV3d q = cross(s, e1);
    const float v = f * dot(*lineDelta, q);
    if (v < 0.0f || u + v > 1.0f) return rwFALSE;
    const float t = f * dot(e2, q);
    if (t >= 0.0f && t <= 1.0f) {
        if (distance) *distance = t;
        return rwTRUE;
    }
    return rwFALSE;
}

RwImage* RtPNGImageRead(const RwChar*) { return nullptr; }
RwImage* RtBMPImageRead(const RwChar*) { return nullptr; }

RwBool RtCharsetOpen(void) { return rwTRUE; }
void RtCharsetClose(void) {}
RtCharset* RtCharsetCreate(const RwRGBA* fg, const RwRGBA* bg) {
    auto* cs = new RtCharset{};
    if (fg) cs->foreground = *fg;
    if (bg) cs->background = *bg;
    return cs;
}
RwBool RtCharsetDestroy(RtCharset* charset) { delete charset; return rwTRUE; }
RtCharset* RtCharsetSetColors(RtCharset* charset, const RwRGBA* fg, const RwRGBA* bg) {
    if (charset && fg) charset->foreground = *fg;
    if (charset && bg) charset->background = *bg;
    return charset;
}
RtCharset* RtCharsetPrint(RtCharset* charset, const RwChar*, RwInt32, RwInt32) { return charset; }

RwBool RtFSManagerOpen(RwInt32) { return rwTRUE; }
void RtFSManagerClose(void) {}
RwBool RtFSManagerRegister(RtFileSystem* fs) { if (!g_defaultFs) g_defaultFs = fs; return rwTRUE; }
void RtFSManagerUnregister(RtFileSystem* fs) { if (g_defaultFs == fs) g_defaultFs = nullptr; }
RwBool RtFSManagerSetDefaultFileSystem(RtFileSystem* fs) { g_defaultFs = fs; return rwTRUE; }
RtFile* RtFSManagerFOpen(const RwChar*, RwInt32) { return nullptr; }
RtInt64 RtFileSystemGetFileSize(const RwChar* filename) {
    RtInt64 res{};
    if (!filename) return res;
    if (FILE* f = std::fopen(filename, "rb")) {
        std::fseek(f, 0, SEEK_END);
        res.value = static_cast<int64_t>(std::ftell(f));
        std::fclose(f);
    }
    return res;
}
