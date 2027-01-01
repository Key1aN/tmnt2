#pragma once

#include "rpworld.h"
#include "rtdict.h"

RwBool        RpUVAnimPluginAttach(void);
RtDictSchema* RpUVAnimGetDictSchema(void);
RwBool        RpMaterialUVAnimExists(const RpMaterial* material);
void          RpMaterialUVAnimAddAnimTime(RpMaterial* material, RwReal deltaTime);
void          RpMaterialUVAnimApplyUpdate(RpMaterial* material);
