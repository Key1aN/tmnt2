#pragma once

#include "rwcore.h"

struct RtDict;
struct RtDictSchema {
    const char* name = "RtDict";
    RtDict*     currentDict = nullptr;
};

struct RtDict {
    RtDictSchema* schema = nullptr;
    void*         internalData = nullptr;
};

RwBool  RtDictDestroy(RtDict* dict);
RtDict* RtDictSchemaStreamReadDict(RtDictSchema* schema, RwStream* stream);
void    RtDictSchemaSetCurrentDict(RtDictSchema* schema, RtDict* dict);
RtDict* RtDictSchemaGetCurrentDict(RtDictSchema* schema);
