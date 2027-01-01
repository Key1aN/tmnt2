#pragma once

#include "rwcore.h"

enum Rt2dJustificationType {
    rt2dJUSTIFYLEFT   = 0,
    rt2dJUSTIFYRIGHT  = 1,
    rt2dJUSTIFYCENTER = 2
};

enum Rt2dObjectType {
    rt2DOBJECTTYPENULL         = 0,
    rt2DOBJECTTYPESCENE        = 1,
    rt2DOBJECTTYPESHAPE        = 2,
    rt2DOBJECTTYPEOBJECTSTRING = 3
};

struct Rt2dBBox {
    RwReal x = 0.0f;
    RwReal y = 0.0f;
    RwReal w = 640.0f;
    RwReal h = 480.0f;
};

struct RpMaterial;
struct Rt2dBrush {
    RwTexture*  texture = nullptr;
    RwRGBA      color{255, 255, 255, 255};
    RpMaterial* material = nullptr;
};

struct Rt2dPath { int unused = 0; };
struct Rt2dShape {
    RwInt32 nodeCount = 0;
    void*   nodes = nullptr;
};
struct Rt2dShapeRep {
    RwSList* nodes = nullptr;
};
struct Rt2dObject {
    RwInt32     type = rt2DOBJECTTYPENULL;
    RwMatrix    mtm{};
    const char* text = "";
    RwReal      height = 16.0f;
    void*       font = nullptr;
    struct {
        struct {
            Rt2dShape*    shape = nullptr;
            RwSList*      nodes = nullptr;
            Rt2dShapeRep* rep = nullptr;
        } shape;
    } data{};
};
struct Rt2dScene : public Rt2dObject {
    RwInt32     numChildren = 0;
    Rt2dObject* children = nullptr;
};
struct Rt2dFont {
    RwReal height = 16.0f;
};

using Rt2dObjectCallBack = Rt2dObject* (*)(Rt2dObject* object, Rt2dObject* parent, void* data);

RwBool Rt2dOpen(RwCamera* cam);
RwBool Rt2dClose(void);
void   Rt2dCTMPush(void);
void   Rt2dCTMPop(void);
void   Rt2dCTMSetIdentity(void);
void   Rt2dCTMTranslate(RwReal x, RwReal y);
void   Rt2dCTMScale(RwReal x, RwReal y);

inline void        Rt2dDeviceSetMetric(RwReal, RwReal, RwReal, RwReal) {}
inline void        Rt2dDeviceGetMetric(RwReal* x, RwReal* y, RwReal* w, RwReal* h) {
    if (x) *x = 0.0f; if (y) *y = 0.0f; if (w) *w = 640.0f; if (h) *h = 448.0f;
}
inline void        Rt2dDeviceSetLayerDepth(RwReal) {}
inline RwReal      Rt2dDeviceGetStep(void) { return 1.0f; }
inline void        Rt2dDeviceGetStep(RwV2d* xstep, RwV2d* ystep, RwV2d* origin) {
    if (xstep) { xstep->x = 1.0f; xstep->y = 0.0f; }
    if (ystep) { ystep->x = 0.0f; ystep->y = 1.0f; }
    if (origin) { origin->x = 0.0f; origin->y = 0.0f; }
}
inline RwBool      Rt2dDeviceSetCamera(RwCamera*) { return rwTRUE; }
inline Rt2dBrush*  Rt2dBrushCreate(void) { return new Rt2dBrush{}; }
inline RwBool      Rt2dBrushDestroy(Rt2dBrush* b) { delete b; return rwTRUE; }
inline Rt2dBrush*  Rt2dBrushSetRGBA(Rt2dBrush* b, RwRGBA* c0, RwRGBA*, RwRGBA*, RwRGBA*) { if (b && c0) b->color = *c0; return b; }
inline Rt2dBrush*  Rt2dBrushSetTexture(Rt2dBrush* b, RwTexture* t) { if (b) b->texture = t; return b; }
inline Rt2dBrush*  Rt2dBrushSetUV(Rt2dBrush* b, RwV2d*, RwV2d*, RwV2d*, RwV2d*) { return b; }
inline Rt2dFont*   Rt2dFontSetPath(const RwChar*) { return nullptr; }
Rt2dFont*          Rt2dFontRead(const RwChar* name);
RwBool             Rt2dFontDestroy(Rt2dFont* font);
RwReal             Rt2dFontGetStringWidth(Rt2dFont* font, const RwChar* str, RwReal height);
inline RwReal      Rt2dFontGetHeight(Rt2dFont* f) { return f ? f->height : 16.0f; }
Rt2dFont*          Rt2dFontGetFont(const RwChar* name);
inline Rt2dFont*   Rt2dFontSetIntergapSpacing(Rt2dFont* f, RwReal) { return f; }
inline void        Rt2dFontTexDictionarySet(RwTexDictionary*) {}
Rt2dFont*          Rt2dFontShow(Rt2dFont* font, const RwChar* str, RwReal height, RwV2d* anchor, Rt2dBrush* brush);
Rt2dFont*          Rt2dFontFlow(Rt2dFont* font, RwChar* str, RwReal height, Rt2dBBox* bbox, Rt2dJustificationType just, Rt2dBrush* brush);
inline RwInt32     Rt2dSceneGetChildCount(Rt2dObject* s) { return s ? static_cast<Rt2dScene*>(s)->numChildren : 0; }
inline Rt2dObject* Rt2dSceneGetChildByIndex(Rt2dObject* s, RwInt32 i) {
    auto* sc = static_cast<Rt2dScene*>(s);
    return (sc && sc->children && i >= 0 && i < sc->numChildren) ? &sc->children[i] : nullptr;
}
inline Rt2dScene*  Rt2dSceneForAllChildren(Rt2dObject* s, Rt2dObjectCallBack, void*) { return static_cast<Rt2dScene*>(s); }
inline Rt2dScene*  Rt2dSceneUpdateLTM(Rt2dObject* s) { return static_cast<Rt2dScene*>(s); }
inline RwInt32     Rt2dObjectGetObjectType(Rt2dObject* o) { return o ? o->type : rt2DOBJECTTYPENULL; }
inline RwBool      Rt2dObjectIsScene(Rt2dObject* o) { return (o && o->type == rt2DOBJECTTYPESCENE) ? rwTRUE : rwFALSE; }
inline RwBool      Rt2dObjectIsObjectString(Rt2dObject* o) { return (o && o->type == rt2DOBJECTTYPEOBJECTSTRING) ? rwTRUE : rwFALSE; }
inline RwMatrix*   Rt2dObjectGetMTM(Rt2dObject* o) { return o ? &o->mtm : nullptr; }
inline Rt2dObject* Rt2dObjectMTMScale(Rt2dObject* o, RwReal, RwReal) { return o; }
inline Rt2dObject* Rt2dObjectMTMTranslate(Rt2dObject* o, RwReal, RwReal) { return o; }
inline RwChar*     Rt2dObjectStringGetText(Rt2dObject* o) { return const_cast<RwChar*>((o && o->text) ? o->text : ""); }
inline Rt2dObject* Rt2dObjectStringSetText(Rt2dObject* o, const RwChar* t) { if (o) o->text = t ? t : ""; return o; }
inline RwReal      Rt2dObjectStringGetHeight(Rt2dObject* o) { return o ? o->height : 16.0f; }
inline RwChar*     Rt2dObjectStringGetFont(Rt2dObject*) { return const_cast<RwChar*>(""); }
inline RwInt32     Rt2dShapeGetNodeCount(Rt2dObject*) { return 0; }
