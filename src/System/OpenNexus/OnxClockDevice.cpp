#include "OnxClockDevice.hpp"
#include "System/Common/SystemTime.hpp"

#include <ctime>

void COnxClockDevice::GetDateTime(CTimeObj& timeobj) {
    const std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    timeobj.Init(
        static_cast<int32>(tmBuf.tm_year + 1900),
        static_cast<int32>(tmBuf.tm_mon + 1),
        static_cast<int32>(tmBuf.tm_mday),
        static_cast<int32>(tmBuf.tm_hour),
        static_cast<int32>(tmBuf.tm_min),
        static_cast<int32>(tmBuf.tm_sec));
}
