#pragma once

#include <cstdint>

// Standalone RenderWare-SDK-free math, color, and geometry definitions
// used when compiling OpenNexus targets with OPENNEXUS_NO_RWSDK.

using RwReal   = float;
using RwInt8   = int8_t;
using RwInt16  = int16_t;
using RwInt32  = int32_t;
using RwUInt8  = uint8_t;
using RwUInt16 = uint16_t;
using RwUInt32 = uint32_t;
using RwBool   = int32_t;
using RwChar   = char;

struct RwV2d {
    RwReal x;
    RwReal y;
};

struct RwV3d {
    RwReal x;
    RwReal y;
    RwReal z;
};

struct RwV4d {
    RwReal x;
    RwReal y;
    RwReal z;
    RwReal w;
};

struct RwRGBA {
    RwUInt8 red;
    RwUInt8 green;
    RwUInt8 blue;
    RwUInt8 alpha;
};

struct RwRGBAReal {
    RwReal red;
    RwReal green;
    RwReal blue;
    RwReal alpha;
};

struct RwMatrix {
    RwV3d    right;
    RwUInt32 flags;
    RwV3d    up;
    RwUInt32 pad1;
    RwV3d    at;
    RwUInt32 pad2;
    RwV3d    pos;
    RwUInt32 pad3;
};

static_assert(sizeof(RwMatrix) == 64, "RwMatrix must remain 64 bytes");

struct RwSphere {
    RwV3d  center;
    RwReal radius;
};

struct RwBBox {
    RwV3d sup;
    RwV3d inf;
};

struct RwLine {
    RwV3d start;
    RwV3d end;
};

struct RwPlane {
    RwV3d  normal;
    RwReal distance;
};

struct RwRect {
    RwInt32 x;
    RwInt32 y;
    RwInt32 w;
    RwInt32 h;
};

enum RwOpCombineType {
    rwCOMBINEREPLACE = 0,
    rwCOMBINEPRECONCAT = 1,
    rwCOMBINEPOSTCONCAT = 2
};

// Opaque forward declarations for RenderWare runtime handles replaced in Phase 3.
struct RwCamera;
struct RwFrame;
struct RwRaster;
struct RwTexture;
struct RwTexDictionary;
struct RpClump;
struct RpWorld;
struct RpAtomic;
struct RpGeometry;
struct RpMaterial;
struct RpLight;
struct RpHAnimHierarchy;
struct RtAnimAnimation;
struct Rt2dMaestro;
struct Rt2dAnim;
struct Rt2dAnimProps;
struct Rt2dMessage;

// Deterministic RW math helpers implemented in Compat/RwMathOps.cpp using DetMath.
RwReal    RwV2dLength(const RwV2d* in);
RwReal    RwV3dLength(const RwV3d* in);
RwReal    RwV3dNormalize(RwV3d* out, const RwV3d* in);
RwMatrix* RwMatrixSetIdentity(RwMatrix* matrix);
RwMatrix* RwMatrixUpdate(RwMatrix* matrix);
RwMatrix* RwMatrixMultiply(RwMatrix* out, const RwMatrix* a, const RwMatrix* b);
RwMatrix* RwMatrixRotate(RwMatrix* matrix, const RwV3d* axis, RwReal angleDeg, RwOpCombineType combine);
RwMatrix* RwMatrixScale(RwMatrix* matrix, const RwV3d* scale, RwOpCombineType combine);
RwMatrix* RwMatrixTranslate(RwMatrix* matrix, const RwV3d* translation, RwOpCombineType combine);
RwMatrix* RwMatrixInvert(RwMatrix* out, const RwMatrix* in);
RwV3d*    RwV3dTransformPoints(RwV3d* pointsOut, const RwV3d* pointsIn, RwInt32 numPoints, const RwMatrix* matrix);
RwV3d*    RwV3dTransformVectors(RwV3d* vectorsOut, const RwV3d* vectorsIn, RwInt32 numVectors, const RwMatrix* matrix);
