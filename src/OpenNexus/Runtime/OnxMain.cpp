#include "Runtime/OnxRuntime.hpp"
#include "System/OpenNexus/OnxFramework.hpp"

#include <cstring>

int main(int argc, char* argv[]) {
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
