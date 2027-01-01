#pragma once

#include "rwcore.h"

// OpenNexus unconditionally disables the RenderWare watermark logo.
inline void RwLogoStart(void) {}
inline void RwLogoStep(void) {}
inline void RwLogoDraw(void) {}
inline void RwLogoEnd(void) {}
