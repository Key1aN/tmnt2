#include "Core/StoragePaths.hpp"
#include "Mcp/McpBridgeCore.hpp"

#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::optional<std::filesystem::path> overrideRoot;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--root") == 0 && i + 1 < argc) {
            overrideRoot = std::filesystem::path(argv[++i]);
        } else if (std::strcmp(argv[i], "--http-url") == 0 && i + 1 < argc) {
            ++i; // Optional live bridge endpoint reserved for runtime forwarding.
        }
    }

    const std::filesystem::path exeDir =
        (argc > 0 && argv[0] != nullptr)
            ? std::filesystem::absolute(argv[0]).parent_path()
            : std::filesystem::current_path();
    auto paths = opennexus::StoragePaths::Resolve(exeDir, overrideRoot);
    opennexus::McpBridgeCore core(paths.modsDir, paths.modkitDir);

    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;
        std::string reply = core.HandleJsonRpc(line);
        if (!reply.empty()) {
            std::cout << reply << "\n" << std::flush;
        }
    }
    return 0;
}
