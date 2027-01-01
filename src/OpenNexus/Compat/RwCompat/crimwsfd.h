#pragma once

// Zero-CRIware MWSFD compatibility stub for OpenNexus (movies use pl_mpeg + libvorbis).
#include <cstdint>

using CriSint8 = int8_t;
using CriUint8 = uint8_t;
using CriSint32 = int32_t;
using CriUint32 = uint32_t;

struct MWPLY_OBJ { int unused = 0; };
using MWPLY = MWPLY_OBJ*;

struct MwsfdFrmObj {
    void*   bufadr = nullptr;
    int32_t width = 0;
    int32_t height = 0;
    int32_t fno = 0;
};

struct MwsfdCrePrm {
    int32_t ftype = 0;
    int32_t max_bps = 0;
    int32_t max_width = 0;
    int32_t max_height = 0;
    int32_t nfrm_pool_wk = 0;
    int32_t max_stm = 0;
    void*   work = nullptr;
    int32_t wksize = 0;
    int32_t compo_mode = 0;
    int32_t ftype_audio = 0;
};

struct MwsfdInitPrm {
    int32_t vhz = 6000;
    int32_t disp_cycle = 1;
    int32_t disp_latency = 0;
    int32_t skip_type = 0;
};

enum MwsfdStat {
    MWSFD_STAT_STOP    = 0,
    MWSFD_STAT_PREP    = 1,
    MWSFD_STAT_PLAYING = 2,
    MWSFD_STAT_PLAYEND = 3,
    MWSFD_STAT_ERROR   = 4
};

#ifndef MWSFD_VHZ_50_00
#define MWSFD_VHZ_50_00  5000
#define MWSFD_VHZ_59_94  5994
#define MWSFD_FTYPE_SFD  0
#define MWSFD_COMPO_AUTO 0
#define MWSFD_OUTVOL_MIN (-960)
#define MWD_PLY_STAT_STOP    MWSFD_STAT_STOP
#define MWD_PLY_STAT_PREP    MWSFD_STAT_PREP
#define MWD_PLY_STAT_PLAYING MWSFD_STAT_PLAYING
#define MWD_PLY_STAT_PLAYEND MWSFD_STAT_PLAYEND
#define MWD_PLY_STAT_ERROR   MWSFD_STAT_ERROR
#endif

inline void mwPlyInitSfdFx(void*) {}
inline void mwPlyFinishSfdFx(void) {}
inline void mwPlyExecSvrHndl(void) {}
inline void mwPlyStartFname(MWPLY, const char*) {}
inline void mwPlyStartAfs(MWPLY, int32_t, int32_t) {}
inline void mwPlyStop(MWPLY) {}
inline void mwPlyDestroy(MWPLY) {}
inline MWPLY mwPlyCreateSofdec(MwsfdCrePrm*) { return nullptr; }
inline int32_t mwPlyCalcWorkCprmSfd(MwsfdCrePrm*) { return 1024; }
inline MwsfdStat mwPlyGetStat(MWPLY) { return MWSFD_STAT_STOP; }
inline void mwPlyGetTime(MWPLY, int32_t*, int32_t*) {}
inline void mwPlyGetCurFrm(MWPLY, MwsfdFrmObj*) {}
inline void mwPlyRelCurFrm(MWPLY) {}
inline void mwPlyRelCurFrm(MWPLY, MwsfdFrmObj*) {}
inline void mwPlySetOutVol(MWPLY, int32_t) {}
inline void mwPlyGetFrame(MWPLY, MwsfdFrmObj*) {}
inline void mwPlyRelFrame(MWPLY, MwsfdFrmObj*) {}
