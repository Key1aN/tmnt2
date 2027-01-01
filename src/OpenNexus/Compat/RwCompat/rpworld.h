#pragma once

#include "rwcore.h"

enum RpGeometryFlag {
    rpGEOMETRYTRISTRIP              = 0x00000001,
    rpGEOMETRYPOSITIONS             = 0x00000002,
    rpGEOMETRYTEXTURED              = 0x00000004,
    rpGEOMETRYPRELIT                = 0x00000008,
    rpGEOMETRYNORMALS               = 0x00000010,
    rpGEOMETRYLIGHT                 = 0x00000020,
    rpGEOMETRYMODULATEMATERIALCOLOR = 0x00000040,
    rpGEOMETRYTEXTURED2             = 0x00000080
};

enum RpWorldFlag {
    rpWORLDTRISTRIP   = 0x00000001,
    rpWORLDPOSITIONS  = 0x00000002,
    rpWORLDTEXTURED   = 0x00000004,
    rpWORLDPRELIT     = 0x00000008,
    rpWORLDNORMALS    = 0x00000010,
    rpWORLDLIGHT      = 0x00000020
};

enum RpAtomicFlag {
    rpATOMICCOLLISIONTEST = 0x01,
    rpATOMICRENDER        = 0x04
};

enum RpLightType {
    rpNALIGHTTYPE       = 0,
    rpLIGHTDIRECTIONAL  = 1,
    rpLIGHTAMBIENT      = 2,
    rpLIGHTPOINT        = 0x80,
    rpLIGHTSPOT         = 0x81,
    rpLIGHTSPOTSOFT     = 0x82
};

enum RpLightFlag {
    rpLIGHTLIGHTATOMICS = 0x01,
    rpLIGHTLIGHTWORLD   = 0x02
};

struct RpMaterial {
    RwTexture* texture = nullptr;
    RwRGBA     color{255, 255, 255, 255};
    void*      uvAnimDict = nullptr;
    char       name[64]{};
};

struct RpSkin;
struct RpToonGeo;
struct RpHAnimHierarchy;

struct RpTriangle {
    RwUInt16 vertIndex[3]{};
    RwInt16  matIndex = 0;
};

struct RpGeometry {
    RwInt32      numVertices = 0;
    RwInt32      numTriangles = 0;
    RwUInt32     flags = 0;
    RpTriangle*  triangles = nullptr;
    RpMaterial** materials = nullptr;
    RwInt32      numMaterials = 0;
    RpSkin*      skin = nullptr;
    RpToonGeo*   toonGeo = nullptr;
    void*        internalMesh = nullptr; // opaque pointer to CPU/GPU mesh data
};

struct RpAtomic {
    RwFrame*          frame = nullptr;
    RpGeometry*       geometry = nullptr;
    RwSphere          boundingSphere{};
    RwUInt32          flags = rpATOMICRENDER;
    RpHAnimHierarchy* hierarchy = nullptr;
    bool              toonEnabled = false;
};

struct RpClump {
    RwFrame*   frame = nullptr;
    RpAtomic** atomics = nullptr;
    RwInt32    numAtomics = 0;
    void*      internalData = nullptr; // opaque pointer to OwnedClumpData
};

struct RpLight {
    RwFrame*    frame = nullptr;
    RpLightType type = rpLIGHTDIRECTIONAL;
    RwRGBAReal  color{1.0f, 1.0f, 1.0f, 1.0f};
    RwUInt32    flags = rpLIGHTLIGHTATOMICS | rpLIGHTLIGHTWORLD;
    RwReal      radius = 10.0f;
};

struct RpWorldSector {
    RpWorld*    world = nullptr;
    RwBBox      boundingBox{};
    RpTriangle* triangles = nullptr;
    RwInt32     numTriangles = 0;
};

struct RpWorld {
    RwUInt32     flags = 0;
    RwBBox       boundingBox{};
    RpMaterial** materials = nullptr;
    RwInt32      numMaterials = 0;
    RpClump**    clumps = nullptr;
    RwInt32      numClumps = 0;
    RpLight**    lights = nullptr;
    RwInt32      numLights = 0;
    RwCamera**   cameras = nullptr;
    RwInt32      numCameras = 0;
    void*        internalWorld = nullptr; // opaque pointer to OwnedWorldData (GPU meshes + BvhCollider)
};

using RpAtomicCallBack   = RpAtomic* (*)(RpAtomic* atomic, void* data);
using RpClumpCallBack    = RpClump* (*)(RpClump* clump, void* data);
using RpMaterialCallBack = RpMaterial* (*)(RpMaterial* material, void* data);

// World
RwBool      RpWorldPluginAttach(void);
RpWorld*    RpWorldCreate(RwBBox* boundingBox);
RwBool      RpWorldDestroy(RpWorld* world);
RpWorld*    RpWorldStreamRead(RwStream* stream);
RpWorld*    RpWorldRender(RpWorld* world);
RpWorld*    RpWorldAddCamera(RpWorld* world, RwCamera* camera);
RpWorld*    RpWorldRemoveCamera(RpWorld* world, RwCamera* camera);
RpWorld*    RpWorldAddLight(RpWorld* world, RpLight* light);
RpWorld*    RpWorldRemoveLight(RpWorld* world, RpLight* light);
RpWorld*    RpWorldForAllClumps(RpWorld* world, RpClumpCallBack fpCallBack, void* pData);
RpWorld*    RpWorldForAllMaterials(RpWorld* world, RpMaterialCallBack fpCallBack, void* pData);
RpMaterial* RpWorldGetMaterial(const RpWorld* world, RwInt32 matIndex);
RwInt32     RpWorldGetNumMaterials(const RpWorld* world);
inline RwUInt32 RpWorldGetFlags(const RpWorld* world) { return world ? world->flags : 0u; }
inline RpWorld* RpWorldSetFlags(RpWorld* world, RwUInt32 flags) { if (world) world->flags = flags; return world; }

// Clump
RpClump* RpClumpStreamRead(RwStream* stream);
RpClump* RpClumpClone(RpClump* clump);
RwBool   RpClumpDestroy(RpClump* clump);
RpClump* RpClumpRender(RpClump* clump);
RwFrame* RpClumpGetFrame(const RpClump* clump);
RwInt32  RpClumpGetNumAtomics(const RpClump* clump);
RpClump* RpClumpForAllAtomics(RpClump* clump, RpAtomicCallBack callback, void* pData);

// Atomic
RwFrame*        RpAtomicGetFrame(const RpAtomic* atomic);
RpGeometry*     RpAtomicGetGeometry(const RpAtomic* atomic);
const RwSphere* RpAtomicGetBoundingSphere(const RpAtomic* atomic);
inline RwSphere* RpAtomicGetBoundingSphere(RpAtomic* atomic) { return atomic ? &atomic->boundingSphere : nullptr; }
inline RwUInt32 RpAtomicGetFlags(const RpAtomic* atomic) { return atomic ? atomic->flags : 0u; }
inline RpAtomic* RpAtomicSetFlags(RpAtomic* atomic, RwUInt32 flags) { if (atomic) atomic->flags = flags; return atomic; }

// Geometry
RwInt32           RpGeometryGetNumMaterials(const RpGeometry* geometry);
RpMaterial*       RpGeometryGetMaterial(const RpGeometry* geometry, RwInt32 matNum);
const RpGeometry* RpGeometryForAllMaterials(const RpGeometry* geometry, RpMaterialCallBack fpCallBack, void* pData);
inline RwUInt32   RpGeometryGetFlags(const RpGeometry* geometry) { return geometry ? geometry->flags : 0u; }
inline RpGeometry* RpGeometrySetFlags(RpGeometry* geometry, RwUInt32 flags) { if (geometry) geometry->flags = flags; return geometry; }

// Material
RwTexture*  RpMaterialGetTexture(const RpMaterial* material);
RpMaterial* RpMaterialSetTexture(RpMaterial* material, RwTexture* texture);
RpMaterial* RpMaterialSetColor(RpMaterial* material, const RwRGBA* color);

// Light
RpLight* RpLightCreate(RwInt32 type);
RwBool   RpLightDestroy(RpLight* light);
RpLight* RpLightSetFrame(RpLight* light, RwFrame* frame);
RwFrame* RpLightGetFrame(const RpLight* light);
RpLight* RpLightSetColor(RpLight* light, const RwRGBAReal* color);
inline RwUInt32 RpLightGetFlags(const RpLight* light) { return light ? light->flags : 0u; }
inline RpLight* RpLightSetFlags(RpLight* light, RwUInt32 flags) { if (light) light->flags = flags; return light; }
