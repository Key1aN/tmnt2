#include "System/Common/Typedefs.hpp"
#include "System/Common/Sound/SdDrv.hpp"
#include "System/OpenNexus/OnxSoundDevice.hpp"

void SdDrvLoad(int32, int32, int32) {}
void SdDrvCodeSet(int32, uint32, uint32, uint32) {}
bool SdDrvPlaybackCheck(int32) { return false; }
bool SdDrvVoiceBusyCheck(void) { return false; }
int32 SdDrvGetLoadInfo(void) { return 0; }
int32 SdDrvVoxCodeCheck(int32) { return 0; }
void SdDrvInitialize(void) {}
void SdDrvTerminate(void) {}
void SdDrvOptFlagSet(uint32) {}
void SdDrvAutoFadeOut(void) {}
void SdDrvSetVolume(int32, int32) {}
void SdDrvSetPan(int32, int32) {}
void SdDrvPause(void) {}
void SdDrvResume(void) {}
void SdDrvPeriodic(void) {}
