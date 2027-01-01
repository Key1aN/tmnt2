#pragma once

#include "rwcore.h"

struct RtCharset {
    RwRGBA foreground{255, 255, 255, 255};
    RwRGBA background{0, 0, 0, 0};
};

RwBool     RtCharsetOpen(void);
void       RtCharsetClose(void);
RtCharset* RtCharsetCreate(const RwRGBA* foreGround, const RwRGBA* backGround);
RwBool     RtCharsetDestroy(RtCharset* charset);
RtCharset* RtCharsetSetColors(RtCharset* charset, const RwRGBA* foreGround, const RwRGBA* backGround);
RtCharset* RtCharsetPrint(RtCharset* charset, const RwChar* string, RwInt32 x, RwInt32 y);
