#pragma once

#include "rpworld.h"

struct RpToonInk {
    char   name[64]{};
    RwRGBA color{0, 0, 0, 255};
    RwReal overallThickness = 1.0f;
};

struct RpToonPaint {
    RwTexture* gradientTexture = nullptr;
};

struct RpToonGeo {
    RpToonInk*   creaseInk = nullptr;
    RpToonInk*   silhouetteInk = nullptr;
    RpToonPaint* paint = nullptr;
};

RwBool       RpToonPluginAttach(void);
RpToonInk*   RpToonInkCreate(void);
void         RpToonInkDestroy(RpToonInk* ink);
RpToonInk*   RpToonInkSetName(RpToonInk* ink, const RwChar* name);
void         RpToonInkSetColor(RpToonInk* ink, RwRGBA color);
void         RpToonInkSetOverallThickness(RpToonInk* ink, RwReal thickness);
RpToonPaint* RpToonPaintCreate(void);
void         RpToonPaintDestroy(RpToonPaint* paint);
void         RpToonPaintSetGradientTexture(RpToonPaint* paint, RwTexture* texture);
RpToonGeo*   RpToonGeometryGetToonGeo(RpGeometry* geometry);
RpToonInk*   RpToonGeoGetCreaseInk(const RpToonGeo* geo);
RpToonInk*   RpToonGeoGetSilhouetteInk(const RpToonGeo* geo);
void         RpToonGeoSetCreaseInk(RpToonGeo* geo, RpToonInk* ink);
void         RpToonGeoSetSilhouetteInk(RpToonGeo* geo, RpToonInk* ink);
void         RpToonGeoSetPaint(RpToonGeo* geo, RpToonPaint* paint);
RpAtomic*    RpToonAtomicEnable(RpAtomic* atomic);
