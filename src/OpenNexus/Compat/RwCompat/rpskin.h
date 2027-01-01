#pragma once

#include "rpworld.h"
#include "rphanim.h"

enum RpSkinType {
    rpSKINTYPEGENERIC = 0,
    rpSKINTYPETOON    = 1
};

struct RpSkin {
    RwInt32 numBones = 0;
    void*   internalSkin = nullptr; // opaque pointer to opennexus::SkinData
};

RwBool            RpSkinPluginAttach(void);
RpSkin*           RpSkinGeometryGetSkin(RpGeometry* geometry);
RpSkin*           RpSkinAtomicGetSkin(RpAtomic* atomic);
RwUInt32          RpSkinGetNumBones(RpSkin* skin);
RpAtomic*         RpSkinAtomicSetHAnimHierarchy(RpAtomic* atomic, RpHAnimHierarchy* hierarchy);
RpHAnimHierarchy* RpSkinAtomicGetHAnimHierarchy(const RpAtomic* atomic);
inline RpAtomic*  RpSkinAtomicSetType(RpAtomic* atomic, RpSkinType) { return atomic; }
