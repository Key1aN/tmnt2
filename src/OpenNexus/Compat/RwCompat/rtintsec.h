#pragma once

#include "rwcore.h"

RwBool RtIntersectionLineTriangle(
    const RwV3d* lineStart,
    const RwV3d* lineDelta,
    const RwV3d* v0,
    const RwV3d* v1,
    const RwV3d* v2,
    RwReal* distance);
