#pragma once

// Zero-CRIware ADXT compatibility stub for OpenNexus.
#include <cstdint>

struct ADXT_OBJ { int unused = 0; };
using ADXT = ADXT_OBJ*;

inline void ADXT_Init(void) {}
inline void ADXT_Finish(void) {}
inline ADXT ADXT_Create(int32_t, void*, int32_t) { return nullptr; }
inline void ADXT_Destroy(ADXT) {}
inline void ADXT_StartFname(ADXT, const char*) {}
inline void ADXT_Stop(ADXT) {}
inline int32_t ADXT_GetStat(ADXT) { return 0; }
inline void ADXT_SetOutVol(ADXT, int32_t) {}
