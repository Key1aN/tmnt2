#pragma once

#include "rwcore.h"
#include "rtanim.h"

enum RpHAnimHierarchyFlag {
    rpHANIMHIERARCHYSUBHIERARCHY            = 0x01,
    rpHANIMHIERARCHYNOMATRICES              = 0x02,
    rpHANIMHIERARCHYUPDATEMODELLINGMATRICES = 0x1000,
    rpHANIMHIERARCHYUPDATELTMS              = 0x2000,
    rpHANIMHIERARCHYLOCALSPACEMATRICES      = 0x4000
};

struct RpHAnimNodeInfo {
    RwInt32  nodeID = 0;
    RwInt32  nodeIndex = 0;
    RwInt32  flags = 0;
    RwFrame* pFrame = nullptr;
};

struct RpHAnimInterpFrame {
    RwReal time = 0.0f;
    RwV4d  q{0.0f, 0.0f, 0.0f, 1.0f};
    RwV3d  t{0.0f, 0.0f, 0.0f};
};

struct RpHAnimHierarchy {
    RwInt32          flags = 0;
    RwInt32          numNodes = 0;
    RwMatrix*        pMatrixArray = nullptr;
    void*            pMatrixArrayUnaligned = nullptr;
    RpHAnimNodeInfo* pNodeInfo = nullptr;
    RwInt32*         pParentIndices = nullptr;
    RwMatrix*        pBindPose = nullptr;
    RwFrame*         parentFrame = nullptr;
    RtAnimAnimation* currentAnim = nullptr;
    RwReal           currentTime = 0.0f;
};

RwBool            RpHAnimPluginAttach(void);
RpHAnimHierarchy* RpHAnimHierarchyCreateFromHierarchy(RpHAnimHierarchy* hierarchy, RpHAnimHierarchyFlag flags, RwInt32 maxInterpKeyFrameSize);
RwBool            RpHAnimHierarchyDestroy(RpHAnimHierarchy* hierarchy);
RpHAnimHierarchy* RpHAnimFrameGetHierarchy(RwFrame* frame);
RpHAnimHierarchy* RpHAnimHierarchyAttach(RpHAnimHierarchy* hierarchy);
RwMatrix*         RpHAnimHierarchyGetMatrixArray(RpHAnimHierarchy* hierarchy);
RwInt32           RpHAnimIDGetIndex(RpHAnimHierarchy* hierarchy, RwInt32 ID);
RwBool            RpHAnimHierarchySetCurrentAnim(RpHAnimHierarchy* hierarchy, RtAnimAnimation* anim);
RwBool            RpHAnimHierarchySetCurrentAnimTime(RpHAnimHierarchy* hierarchy, RwReal time);
RwBool            RpHAnimHierarchyAddAnimTime(RpHAnimHierarchy* hierarchy, RwReal time);
RwBool            RpHAnimHierarchySetKeyFrameCallBacks(RpHAnimHierarchy* hierarchy, RwInt32 keyFrameTypeID);
RwBool            RpHAnimHierarchyUpdateMatrices(RpHAnimHierarchy* hierarchy);
RwBool            RpHAnimHierarchyBlend(RpHAnimHierarchy* outHierarchy, RpHAnimHierarchy* inHierarchy1, RpHAnimHierarchy* inHierarchy2, RwReal alpha);
inline RwInt32    RpHAnimHierarchyGetFlags(const RpHAnimHierarchy* hierarchy) { return hierarchy ? hierarchy->flags : 0; }
inline RpHAnimHierarchy* RpHAnimHierarchySetFlags(RpHAnimHierarchy* hierarchy, RpHAnimHierarchyFlag flags) {
    if (hierarchy) hierarchy->flags = flags;
    return hierarchy;
}
