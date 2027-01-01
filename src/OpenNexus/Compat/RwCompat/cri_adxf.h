#pragma once

// Zero-CRIware ADXF compatibility stub for OpenNexus.
#include <cstdint>

#ifndef ADXF_FNAME_MAX
#define ADXF_FNAME_MAX 256
#endif

#ifndef ADXF_STAT_STOP
#define ADXF_STAT_STOP    0
#define ADXF_STAT_READING 1
#define ADXF_STAT_READEND 2
#define ADXF_STAT_ERROR   3
#endif

#ifndef ADXF_CALC_PTINFO_REAL_SIZE
#define ADXF_CALC_PTINFO_REAL_SIZE(n) (64 + (n) * 4)
#endif
#ifndef ADXF_CALC_PTINFO_SIZE
#define ADXF_CALC_PTINFO_SIZE(n) (64 + (n) * 4)
#endif

inline void ADXM_SetupThrd(void*) {}
inline void ADXM_ShutdownThrd(void) {}
inline void ADXM_ExecMain(void) {}

struct ADXF_OBJ { int unused = 0; };
using ADXF = ADXF_OBJ*;

inline void ADXF_Init(void) {}
inline void ADXF_Finish(void) {}
inline int32_t ADXF_LoadPartitionNw(int32_t, const char*, void*, void*) { return 0; }
inline int32_t ADXF_GetPtStat(int32_t) { return 3; } // complete
inline ADXF ADXF_OpenAfs(int32_t, int32_t) { return nullptr; }
inline void ADXF_Close(ADXF) {}
inline int32_t ADXF_ReadNw(ADXF, int32_t, void*) { return 0; }
inline int32_t ADXF_GetStat(ADXF) { return 3; }
inline int32_t ADXF_GetNumFiles(int32_t) { return 0; }
