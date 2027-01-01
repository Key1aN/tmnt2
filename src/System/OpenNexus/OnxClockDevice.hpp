#pragma once

#include "System/Common/Typedefs.hpp"
#include "System/Common/ClockDevice.hpp"

class COnxClockDevice : public IClockDevice {
public:
    COnxClockDevice(void) = default;
    virtual ~COnxClockDevice(void) override = default;
    virtual void GetDateTime(CTimeObj& timeobj) override;
};
