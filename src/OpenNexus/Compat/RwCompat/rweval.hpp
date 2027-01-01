#pragma once

#include "rwcore.h"

// Zero-watermark stub: RenderWare evaluation logo is unconditionally disabled in OpenNexus.
#define rwNoEvalCameraEndUpdate(camera) RwCameraEndUpdate(camera)
inline void RwLogoStart(void) {}
inline void RwLogoStep(void) {}
inline void RwLogoDraw(void) {}
inline void RwLogoEnd(void) {}
