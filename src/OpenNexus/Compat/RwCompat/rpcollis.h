#pragma once

#include "rpworld.h"

enum RpIntersectType {
    rpINTERSECTNONE   = 0,
    rpINTERSECTLINE   = 1,
    rpINTERSECTPOINT  = 2,
    rpINTERSECTSPHERE = 3,
    rpINTERSECTBOX    = 4,
    rpINTERSECTATOMIC = 5
};

union RpIntersectData {
    RwLine   line;
    RwV3d    point;
    RwSphere sphere;
    RwBBox   box;
    void*    object;
};

struct RpIntersection {
    RpIntersectData t;
    RpIntersectType type = rpINTERSECTNONE;
};

struct RpCollisionTriangle {
    RwV3d     normal{};
    RwV3d     point{};
    RwInt32   index = -1;
    RwV3d*    vertices[3]{nullptr, nullptr, nullptr};
};

using RpIntersectionCallBackWorldTriangle = RpCollisionTriangle* (*)(
    RpIntersection* intersection,
    RpWorldSector* sector,
    RpCollisionTriangle* collTriangle,
    RwReal distance,
    void* data);

using RpIntersectionCallBackGeometryTriangle = RpCollisionTriangle* (*)(
    RpIntersection* intersection,
    RpCollisionTriangle* collTriangle,
    RwReal distance,
    void* data);

RwBool   RpCollisionPluginAttach(void);
RpWorld* RpCollisionWorldForAllIntersections(
    RpWorld* world,
    RpIntersection* intersection,
    RpIntersectionCallBackWorldTriangle callBack,
    void* data);
RpGeometry* RpCollisionGeometryForAllIntersections(
    RpGeometry* geometry,
    RpIntersection* intersection,
    RpIntersectionCallBackGeometryTriangle callBack,
    void* data);
