#include "Converter/LegacyModConverter.hpp"

#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::filesystem::path inputPath;
    std::filesystem::path outDir = "mods";
    std::filesystem::path modkitDir;
    std::string preset;
    std::string modId;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            std::cout << "Usage:\n"
                      << "  opennexus-convert <input.t2mod|input.lpac> --out <mods_dir> [--modkit <dir>] [--id <mod_id>]\n"
                      << "  opennexus-convert --preset <ultimate_slashuur|extended_difficulties|cold_breath> --out <mods_dir>\n";
            return 0;
        } else if (std::strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            outDir = argv[++i];
        } else if (std::strcmp(argv[i], "--modkit") == 0 && i + 1 < argc) {
            modkitDir = argv[++i];
        } else if (std::strcmp(argv[i], "--preset") == 0 && i + 1 < argc) {
            preset = argv[++i];
        } else if (std::strcmp(argv[i], "--id") == 0 && i + 1 < argc) {
            modId = argv[++i];
        } else if (inputPath.empty()) {
            inputPath = argv[i];
        }
    }

    opennexus::LegacyConvertReport rep;
    if (!preset.empty()) {
        rep = opennexus::LegacyModConverter::GenerateLegacyPresetMod(preset, outDir, modkitDir);
    } else if (!inputPath.empty()) {
        const std::string ext = inputPath.extension().string();
        if (ext == ".lpac" || ext == ".LPAC") {
            rep = opennexus::LegacyModConverter::ConvertStandaloneLpac(inputPath, modId, outDir, modkitDir);
        } else {
            rep = opennexus::LegacyModConverter::ConvertT2ModPackage(inputPath, outDir, modkitDir);
        }
    } else {
        std::cerr << "Error: specify an input file or --preset.\n";
        return 1;
    }

    if (rep.ok) {
        std::cout << "[OK] Converted '" << rep.modId << "' -> " << rep.outputModDir.string()
                  << " (assets=" << rep.convertedAssets << ")\n";
        return 0;
    }
    std::cerr << "[FAIL] " << rep.error << "\n";
    return 1;
}
