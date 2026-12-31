#include "Modkit/ModValidator.hpp"

#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::filesystem::path modPath;
    std::filesystem::path modkitDir;
    bool jsonOutput = false;
    bool strictRetail = true;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--json") == 0) {
            jsonOutput = true;
        } else if (std::strcmp(argv[i], "--strict-retail-check") == 0) {
            strictRetail = true;
        } else if (std::strcmp(argv[i], "--modkit") == 0 && i + 1 < argc) {
            modkitDir = argv[++i];
        } else if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            std::cout << "Usage: opennexus-check <mod_folder_or_onx> [--modkit <dir>] [--json] [--strict-retail-check]\n";
            return 0;
        } else if (modPath.empty()) {
            modPath = argv[i];
        }
    }

    if (modPath.empty()) {
        std::cerr << "Usage: opennexus-check <mod_folder_or_onx> [--modkit <dir>] [--json] [--strict-retail-check]\n";
        return 1;
    }

    auto report = opennexus::ModValidator::Validate(modPath, modkitDir, strictRetail);
    if (jsonOutput) {
        std::cout << report.ToJsonString();
    } else {
        std::cout << (report.ok ? "[OK] " : "[FAIL] ") << report.modId
                  << " (" << report.durationMs << " ms, "
                  << report.errors.size() << " errors, "
                  << report.warnings.size() << " warnings)\n";
        for (const auto& e : report.errors) {
            std::cout << "  ERROR " << e.file << ":" << e.line << " [" << e.code << "] " << e.message << "\n";
        }
        for (const auto& w : report.warnings) {
            std::cout << "  WARN  " << w.file << ":" << w.line << " [" << w.code << "] " << w.message << "\n";
        }
    }
    return report.ok ? 0 : 1;
}
