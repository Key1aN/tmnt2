#pragma once

#include <string>

namespace opennexus {

struct OpenNexusUri {
    bool valid = false;
    std::string action; // "install" or "open"
    std::string id;
    std::string url;
    std::string sha256;
    std::string source;
};

class UriHandler {
public:
    static OpenNexusUri Parse(const std::string& uri);
    static bool RegisterDesktopHandler(const std::string& launcherExePath, std::string& outError);
};

} // namespace opennexus
