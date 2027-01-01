#pragma once

#include <filesystem>
#include <string>

namespace opennexus {

struct OnxLaunchOptions {
    std::filesystem::path rootDir;
    std::string profile = "vanilla";
    bool safeMode = false;
    bool headless = false;
    std::string devStage;
    std::string playMovie;
    int smokeFrames = 0;
    std::filesystem::path screenshotPath;
    std::string injectInput;
    int width = 1280;
    int height = 720;
};

int RunOpenNexusApp(const OnxLaunchOptions& opts);
OnxLaunchOptions ParseLaunchArgs(int argc, char* argv[]);

} // namespace opennexus
