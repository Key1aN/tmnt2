#include "Runtime/OnxRuntime.hpp"
#include "System/OpenNexus/OnxFramework.hpp"

#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

static LONG WINAPI OnxUnhandledExceptionFilter(EXCEPTION_POINTERS* ep) {
    if (!ep || !ep->ExceptionRecord || !ep->ContextRecord) {
        return EXCEPTION_EXECUTE_HANDLER;
    }
    HANDLE process = GetCurrentProcess();
    HANDLE thread = GetCurrentThread();
    SymInitialize(process, nullptr, TRUE);

    std::fprintf(stderr, "\n[OpenNexus CRASH] code=0x%08lX addr=%p\n",
                 ep->ExceptionRecord->ExceptionCode,
                 ep->ExceptionRecord->ExceptionAddress);

    CONTEXT ctx = *ep->ContextRecord;
    STACKFRAME64 frame{};
    frame.AddrPC.Offset = ctx.Rip;
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Offset = ctx.Rbp;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Offset = ctx.Rsp;
    frame.AddrStack.Mode = AddrModeFlat;

    char symBuf[sizeof(SYMBOL_INFO) + 256]{};
    auto* sym = reinterpret_cast<SYMBOL_INFO*>(symBuf);
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    sym->MaxNameLen = 255;

    for (int i = 0; i < 16; ++i) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &ctx,
                         nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) {
            break;
        }
        if (frame.AddrPC.Offset == 0) break;
        DWORD64 disp = 0;
        IMAGEHLP_LINE64 line{};
        line.SizeOfStruct = sizeof(line);
        DWORD lineDisp = 0;
        const bool hasSym = SymFromAddr(process, frame.AddrPC.Offset, &disp, sym) != FALSE;
        const bool hasLine = SymGetLineFromAddr64(process, frame.AddrPC.Offset, &lineDisp, &line) != FALSE;
        if (hasSym && hasLine) {
            std::fprintf(stderr, "  #%02d %s+0x%llX (%s:%lu)\n",
                         i, sym->Name, static_cast<unsigned long long>(disp),
                         line.FileName, line.LineNumber);
        } else if (hasSym) {
            std::fprintf(stderr, "  #%02d %s+0x%llX\n",
                         i, sym->Name, static_cast<unsigned long long>(disp));
        } else {
            std::fprintf(stderr, "  #%02d 0x%llX\n",
                         i, static_cast<unsigned long long>(frame.AddrPC.Offset));
        }
    }
    std::fflush(stderr);
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

int main(int argc, char* argv[]) {
#if defined(_WIN32)
    SetUnhandledExceptionFilter(OnxUnhandledExceptionFilter);
#endif
    const auto opts = opennexus::ParseLaunchArgs(argc, argv);

    bool viewerMode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--viewer") == 0) {
            viewerMode = true;
            break;
        }
    }

    // Direct movie playback or asset viewer utility mode
    if (viewerMode || !opts.playMovie.empty()) {
        return opennexus::RunOpenNexusApp(opts);
    }

    // Real 64-bit TMNT2 gameplay engine via RW-compat shim + SDL3 platform layer
    COnxFramework::SetLaunchOptions(opts);
    return CFramework::StartAndRun() ? 0 : 1;
}
