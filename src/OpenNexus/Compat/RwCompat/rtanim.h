#pragma once

#include "rwcore.h"

struct RtAnimAnimation {
    RwInt32 typeID = 1;
    RwInt32 numFrames = 0;
    RwInt32 flags = 0;
    RwReal  duration = 0.0f;
    void*   pFrames = nullptr;
    void*   internalClip = nullptr; // opaque pointer to opennexus::AnimationClip
};

RwBool           RtAnimInitialize(void);
RtAnimAnimation* RtAnimAnimationStreamRead(RwStream* stream);
RwBool           RtAnimAnimationDestroy(RtAnimAnimation* animation);
