#pragma once

#include "rwcore.h"

struct RwImage {
    RwInt32  width = 0;
    RwInt32  height = 0;
    RwInt32  depth = 32;
    RwInt32  stride = 0;
    RwUInt8* cpPixels = nullptr;
};

RwImage* RtPNGImageRead(const RwChar* imageName);
RwImage* RtBMPImageRead(const RwChar* imageName);
