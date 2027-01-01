#pragma once

#include "rt2d.h"

struct Rt2dAnim {
    void* internalData = nullptr;
};

struct Rt2dAnimProps {
    RwInt32 numFrames = 0;
};

enum Rt2dAnimLabelType {
    rt2dANIMLABELTYPEUSER    = 0,
    rt2dANIMLABELTYPEURL     = 1,
    rt2dANIMLABELTYPEOBJECT  = 2,
    rt2dANIMLABELTYPEANIM    = 3,
    rt2dANIMLABELTYPEBUTTON  = 4
};

enum Rt2dAnimButtonState {
    rt2dANIMBUTTONSTATEOVERUPTOOVERDOWN = 1,
    rt2dANIMBUTTONSTATEOVERDOWNTOOVERUP = 2
};

enum Rt2dMessageType {
    rt2dMESSAGETYPENULL          = 0,
    rt2dMESSAGETYPEGETURL        = 1,
    rt2dMESSAGETYPEBUTTONBYLABEL = 2
};

struct Rt2dMessage {
    RwInt32 messageType = 0;
    RwInt32 index = 0;
    RwInt32 intParam1 = 0;
    RwInt32 intParam2 = 0;
};

struct Rt2dMaestro;
using Rt2dMessageHandlerCallBack = Rt2dMessage* (*)(Rt2dMaestro* maestro, Rt2dMessage* message);
using Rt2dMaestroAnimationsCallBack = Rt2dMaestro* (*)(Rt2dMaestro* maestro, Rt2dAnim* anim, Rt2dAnimProps* props, void* data);

struct Rt2dMaestro {
    void*                      internalTimeline = nullptr; // opaque pointer to opennexus::UiTimeline
    RwReal                     currentTime = 0.0f;
    Rt2dScene*                 scene = nullptr;
    Rt2dMessageHandlerCallBack messageHandler = nullptr;
    void*                      internalMsgQueue = nullptr; // opaque std::vector<Rt2dMessage>*
};

inline RwBool Rt2dAnimOpen(void) { return rwTRUE; }
inline RwBool Rt2dAnimClose(void) { return rwTRUE; }
inline Rt2dAnim* Rt2dAnimSetInterpolate(Rt2dAnim* a, RwBool) { return a; }

Rt2dMaestro* Rt2dMaestroStreamRead(RwStream* stream);
inline Rt2dMaestro* Rt2dMaestroStreamRead(Rt2dMaestro*, RwStream* stream) { return Rt2dMaestroStreamRead(stream); }
RwBool       Rt2dMaestroDestroy(Rt2dMaestro* maestro);
Rt2dMaestro* Rt2dMaestroAddDeltaTime(Rt2dMaestro* maestro, RwReal deltaTime);
Rt2dMaestro* Rt2dMaestroUpdateAnimations(Rt2dMaestro* maestro);
Rt2dMaestro* Rt2dMaestroRender(Rt2dMaestro* maestro);
Rt2dMaestro* Rt2dMaestroPostMessages(Rt2dMaestro* maestro, const Rt2dMessage* messages, RwInt32 numMessages);
Rt2dMaestro* Rt2dMaestroProcessMessages(Rt2dMaestro* maestro);
RwInt32      Rt2dMaestroFindStringLabel(const Rt2dMaestro* maestro, RwUInt32 entityType, const RwChar* name, RwInt32* indexOut);

inline Rt2dScene*   Rt2dMaestroGetScene(Rt2dMaestro* m) { return m ? m->scene : nullptr; }
inline Rt2dBBox*    Rt2dMaestroGetBBox(Rt2dMaestro*) { static Rt2dBBox b{0,0,640,448}; return &b; }
inline Rt2dMessage* Rt2dMessageHandlerDefaultCallBack(Rt2dMaestro*, Rt2dMessage* msg) { return msg; }
inline Rt2dMaestro* Rt2dMaestroSetMessageHandler(Rt2dMaestro* m, Rt2dMessageHandlerCallBack cb) {
    if (m) m->messageHandler = cb;
    return m;
}
inline Rt2dMaestro* Rt2dMaestroForAllVisibleAnimations(Rt2dMaestro* m, Rt2dMaestroAnimationsCallBack, void*) { return m; }
inline Rt2dMaestro* Rt2dMaestroForAllAnimations(Rt2dMaestro* m, Rt2dMaestroAnimationsCallBack, void*) { return m; }
