#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/InputsDevice.hpp"

class COnxInputsDevice : public CInputsDevice {
public:
    COnxInputsDevice(void);
    virtual ~COnxInputsDevice(void) override;
    virtual void Sync(void) override;
    virtual bool Start(void) override;
    virtual void Stop(void) override;
};
