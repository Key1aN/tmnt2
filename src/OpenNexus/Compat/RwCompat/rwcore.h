#pragma once

// 64-bit OpenNexus RenderWare Core compatibility shim.
// Reuses Compat/RwMathTypes.hpp for canonical math/color types and adds all
// RW core runtime handles, enums, vertex setters, and function declarations.

#include "Compat/RwMathTypes.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

#ifndef rwTRUE
#define rwTRUE 1
#endif
#ifndef rwFALSE
#define rwFALSE 0
#endif

#ifndef rwPI
#define rwPI 3.14159265358979323846f
#endif

#ifndef RWRGBALONG
#define RWRGBALONG(r, g, b, a) \
    ((static_cast<RwUInt32>(a) << 24) | (static_cast<RwUInt32>(r) << 16) | \
     (static_cast<RwUInt32>(g) << 8)  | static_cast<RwUInt32>(b))
#endif

struct RwImage;
using RwStandardFunc = RwBool (*)(void* pOut, void* pInOut, RwInt32 nI);
constexpr int rwSTANDARDCAMERAENDUPDATE = 0;
constexpr int rwSTANDARDCOUNT = 1;
struct OnxRwSrcGlobalStub {
    RwCamera*      curCamera = nullptr;
    RwStandardFunc stdFunc[16]{};
};
inline RwBool OnxNoopStdFunc(void*, void*, RwInt32) { return rwTRUE; }
inline OnxRwSrcGlobalStub& OnxGetRwSrcGlobal() {
    static OnxRwSrcGlobalStub g;
    if (!g.stdFunc[rwSTANDARDCAMERAENDUPDATE]) {
        g.stdFunc[rwSTANDARDCAMERAENDUPDATE] = &OnxNoopStdFunc;
    }
    return g;
}
#ifndef RWSRCGLOBAL
#define RWSRCGLOBAL(var) (OnxGetRwSrcGlobal().var)
#endif

#ifndef RW_CALL
#define RW_CALL
#endif

#ifndef rwTEXTUREADDRESS_DEFINED
#define rwTEXTUREADDRESS_DEFINED
#endif

using RwInt64 = int64_t;
using RwUInt64 = uint64_t;
using RwImVertexIndex = RwUInt16;
using RwFixed = RwInt32;

// Macro-style helpers used across legacy TMNT2 code
#ifndef RwRGBARealFromRwRGBA
inline void RwRGBARealFromRwRGBA(RwRGBAReal* out, const RwRGBA* in) {
    if (!out || !in) return;
    out->red   = static_cast<RwReal>(in->red)   / 255.0f;
    out->green = static_cast<RwReal>(in->green) / 255.0f;
    out->blue  = static_cast<RwReal>(in->blue)  / 255.0f;
    out->alpha = static_cast<RwReal>(in->alpha) / 255.0f;
}
#endif

#ifndef RwRGBAFromRwRGBAReal
inline void RwRGBAFromRwRGBAReal(RwRGBA* out, const RwRGBAReal* in) {
    if (!out || !in) return;
    auto clampU8 = [](float v) -> RwUInt8 {
        if (v <= 0.0f) return 0;
        if (v >= 1.0f) return 255;
        return static_cast<RwUInt8>(v * 255.0f + 0.5f);
    };
    out->red   = clampU8(in->red);
    out->green = clampU8(in->green);
    out->blue  = clampU8(in->blue);
    out->alpha = clampU8(in->alpha);
}
#endif

// RW chunk IDs
enum RwCorePluginID {
    rwID_NAOBJECT         = 0x00,
    rwID_STRUCT           = 0x01,
    rwID_STRING           = 0x02,
    rwID_EXTENSION        = 0x03,
    rwID_CAMERA           = 0x05,
    rwID_TEXTURE          = 0x06,
    rwID_MATERIAL         = 0x07,
    rwID_MATLIST          = 0x08,
    rwID_ATOMICSECT       = 0x09,
    rwID_PLANESECT        = 0x0A,
    rwID_WORLD            = 0x0B,
    rwID_SPLINE           = 0x0C,
    rwID_MATRIX           = 0x0D,
    rwID_FRAMELIST        = 0x0E,
    rwID_GEOMETRY         = 0x0F,
    rwID_CLUMP            = 0x10,
    rwID_LIGHT            = 0x12,
    rwID_UNICODESTRING    = 0x13,
    rwID_ATOMIC           = 0x14,
    rwID_TEXTURENATIVE    = 0x15,
    rwID_TEXDICTIONARY    = 0x16,
    rwID_ANIMDATABASE     = 0x17,
    rwID_IMAGE            = 0x18,
    rwID_SKINANIMATION    = 0x19,
    rwID_GEOMETRYLIST     = 0x1A,
    rwID_ANIMANIMATION    = 0x1B,
    rwID_HANIMANIMATION   = 0x1B,
    rwID_PITEXDICTIONARY  = 0x23,
    rwID_HANIMPLUGIN      = 0x011E,
    rwID_SKINPLUGIN       = 0x0116,
    rwID_MATFXPLUGIN      = 0x0120,
    rwID_TOONPLUGIN       = 0x0127,
    rwID_UVANIMDICT       = 0x012D,
    rwID_2DMAESTRO        = 0x01B1,
};

// Memory hint durations
enum RwMemoryHintDuration {
    rwMEMHINTDUR_NA       = 0,
    rwMEMHINTDUR_FUNCTION = 1,
    rwMEMHINTDUR_FRAME    = 2,
    rwMEMHINTDUR_EVENT    = 3,
    rwMEMHINTDUR_GLOBAL   = 4
};

// Matrix flags
enum RwMatrixFlag {
    rwMATRIXTYPENORMAL      = 0x00000001,
    rwMATRIXTYPEORTHOGONAL  = 0x00000002,
    rwMATRIXTYPEORTHONORMAL = 0x00000003,
    rwMATRIXTYPEMASK        = 0x00000003,
    rwMATRIXINTERNALIDENTITY = 0x00020000
};

#ifndef rwMatrixSetFlags
#define rwMatrixSetFlags(m, flagsArg) ((m)->flags = (flagsArg))
#endif

// Render states
enum RwRenderState {
    rwRENDERSTATENARENDERSTATE = 0,
    rwRENDERSTATETEXTURERASTER,
    rwRENDERSTATETEXTUREADDRESS,
    rwRENDERSTATETEXTUREADDRESSU,
    rwRENDERSTATETEXTUREADDRESSV,
    rwRENDERSTATETEXTUREPERSPECTIVE,
    rwRENDERSTATEZTESTENABLE,
    rwRENDERSTATESHADEMODE,
    rwRENDERSTATEZWRITEENABLE,
    rwRENDERSTATETEXTUREFILTER,
    rwRENDERSTATESRCBLEND,
    rwRENDERSTATEDESTBLEND,
    rwRENDERSTATEVERTEXALPHAENABLE,
    rwRENDERSTATEBORDERCOLOR,
    rwRENDERSTATEFOGENABLE,
    rwRENDERSTATEFOGCOLOR,
    rwRENDERSTATEFOGTYPE,
    rwRENDERSTATEFOGDENSITY,
    rwRENDERSTATECULLMODE = 20,
    rwRENDERSTATESTENCILENABLE,
    rwRENDERSTATESTENCILFAIL,
    rwRENDERSTATESTENCILZFAIL,
    rwRENDERSTATESTENCILPASS,
    rwRENDERSTATESTENCILFUNCTION,
    rwRENDERSTATESTENCILFUNCTIONREF,
    rwRENDERSTATESTENCILFUNCTIONMASK,
    rwRENDERSTATESTENCILFUNCTIONWRITEMASK,
    rwRENDERSTATEALPHATESTFUNCTION,
    rwRENDERSTATEALPHATESTFUNCTIONREF,
    rwRENDERSTATEFORCEENUMSIZEINT = 0x7FFFFFFF
};

enum RwBlendFunction {
    rwBLENDNABLEND = 0,
    rwBLENDZERO,
    rwBLENDONE,
    rwBLENDSRCCOLOR,
    rwBLENDINVSRCCOLOR,
    rwBLENDSRCALPHA,
    rwBLENDINVSRCALPHA,
    rwBLENDDESTALPHA,
    rwBLENDINVDESTALPHA,
    rwBLENDDESTCOLOR,
    rwBLENDINVDESTCOLOR,
    rwBLENDSRCALPHASAT
};

enum RwCullMode {
    rwCULLMODENACULLMODE = 0,
    rwCULLMODECULLNONE,
    rwCULLMODECULLBACK,
    rwCULLMODECULLFRONT
};

enum RwTextureAddressMode {
    rwTEXTUREADDRESSNATEXTUREADDRESS = 0,
    rwTEXTUREADDRESSWRAP,
    rwTEXTUREADDRESSMIRROR,
    rwTEXTUREADDRESSCLAMP,
    rwTEXTUREADDRESSBORDER
};

enum RwTextureFilterMode {
    rwFILTERNAFILTERMODE = 0,
    rwFILTERNEAREST,
    rwFILTERLINEAR,
    rwFILTERMIPNEAREST,
    rwFILTERMIPLINEAR,
    rwFILTERLINEARMIPNEAREST,
    rwFILTERLINEARMIPLINEAR
};

enum RwShadeMode {
    rwSHADEMODENASHADEMODE = 0,
    rwSHADEMODEFLAT,
    rwSHADEMODEGOURAUD
};

enum RwFogType {
    rwFOGTYPENAFOGTYPE = 0,
    rwFOGTYPELINEAR,
    rwFOGTYPEEXPONENTIAL,
    rwFOGTYPEEXPONENTIAL2
};

enum RwAlphaTestFunction {
    rwALPHATESTFUNCTIONNA = 0,
    rwALPHATESTFUNCTIONNEVER,
    rwALPHATESTFUNCTIONLESS,
    rwALPHATESTFUNCTIONEQUAL,
    rwALPHATESTFUNCTIONLESSEQUAL,
    rwALPHATESTFUNCTIONGREATER,
    rwALPHATESTFUNCTIONNOTEQUAL,
    rwALPHATESTFUNCTIONGREATEREQUAL,
    rwALPHATESTFUNCTIONALWAYS
};

enum RwStencilOperation {
    rwSTENCILOPERATIONKEEP = 0,
    rwSTENCILOPERATIONZERO,
    rwSTENCILOPERATIONREPLACE,
    rwSTENCILOPERATIONINCRSAT,
    rwSTENCILOPERATIONDECRSAT,
    rwSTENCILOPERATIONINVERT,
    rwSTENCILOPERATIONINCR,
    rwSTENCILOPERATIONDECR
};

enum RwStencilFunction {
    rwSTENCILFUNCTIONNEVER = 0,
    rwSTENCILFUNCTIONLESS,
    rwSTENCILFUNCTIONEQUAL,
    rwSTENCILFUNCTIONLESSEQUAL,
    rwSTENCILFUNCTIONGREATER,
    rwSTENCILFUNCTIONNOTEQUAL,
    rwSTENCILFUNCTIONGREATEREQUAL,
    rwSTENCILFUNCTIONALWAYS
};

enum RwPrimitiveType {
    rwPRIMTYPENAPRIMTYPE = 0,
    rwPRIMTYPELINELIST,
    rwPRIMTYPEPOLYLINE,
    rwPRIMTYPETRILIST,
    rwPRIMTYPETRISTRIP,
    rwPRIMTYPETRIFAN,
    rwPRIMTYPEPOINTLIST
};

enum RwIm3DTransformFlags {
    rwIM3D_VERTEXUV      = 0x01,
    rwIM3D_ALLOPAQUE     = 0x02,
    rwIM3D_NOCLIP        = 0x04,
    rwIM3D_VERTEXXYZ     = 0x08,
    rwIM3D_VERTEXRGBA    = 0x10
};

enum RwStreamType {
    rwNASTREAM = 0,
    rwSTREAMFILE,
    rwSTREAMFILENAME,
    rwSTREAMMEMORY,
    rwSTREAMCUSTOM
};

enum RwStreamAccessType {
    rwNASTREAMACCESS = 0,
    rwSTREAMREAD,
    rwSTREAMWRITE,
    rwSTREAMAPPEND
};

enum RwRasterType {
    rwRASTERTYPENORMAL        = 0x00,
    rwRASTERTYPEZBUFFER       = 0x01,
    rwRASTERTYPECAMERA        = 0x02,
    rwRASTERTYPETEXTURE       = 0x04,
    rwRASTERTYPECAMERATEXTURE = 0x05,
    rwRASTERTYPEMASK          = 0x07
};

enum RwRasterFormat {
    rwRASTERFORMATDEFAULT = 0x0000,
    rwRASTERFORMAT1555    = 0x0100,
    rwRASTERFORMAT565     = 0x0200,
    rwRASTERFORMAT4444    = 0x0300,
    rwRASTERFORMATLUM8    = 0x0400,
    rwRASTERFORMAT8888    = 0x0500,
    rwRASTERFORMAT888     = 0x0600,
    rwRASTERFORMAT555     = 0x0A00,
    rwRASTERFORMATPIXELFORMATMASK = 0x0F00
};

enum RwRasterLockMode {
    rwRASTERLOCKWRITE    = 0x01,
    rwRASTERLOCKREAD     = 0x02,
    rwRASTERLOCKNOFETCH  = 0x04,
    rwRASTERLOCKRAW      = 0x08
};

enum RwRasterFlipMode {
    rwRASTERFLIPDONTWAIT = 0,
    rwRASTERFLIPWAITVSYNC = 1
};

enum RwCameraClearMode {
    rwCAMERACLEARIMAGE   = 0x01,
    rwCAMERACLEARZ       = 0x02,
    rwCAMERACLEARSTENCIL = 0x04
};

enum RwFrustumTestResult {
    rwSPHEREOUTSIDE  = 0,
    rwSPHEREBOUNDARY = 1,
    rwSPHEREINSIDE   = 2
};

enum RwDebugType {
    rwDEBUGASSERT  = 0,
    rwDEBUGERROR   = 1,
    rwDEBUGMESSAGE = 2,
    rwDEBUGTRACE   = 3
};

enum RwEngineInitFlags {
    rwENGINEINITFREELISTS = 0x01
};

enum RwDebugMsgEndpoint {
    rwDEBUGMSGENDPOINT_NONE = 0
};

// Core structs
struct RwMemory {
    RwUInt8* start;
    RwUInt32 length;
};

struct RwMemoryFunctions {
    void* (*rwmalloc)(size_t size, RwUInt32 hint);
    void  (*rwfree)(void* mem);
    void* (*rwrealloc)(void* mem, size_t newSize, RwUInt32 hint);
    void* (*rwcalloc)(size_t numObj, size_t sizeObj, RwUInt32 hint);
};

struct RwChunkHeaderInfo {
    RwUInt32 type;
    RwUInt32 length;
    RwUInt32 version;
    RwUInt32 buildNum;
    RwBool   isComplex;
};

struct RwEngineOpenParams {
    void* displayID;
};

struct RwVideoMode {
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwInt32 flags;
    RwInt32 refRate;
    RwInt32 format;
};

struct RwStream {
    RwStreamType       type = rwNASTREAM;
    RwStreamAccessType accessType = rwNASTREAMACCESS;
    RwUInt8*           data = nullptr;
    RwUInt32           size = 0;
    RwUInt32           position = 0;
    bool               ownsData = false;
};

struct RwIm2DVertex {
    RwReal   x = 0.0f;
    RwReal   y = 0.0f;
    RwReal   z = 0.0f;
    RwReal   rhw = 1.0f;
    RwUInt32 emissiveColor = 0xFFFFFFFFu;
    RwReal   u = 0.0f;
    RwReal   v = 0.0f;
};

struct RwIm3DVertex {
    RwV3d    objVertex{0.0f, 0.0f, 0.0f};
    RwV3d    objNormal{0.0f, 1.0f, 0.0f};
    RwUInt32 color = 0xFFFFFFFFu;
    RwReal   u = 0.0f;
    RwReal   v = 0.0f;
};

struct RwSList {
    RwInt32  numEntries = 0;
    RwInt32  entrySize = 0;
    RwUInt8* data = nullptr;
};

struct RwFrame {
    RwMatrix modelling{};
    RwMatrix ltm{};
    RwFrame* parent = nullptr;
    RwFrame* child = nullptr;
    RwFrame* next = nullptr;
    RwInt32  hanimNodeId = -1;
    void*    hanimHierarchy = nullptr;
    char     name[64]{};
};

struct RwRaster {
    RwInt32  width = 0;
    RwInt32  height = 0;
    RwInt32  depth = 32;
    RwInt32  stride = 0;
    RwInt32  format = rwRASTERFORMAT8888;
    RwInt32  type = rwRASTERTYPETEXTURE;
    RwUInt8* pixels = nullptr;
    RwUInt32 gpuHandle = 0;
    bool     locked = false;
};

struct RwTexDictionary;

struct RwTexture {
    RwRaster*        raster = nullptr;
    RwTexDictionary* dict = nullptr;
    char             name[32]{};
    char             mask[32]{};
    RwUInt32         filterAddressing = rwFILTERLINEAR;
    RwInt32          refCount = 1;
};

struct RwTexDictionary {
    RwTexture** textures = nullptr;
    RwInt32     count = 0;
    RwInt32     capacity = 0;
};

struct RwCamera {
    RwFrame*  frame = nullptr;
    RwRaster* frameBuffer = nullptr;
    RwRaster* zBuffer = nullptr;
    RwV2d     viewWindow{0.5f, 0.5f};
    RwV2d     recipViewWindow{2.0f, 2.0f};
    RwReal    nearPlane = 0.1f;
    RwReal    farPlane = 100.0f;
    RwReal    fogPlane = 50.0f;
    RwMatrix  viewMatrix{};
    RpWorld*  world = nullptr;
    void*     beginUpdate = nullptr;
    void*     endUpdate = nullptr;
};

using RwCameraEndUpdateFunc = RwCamera* (*)(RwCamera*);
using RwDebugHandler = void (*)(RwDebugType type, const RwChar* str);
using RwTextureCallBack = RwTexture* (*)(RwTexture* texture, void* pData);
using RwFrameCallBack = RwFrame* (*)(RwFrame* frame, void* data);

// Inline Im2D/Im3D vertex helpers
inline void RwIm2DVertexSetScreenX(RwIm2DVertex* v, RwReal x) { v->x = x; }
inline void RwIm2DVertexSetScreenY(RwIm2DVertex* v, RwReal y) { v->y = y; }
inline void RwIm2DVertexSetScreenZ(RwIm2DVertex* v, RwReal z) { v->z = z; }
inline void RwIm2DVertexSetRecipCameraZ(RwIm2DVertex* v, RwReal rhw) { v->rhw = rhw; }
inline void RwIm2DVertexSetU(RwIm2DVertex* v, RwReal u, RwReal /*rhw*/) { v->u = u; }
inline void RwIm2DVertexSetV(RwIm2DVertex* v, RwReal vcoord, RwReal /*rhw*/) { v->v = vcoord; }
inline void RwIm2DVertexSetIntRGBA(RwIm2DVertex* v, RwUInt8 r, RwUInt8 g, RwUInt8 b, RwUInt8 a) {
    v->emissiveColor = (static_cast<RwUInt32>(a) << 24) |
                       (static_cast<RwUInt32>(b) << 16) |
                       (static_cast<RwUInt32>(g) << 8)  |
                       static_cast<RwUInt32>(r);
}

inline void RwIm3DVertexSetPos(RwIm3DVertex* v, RwReal x, RwReal y, RwReal z) {
    v->objVertex.x = x; v->objVertex.y = y; v->objVertex.z = z;
}
inline RwV3d* RwIm3DVertexGetPos(RwIm3DVertex* v) { return &v->objVertex; }
inline void RwIm3DVertexSetNormal(RwIm3DVertex* v, RwReal x, RwReal y, RwReal z) {
    v->objNormal.x = x; v->objNormal.y = y; v->objNormal.z = z;
}
inline void RwIm3DVertexSetU(RwIm3DVertex* v, RwReal u) { v->u = u; }
inline void RwIm3DVertexSetV(RwIm3DVertex* v, RwReal vc) { v->v = vc; }
#ifndef RwIm3DVertexSetRGBA
inline void RwIm3DVertexSetRGBA(RwIm3DVertex* v, RwUInt8 r, RwUInt8 g, RwUInt8 b, RwUInt8 a) {
    v->color = (static_cast<RwUInt32>(a) << 24) |
               (static_cast<RwUInt32>(b) << 16) |
               (static_cast<RwUInt32>(g) << 8)  |
               static_cast<RwUInt32>(r);
}
#endif

// Vector / Matrix extras (base ops live in RwMathTypes.hpp / RwMathOps.cpp)
RwV3d*    RwV3dTransformPoint(RwV3d* pointOut, const RwV3d* pointIn, const RwMatrix* matrix);
RwV3d*    RwV3dTransformVector(RwV3d* vectorOut, const RwV3d* vectorIn, const RwMatrix* matrix);
RwMatrix* RwMatrixCreate(void);
RwBool    RwMatrixDestroy(RwMatrix* mpMat);
RwMatrix* RwMatrixTransform(RwMatrix* matrix, const RwMatrix* transform, RwOpCombineType combineOp);
RwV3d*    RwMatrixGetRight(RwMatrix* m);
RwV3d*    RwMatrixGetUp(RwMatrix* m);
RwV3d*    RwMatrixGetAt(RwMatrix* m);
RwV3d*    RwMatrixGetPos(RwMatrix* m);
inline void RwMatrixCopy(RwMatrix* dst, const RwMatrix* src) { if (dst && src) *dst = *src; }

// Engine lifecycle
RwBool       RwEngineInit(const RwMemoryFunctions* memFuncs, RwUInt32 initFlags, RwUInt32 resArenaSize);
RwBool       RwEngineOpen(RwEngineOpenParams* initParams);
RwBool       RwEngineSetSubSystem(RwInt32 subSystemIndex);
RwBool       RwEngineStart(void);
RwBool       RwEngineStop(void);
RwBool       RwEngineClose(void);
RwBool       RwEngineTerm(void);
RwVideoMode* RwEngineGetVideoModeInfo(RwVideoMode* modeinfo, RwInt32 modeIndex);
inline RwBool  RwEngineSetVideoMode(RwInt32) { return rwTRUE; }
inline RwInt32 RwEngineGetCurrentVideoMode(void) { return 0; }
RwDebugHandler RwDebugSetHandler(RwDebugHandler handler);

// Memory helpers
void* RwMalloc(size_t size, RwUInt32 hint = rwMEMHINTDUR_GLOBAL);
void  RwFree(void* mem);

// File helpers
void*   RwFopen(const RwChar* name, const RwChar* access);
int     RwFclose(void* fptr);
size_t  RwFread(void* addr, size_t size, size_t count, void* fptr);
size_t  RwFwrite(const void* addr, size_t size, size_t count, void* fptr);
int     RwFseek(void* fptr, long offset, int origin);
int     RwFeof(void* fptr);

// SList
RwSList* rwSListCreate(RwInt32 size, RwUInt32 hint = rwMEMHINTDUR_GLOBAL);
RwBool   rwSListDestroy(RwSList* sList);
void*    rwSListGetBegin(RwSList* sList);
void*    rwSListGetEnd(RwSList* sList);
void*    rwSListGetNewEntry(RwSList* sList, RwUInt32 hint = rwMEMHINTDUR_GLOBAL);
inline void* _rwSListGetEntry(RwSList* sList, RwInt32 index) {
    return (sList && sList->data && index >= 0 && index < sList->numEntries)
        ? (sList->data + static_cast<std::size_t>(index) * sList->entrySize) : nullptr;
}

// Stream
RwStream* RwStreamOpen(RwStreamType type, RwStreamAccessType accessType, const void* pData);
RwBool    RwStreamClose(RwStream* stream, void* pData);
RwUInt32  RwStreamRead(RwStream* stream, void* buffer, RwUInt32 length);
RwBool    RwStreamFindChunk(RwStream* stream, RwUInt32 type, RwUInt32* lengthOut, RwUInt32* versionOut);
RwBool    RwStreamReadChunkHeaderInfo(RwStream* stream, RwChunkHeaderInfo* chunkHeaderInfo);

// Frame
RwFrame*  RwFrameCreate(void);
RwBool    RwFrameDestroy(RwFrame* frame);
RwMatrix* RwFrameGetMatrix(RwFrame* frame);
RwMatrix* RwFrameGetLTM(RwFrame* frame);
RwFrame*  RwFrameGetRoot(const RwFrame* frame);
RwFrame*  RwFrameSetIdentity(RwFrame* frame);
RwFrame*  RwFrameTransform(RwFrame* frame, const RwMatrix* transform, RwOpCombineType combine);
RwFrame*  RwFrameRotate(RwFrame* frame, const RwV3d* axis, RwReal angle, RwOpCombineType combine);
RwFrame*  RwFrameUpdateObjects(RwFrame* frame);
RwFrame*  RwFrameForAllChildren(RwFrame* frame, RwFrameCallBack callBack, void* data);
RwFrame*  RwFrameAddChild(RwFrame* parent, RwFrame* child);

// Raster / Texture / TexDictionary
RwRaster*        RwRasterCreate(RwInt32 width, RwInt32 height, RwInt32 depth, RwInt32 flags);
RwBool           RwRasterDestroy(RwRaster* raster);
RwInt32          RwRasterGetWidth(const RwRaster* raster);
RwInt32          RwRasterGetHeight(const RwRaster* raster);
RwUInt8*         RwRasterLock(RwRaster* raster, RwUInt8 level, RwInt32 lockMode);
RwRaster*        RwRasterUnlock(RwRaster* raster);
RwTexture*       RwTextureCreate(RwRaster* raster);
RwBool           RwTextureDestroy(RwTexture* texture);
RwRaster*        RwTextureGetRaster(const RwTexture* texture);
const RwChar*    RwTextureGetName(const RwTexture* texture);
RwTexture*       RwTextureSetName(RwTexture* texture, const RwChar* name);
inline RwTexture* RwTextureSetFilterMode(RwTexture* t, RwTextureFilterMode m) { if (t) t->filterAddressing = m; return t; }
inline RwBool     RwImageRegisterImageFormat(const RwChar*, RwImage* (*)(const RwChar*), RwImage* (*)(RwImage*, const RwChar*)) { return rwTRUE; }
RwTexDictionary* RwTexDictionaryCreate(void);
RwBool           RwTexDictionaryDestroy(RwTexDictionary* dict);
RwTexDictionary* RwTexDictionarySetCurrent(RwTexDictionary* dict);
RwTexDictionary* RwTexDictionaryGetCurrent(void);
RwTexture*       RwTexDictionaryAddTexture(RwTexDictionary* dict, RwTexture* texture);
RwTexture*       RwTexDictionaryFindNamedTexture(RwTexDictionary* dict, const RwChar* name);
const RwTexDictionary* RwTexDictionaryForAllTextures(const RwTexDictionary* dict, RwTextureCallBack fpCallBack, void* pData);
RwTexDictionary* RwTexDictionaryStreamRead(RwStream* stream);

// Camera
RwCamera*   RwCameraCreate(void);
RwBool      RwCameraDestroy(RwCamera* camera);
RwCamera*   RwCameraClone(RwCamera* camera);
RwCamera*   RwCameraBeginUpdate(RwCamera* camera);
RwCamera*   RwCameraEndUpdate(RwCamera* camera);
RwCamera*   RwCameraClear(RwCamera* camera, RwRGBA* colour, RwInt32 clearMode);
RwCamera*   RwCameraShowRaster(RwCamera* camera, void* pDev, RwUInt32 flags);
RwCamera*   RwCameraGetCurrentCamera(void);
RwCamera*   RwCameraSetFrame(RwCamera* camera, RwFrame* frame);
RwFrame*    RwCameraGetFrame(const RwCamera* camera);
RwCamera*   RwCameraSetRaster(RwCamera* camera, RwRaster* raster);
RwRaster*   RwCameraGetRaster(const RwCamera* camera);
RwCamera*   RwCameraSetZRaster(RwCamera* camera, RwRaster* zRaster);
RwRaster*   RwCameraGetZRaster(const RwCamera* camera);
RwCamera*   RwCameraSetViewWindow(RwCamera* camera, const RwV2d* viewWindow);
const RwV2d* RwCameraGetViewWindow(const RwCamera* camera);
RwCamera*   RwCameraSetNearClipPlane(RwCamera* camera, RwReal nearClip);
RwReal      RwCameraGetNearClipPlane(const RwCamera* camera);
RwCamera*   RwCameraSetFarClipPlane(RwCamera* camera, RwReal farClip);
RwReal      RwCameraGetFarClipPlane(const RwCamera* camera);
RwCamera*   RwCameraSetFogDistance(RwCamera* camera, RwReal fogDistance);
RwMatrix*   RwCameraGetViewMatrix(RwCamera* camera);
RpWorld*    RwCameraGetWorld(const RwCamera* camera);
RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera* camera, const RwSphere* sphere);

#define RwCameraSetRasterMacro(c, r)  RwCameraSetRaster((c), (r))
#define RwCameraSetZRasterMacro(c, r) RwCameraSetZRaster((c), (r))

// RenderState & Immediate mode
RwBool RwRenderStateSet(RwRenderState state, void* value);
RwBool RwRenderStateGet(RwRenderState state, void* value);

RwReal RwIm2DGetNearScreenZ(void);
RwReal RwIm2DGetFarScreenZ(void);
RwBool RwIm2DRenderPrimitive(RwPrimitiveType primType, RwIm2DVertex* vertices, RwInt32 numVertices);

void*  RwIm3DTransform(RwIm3DVertex* pVerts, RwUInt32 numVerts, RwMatrix* ltm, RwUInt32 flags);
RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType);
RwBool RwIm3DRenderIndexedPrimitive(RwPrimitiveType primType, RwImVertexIndex* indices, RwInt32 numIndices);
RwBool RwIm3DEnd(void);

// Bridge hooks used by OpenNexus platform layer
namespace opennexus { class IRenderBackend; class VirtualFileSystem; }
void OnxRwCompat_SetRenderBackend(opennexus::IRenderBackend* backend);
opennexus::IRenderBackend* OnxRwCompat_GetRenderBackend(void);
void OnxRwCompat_SetVfs(opennexus::VirtualFileSystem* vfs);
void OnxRwCompat_SetLogoEnabled(bool enabled);
RwTexture* OnxRwCompat_FindTextureAnyDict(const RwChar* name);
bool OnxRwCompat_ExtractChunk(RwStream* stream, RwUInt32 expectedType1, RwUInt32 expectedType2, const RwUInt8*& outData, RwUInt32& outSize);
