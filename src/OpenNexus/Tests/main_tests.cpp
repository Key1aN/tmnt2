#include "Assets/RetailUsaInstaller.hpp"
#include "Core/SemVer.hpp"
#include "Core/Sha256.hpp"
#include "Core/StoragePaths.hpp"
#include "Mod/ModManifest.hpp"
#include "Mod/ModRegistry.hpp"
#include "Modkit/ModkitExporter.hpp"
#include "Save/SaveConverter.hpp"
#include "Save/SaveProfileManager.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <miniz.h>

#include <cassert>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace opennexus;

namespace {

int g_failures = 0;

void Expect(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++g_failures;
    }
}

void WriteTextFile(const std::filesystem::path& p, const std::string& text) {
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    ofs << text;
}

bool CreateZipWithEntries(
    const std::filesystem::path& zipPath,
    const std::vector<std::pair<std::string, std::string>>& entries) {
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_file(&zip, zipPath.string().c_str(), 0)) return false;
    for (const auto& [name, content] : entries) {
        if (!mz_zip_writer_add_mem(&zip, name.c_str(), content.data(), content.size(), MZ_BEST_SPEED)) {
            mz_zip_writer_end(&zip);
            return false;
        }
    }
    bool ok = mz_zip_writer_finalize_archive(&zip);
    mz_zip_writer_end(&zip);
    return ok;
}

void TestSha256() {
    Expect(Sha256::HashString("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 empty");
    Expect(Sha256::HashString("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 abc");
}

void TestSemVer() {
    SemVer v;
    Expect(SemVer::Parse("1.0.0", v) && v.major == 1 && v.minor == 0 && v.patch == 0, "SemVer parse 1.0.0");
    Expect(SemVer::SatisfiesRange(v, "1.x"), "SemVer 1.0.0 satisfies 1.x");
    Expect(SemVer::SatisfiesRange(v, "^1.0.0"), "SemVer 1.0.0 satisfies ^1.0.0");
    Expect(SemVer::SatisfiesRange(v, ">=1.0.0 <2.0.0"), "SemVer range AND");
    Expect(!SemVer::SatisfiesRange(v, "^2.0.0"), "SemVer 1.0.0 rejects ^2.0.0");
}

void TestStoragePaths() {
    auto tmp = std::filesystem::temp_directory_path() / "opennexus_unit_paths";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);

    auto stdPaths = StoragePaths::Resolve(tmp);
    Expect(!stdPaths.isPortable, "Standard mode without portable.txt");

    std::string err;
    Expect(StoragePaths::CreatePortableMarker(tmp, err), "Create portable.txt");
    auto portPaths = StoragePaths::Resolve(tmp);
    Expect(portPaths.isPortable && portPaths.root == tmp, "Portable mode with portable.txt");
    Expect(portPaths.EnsureDirectories(err), "EnsureDirectories");
    Expect(std::filesystem::exists(tmp / "modkit"), "modkit dir created");
    std::filesystem::remove_all(tmp, ec);
}

void TestDualModeVfsAndModRegistry() {
    auto tmp = std::filesystem::temp_directory_path() / "opennexus_unit_vfs";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);

    auto baseDir = tmp / "base";
    auto modsDir = tmp / "mods";
    auto coreDir = tmp / "core_modules";
    std::filesystem::create_directories(baseDir);
    std::filesystem::create_directories(modsDir);
    std::filesystem::create_directories(coreDir);

    WriteTextFile(baseDir / "data" / "shared.txt", "from-base");
    WriteTextFile(baseDir / "data" / "only_base.txt", "base-only");

    // 1. Loose folder mod (human-made)
    WriteTextFile(modsDir / "mod_loose" / "mod.json", R"({
        "id": "a.loose",
        "name": "Loose Mod",
        "version": "1.0.0",
        "engine_api": "1.x",
        "ai_assisted": false,
        "screenshots": ["shot1.png"]
    })");
    WriteTextFile(modsDir / "mod_loose" / "data" / "shared.txt", "from-loose");

    // 2. Direct-mounted .onx bundle (AI-assisted, overrides loose)
    Expect(CreateZipWithEntries(modsDir / "b_ai.onx", {
        {"mod.json", R"({
            "id": "b.onx_ai",
            "name": "ONX AI Mod",
            "version": "1.2.0",
            "engine_api": "^1.0.0",
            "icon": "icon.png",
            "banner": "banner.png",
            "screenshots": ["s1.png", "s2.png"],
            "ai_assisted": true,
            "ai_disclosure": "Luau & JSON balancing"
        })"},
        {"data/shared.txt", "from-onx"},
        {"data/onx_only.txt", "onx-direct-mount"}
    }), "Create .onx bundle");

    // 3. Direct-mounted .zip bundle
    Expect(CreateZipWithEntries(modsDir / "c_zip.zip", {
        {"mod.json", R"({
            "id": "c.zip_mod",
            "name": "ZIP Mod",
            "version": "0.9.0",
            "engine_api": "1.0",
            "ai_assisted": false
        })"},
        {"data/zip_only.txt", "zip-direct-mount"}
    }), "Create .zip bundle");

    // 4. Superseded standalone mod (graduated into core_modules/)
    WriteTextFile(coreDir / "core_widescreen" / "mod.json", R"({
        "id": "core.widescreen",
        "name": "Core Widescreen",
        "version": "1.0.0",
        "engine_api": "1.x",
        "supersedes": ["d.old_widescreen"]
    })");
    WriteTextFile(modsDir / "old_ws" / "mod.json", R"({
        "id": "d.old_widescreen",
        "name": "Old Widescreen",
        "version": "0.5.0",
        "engine_api": "1.x"
    })");

    ModRegistry reg;
    Expect(reg.Scan(modsDir, coreDir, "1.0.0", "0.1.0"), "ModRegistry Scan");
    Expect(reg.Entries().size() == 4, "4 mods discovered");

    Expect(reg.FilterIndices(AiFilterMode::All).size() == 4, "AI filter All");
    Expect(reg.FilterIndices(AiFilterMode::HideAiAssisted).size() == 3, "AI filter Hide");
    Expect(reg.FilterIndices(AiFilterMode::AiAssistedOnly).size() == 1, "AI filter Only");

    // Verify superseded mod is auto-disabled
    bool foundSuperseded = false;
    for (const auto& e : reg.Entries()) {
        if (e.manifest.id == "d.old_widescreen") {
            foundSuperseded = true;
            Expect(!e.enabled && e.status == ModStatus::SupersededByEngine, "Superseded mod auto-disabled");
        }
    }
    Expect(foundSuperseded, "Found superseded mod entry");

    VirtualFileSystem vfs;
    std::vector<VfsConflict> conflicts;
    std::string err;
    Expect(reg.BuildVfs(baseDir, vfs, conflicts, err), "BuildVfs succeeded");

    auto shared = vfs.ReadTextFile("data/shared.txt", err);
    Expect(shared.has_value() && *shared == "from-onx", "Priority override resolved from .onx bundle");
    auto onxOnly = vfs.ReadTextFile("data/onx_only.txt", err);
    Expect(onxOnly.has_value() && *onxOnly == "onx-direct-mount", "Direct-mount .onx read without unpacking");
    auto zipOnly = vfs.ReadTextFile("data/zip_only.txt", err);
    Expect(zipOnly.has_value() && *zipOnly == "zip-direct-mount", "Direct-mount .zip read without unpacking");
    auto baseOnly = vfs.ReadTextFile("data/only_base.txt", err);
    Expect(baseOnly.has_value() && *baseOnly == "base-only", "Fallback to base/");
    Expect(!conflicts.empty(), "File overlap conflict detected");

    // Export modkit and verify AGENTS.md + catalogs
    auto mk = ModkitExporter::Export(baseDir, tmp / "modkit");
    Expect(mk.ok && std::filesystem::exists(tmp / "modkit" / "AGENTS.md") &&
           std::filesystem::exists(tmp / "modkit" / "catalogs" / "files.json"), "ModkitExporter outputs");

    std::filesystem::remove_all(tmp, ec);
}

void TestSaveConversionAndDifficultyClamping() {
    ModernSaveData orig = ModernSaveData::CreateDefault("vanilla");
    orig.payload.option.play.difficulty = 4; // legacy Extreme
    auto legacyBytes = orig.ToLegacyBinary();
    Expect(legacyBytes.size() == 1412, "Legacy wrapped save is 1412 bytes");

    ModernSaveData imported;
    std::string err;
    Expect(ModernSaveData::FromLegacyBinary(legacyBytes, "vanilla", imported, err), "Parse legacy binary");
    Expect(imported.payload.option.play.difficulty == 2, "Clamp difficulty 4 -> 2 (Hard)");
    Expect(imported.normalizedFromLegacyDifficulty.has_value() && *imported.normalizedFromLegacyDifficulty == 4,
           "Record original normalized difficulty");

    const std::string jsonStr = imported.ToJsonString();
    ModernSaveData roundTrip;
    Expect(ModernSaveData::FromJsonString(jsonStr, roundTrip, err), "JSON save round-trip parse");
    Expect(roundTrip.payload.option.play.difficulty == 2, "Round-trip difficulty remains 2");
    Expect(std::memcmp(roundTrip.payload.recordRaw, orig.payload.recordRaw, sizeof(orig.payload.recordRaw)) == 0,
           "Round-trip recordRaw byte-exact");

    // Test difficulty 3 and 5 clamping
    std::optional<int> norm;
    Expect(ModernSaveData::NormalizeDifficulty(3, norm) == 2 && norm == 3, "Clamp 3 -> 2");
    Expect(ModernSaveData::NormalizeDifficulty(5, norm) == 2 && norm == 5, "Clamp 5 -> 2");
    Expect(ModernSaveData::NormalizeDifficulty(0, norm) == 0 && !norm.has_value(), "Vanilla 0 untouched");
    Expect(ModernSaveData::NormalizeDifficulty(2, norm) == 2 && !norm.has_value(), "Vanilla 2 untouched");
}

int RunE2E(const std::string& mode, const std::vector<std::string>& args) {
    if (mode == "folder" && args.size() == 2) {
        std::filesystem::path src = args[0];
        std::filesystem::path dst = args[1];
        auto res = RetailUsaInstaller::InstallFromFolder(src, dst / "base", dst / "modkit");
        if (!res.ok) {
            std::cerr << "[E2E FAIL] folder: " << res.error << "\n";
            return 1;
        }
        auto vr = RetailUsaInstaller::VerifyBase(dst / "base");
        std::cout << "[E2E OK] folder tmnt_sha256=" << res.tmntDatSha256
                  << " files=" << res.manifestFileCount
                  << " verify=" << (vr.ok ? "PASS" : "FAIL")
                  << " checked=" << vr.filesChecked << "\n";
        return vr.ok ? 0 : 1;
    }
    if (mode == "isos" && args.size() == 4) {
        std::filesystem::path dst = args[3];
        auto res = RetailUsaInstaller::InstallFromIsos(args[0], args[1], args[2], dst / "base", dst / "modkit");
        if (!res.ok) {
            std::cerr << "[E2E FAIL] isos: " << res.error << "\n";
            return 1;
        }
        auto vr = RetailUsaInstaller::VerifyBase(dst / "base");
        std::cout << "[E2E OK] isos tmnt_sha256=" << res.tmntDatSha256
                  << " files=" << res.manifestFileCount
                  << " verify=" << (vr.ok ? "PASS" : "FAIL")
                  << " checked=" << vr.filesChecked << "\n";
        return vr.ok ? 0 : 1;
    }
    if (mode == "save" && args.size() == 2) {
        SaveProfileManager mgr(std::filesystem::path(args[1]) / "saves");
        ModernSaveData imported;
        std::string err;
        if (!mgr.ImportLegacySaveIntoProfile(args[0], "vanilla", imported, err)) {
            std::cerr << "[E2E FAIL] save: " << err << "\n";
            return 1;
        }
        auto s = imported.ComputeSummary();
        std::cout << "[E2E OK] save difficulty=" << imported.payload.option.play.difficulty
                  << " secrets=" << s.secretsUnlocked
                  << " antiques=" << s.antiquesCollected
                  << " db=" << s.databaseEntries << "\n";
        return 0;
    }
    std::cerr << "Invalid --e2e arguments.\n";
    return 1;
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc >= 3 && std::strcmp(argv[1], "--e2e") == 0) {
        std::vector<std::string> rest;
        for (int i = 3; i < argc; ++i) rest.emplace_back(argv[i]);
        return RunE2E(argv[2], rest);
    }

    TestSha256();
    TestSemVer();
    TestStoragePaths();
    TestDualModeVfsAndModRegistry();
    TestSaveConversionAndDifficultyClamping();

    if (g_failures > 0) {
        std::cerr << g_failures << " test(s) FAILED.\n";
        return 1;
    }
    std::cout << "All OpenNexus Phase 1 unit tests PASSED.\n";
    return 0;
}
