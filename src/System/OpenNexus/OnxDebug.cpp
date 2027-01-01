#include "OnxDebug.hpp"
#include "System/Common/Typedefs.hpp"
#include "System/Common/Debug.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>

namespace {

void OnxOutput(const char* fname, int32 fline, const char* format, ...) {
    va_list args;
    va_start(args, format);
    if (fname) {
        std::fprintf(stderr, "[%s:%d] ", fname, fline);
    }
    std::vfprintf(stderr, format ? format : "", args);
    va_end(args);
}

void OnxFatal(const char* reason, ...) {
    va_list args;
    va_start(args, reason);
    std::fprintf(stderr, "[OpenNexus FATAL] ");
    std::vfprintf(stderr, reason ? reason : "unknown", args);
    std::fprintf(stderr, "\n");
    va_end(args);
    std::fflush(stderr);
    std::abort();
}

} // namespace

void COnxDebug::Initialize(void) {
    CDebug::Output = OnxOutput;
    CDebug::Fatal = OnxFatal;
}

void COnxDebug::Terminate(void) {
    CDebug::Output = nullptr;
    CDebug::Fatal = nullptr;
}
