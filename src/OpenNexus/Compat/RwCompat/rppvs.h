#pragma once

#include "rpworld.h"

RwBool RpPVSPluginAttach(void);
RwBool RpPVSHook(RpWorld* world);
void   RpPVSUnhook(RpWorld* world);
void   RpPVSSetViewPosition(RpWorld* world, RwV3d* pos);
void   RpPVSQuery(RpWorld* world, RwV3d* pos);
inline RwBool RpPVSQuery(RpWorld*) { return rwFALSE; }
