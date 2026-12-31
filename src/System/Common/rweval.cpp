#include "rweval.hpp"
#include "Configure.hpp"

#include "rwcore.h"


static RwCameraEndUpdateFunc cameraEndUpdate = NULL;


static RwCamera*
rwNoEvalCameraEndUpdate(RwCamera* camera)
{
    RwStandardFunc CameraEndUpdateFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERAENDUPDATE]);
    ASSERT(CameraEndUpdateFunc != NULL);

    if (CameraEndUpdateFunc(NULL, camera, 0))
    {
        RWSRCGLOBAL(curCamera) = NULL;
        return camera;
    };

    return NULL;
};


void rwevalInitialize(void)
{
    cameraEndUpdate = &rwNoEvalCameraEndUpdate;
};


void rwevalTerminate(void)
{
    ;
};


RwCameraEndUpdateFunc rwevalGetCameraEndUpdateFunc(void)
{
    return cameraEndUpdate;
};