#include "Android/AndroidPlatform.hpp"
#include "Assets/AudioBankExtractor.hpp"
#include "Assets/LpacReader.hpp"
#include "Assets/Ps2DvdImporter.hpp"
#include "Assets/RetailEuInstaller.hpp"
#include "Assets/RetailUsaInstaller.hpp"
#include "Assets/RwMeshToGlb.hpp"
#include "Assets/RwTextureToPng.hpp"
#include "Assets/SfdRemuxer.hpp"
#include "Assets/UiTimeline.hpp"
#include "Assets/WavOggWriter.hpp"
#include "Audio/AudioEngine.hpp"
#include "Browser/ModCatalog.hpp"
#include "Browser/UriHandler.hpp"
#include "Collision/BvhCollider.hpp"
#include "Compat/RwCompat/rpcollis.h"
#include "Compat/RwCompat/rphanim.h"
#include "Compat/RwCompat/rpworld.h"
#include "Compat/RwCompat/rt2d.h"
#include "Compat/RwCompat/rt2danim.h"
#include "Compat/RwCompat/rwcore.h"
#include "Converter/LegacyModConverter.hpp"
#include "Core/SemVer.hpp"
#include "Core/Sha256.hpp"
#include "Core/StoragePaths.hpp"
#include "LevelBuilder/LevelBuilder.hpp"
#include "Mcp/McpBridgeCore.hpp"
#include "Mcp/McpHttpServer.hpp"
#include "System/Common/Typedefs.hpp"
#include "Game/System/Utils/MathFunction.hpp"
#include "Math/DetMath.hpp"
#include "Mod/ContentRegistries.hpp"
#include "Mod/JsonPatcher.hpp"
#include "Mod/ModConfigSchema.hpp"
#include "Mod/ModManifest.hpp"
#include "Mod/ModPackager.hpp"
#include "Mod/ModProfileManager.hpp"
#include "Mod/ModRegistry.hpp"
#include "Modkit/AiClientConfigurator.hpp"
#include "Modkit/AiContextPack.hpp"
#include "Modkit/ModkitExporter.hpp"
#include "Modkit/ModValidator.hpp"
#include "Net/CoopProtocol.hpp"
#include "Net/CoopTransport.hpp"
#include "Render/GraphicsOptions.hpp"
#include "Render/RenderBackend.hpp"
#include "Save/SaveConverter.hpp"
#include "Save/SaveProfileManager.hpp"
#include "Script/LuauRuntime.hpp"
#include "Script/OnxApiReflection.hpp"
#include "Social/AchievementManager.hpp"
#include "Social/DiscordPresence.hpp"
#include "Studio/FileWatcher.hpp"
#include "Studio/StudioSession.hpp"
#include "Text/FontEngine.hpp"
#include "Video/OnxMoviePlayer.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <miniz.h>

#include <cassert>
#include <chrono>
#include <thread>
#include <cmath>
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

void TestDetMathAndDecoupledGameMath64() {
    constexpr double kPi = 3.14159265358979323846;
    Sha256 sha;
    auto feedFloat = [&](float v) {
        uint32_t bits = 0;
        std::memcpy(&bits, &v, sizeof(bits));
        sha.Update(&bits, sizeof(bits));
    };

    double maxErr = 0.0;
    for (int i = -200; i <= 200; ++i) {
        const float x = static_cast<float>(i) * 0.05f;
        const float s = DetMath::Sin(x);
        const float c = DetMath::Cos(x);
        const float sq = DetMath::Sqrt(DetMath::Fabs(x));
        const float fm = DetMath::Fmod(x, 1.37f);
        feedFloat(s);
        feedFloat(c);
        feedFloat(sq);
        feedFloat(fm);
        maxErr = std::max(maxErr, std::fabs(static_cast<double>(s) - std::sin(static_cast<double>(x))));
        maxErr = std::max(maxErr, std::fabs(static_cast<double>(c) - std::cos(static_cast<double>(x))));
        if (i >= -19 && i <= 19) {
            const float u = static_cast<float>(i) * 0.05f;
            const float as = DetMath::ASin(u);
            const float ac = DetMath::ACos(u);
            feedFloat(as);
            feedFloat(ac);
            maxErr = std::max(maxErr, std::fabs(static_cast<double>(as) - std::asin(static_cast<double>(u))));
            maxErr = std::max(maxErr, std::fabs(static_cast<double>(ac) - std::acos(static_cast<double>(u))));
        }
    }
    Expect(maxErr < 1e-4, "DetMath max trig error < 1e-4 (got " + std::to_string(maxErr) + ")");
    Expect(std::fabs(DetMath::ATan2(1.0f, 1.0f) - (kPi * 0.25)) < 1e-4, "DetMath ATan2(1,1) ~ pi/4");

    DetMath::Prng prng;
    prng.Seed(0x2004u);
    uint32_t r1 = prng.Next();
    uint32_t r2 = prng.Next();
    prng.Seed(0x2004u);
    Expect(prng.Next() == r1 && prng.Next() == r2, "DetMath Prng repeatable");

    // Exercise decoupled 64-bit src/Game/System/Utils/MathFunction.cpp (OPENNEXUS_NO_RWSDK)
    Math::SRand(12345u);
    float rf = Math::RandFloat();
    Expect(rf >= 0.0f && rf <= 1.0f, "Math::RandFloat in [0,1]");

    RwV3d a{1.0f, 2.0f, 3.0f};
    RwV3d b{4.0f, -5.0f, 6.0f};
    RwV3d c{};
    Math::Vec3_Cross(&c, &a, &b);
    Expect(std::fabs(Math::Vec3_Dot(&c, &a)) < 1e-4f, "Game Math::Vec3_Cross orthogonal to input");

    RwMatrix mat{};
    RwMatrixSetIdentity(&mat);
    Math::Matrix_RotateY(&mat, 1.5707963f);
    RwV3d outV{};
    RwV3dTransformVectors(&outV, &Math::VECTOR3_AXIS_X, 1, &mat);
    Expect(Math::Vec3_Length(&outV) > 0.99f && Math::Vec3_Length(&outV) < 1.01f, "Game RwMatrix rotate preserves length");

    const std::string detHash = sha.FinalizeHex();
    std::cout << "[INFO] DetMath IEEE-754 hash: " << detHash << "\n";
}

void TestWavOggAndAudioEngineLooping() {
    auto tmp = std::filesystem::temp_directory_path() / "opennexus_unit_audio";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    std::filesystem::create_directories(tmp, ec);

    // Generate 1 second 22050Hz stereo sine wave with loop [2205, +11025]
    constexpr uint32_t kRate = 22050;
    constexpr uint16_t kCh = 2;
    constexpr std::size_t kFrames = 22050;
    std::vector<int16_t> pcm(kFrames * kCh);
    for (std::size_t i = 0; i < kFrames; ++i) {
        int16_t s = static_cast<int16_t>(12000.0 * std::sin(2.0 * 3.14159265358979323846 * 440.0 * i / kRate));
        pcm[i * 2 + 0] = s;
        pcm[i * 2 + 1] = static_cast<int16_t>(-s);
    }

    const auto wavPath = tmp / "loop.wav";
    const auto oggPath = tmp / "loop.ogg";
    std::string err;
    Expect(WavOggWriter::WriteWavPcm16(wavPath, pcm.data(), pcm.size(), kRate, kCh, 2205, 11025, err), "Write looping WAV");
    Expect(WavOggWriter::WriteOggVorbisPcm16(oggPath, pcm.data(), kFrames, kRate, kCh, 0.5f, 2205, 11025, err), "Write looping OGG");

    auto readAll = [](const std::filesystem::path& p) {
        std::ifstream ifs(p, std::ios::binary | std::ios::ate);
        std::vector<uint8_t> b(static_cast<std::size_t>(ifs.tellg()));
        ifs.seekg(0, std::ios::beg);
        ifs.read(reinterpret_cast<char*>(b.data()), static_cast<std::streamsize>(b.size()));
        return b;
    };

    DecodedAudio decWav, decOgg;
    Expect(WavOggWriter::ReadWavPcm16(readAll(wavPath), decWav, err), "Read WAV back");
    Expect(decWav.loopStartSample == 2205 && decWav.loopLengthSamples == 11025, "WAV loop metadata preserved");
    Expect(WavOggWriter::ReadOggVorbisPcm16(readAll(oggPath), decOgg, err), "Read OGG back");
    Expect(decOgg.loopStartSample == 2205 && decOgg.loopLengthSamples == 11025, "OGG LOOPSTART/LOOPLENGTH preserved");

    // Mount inside a direct-mounted .onx bundle & render through headless AudioEngine across loop boundary
    const auto onxPath = tmp / "music_mod.onx";
    {
        auto oggBytes = readAll(oggPath);
        std::string oggStr(reinterpret_cast<const char*>(oggBytes.data()), oggBytes.size());
        Expect(CreateZipWithEntries(onxPath, {
            {"mod.json", R"({"id":"test.audio","name":"Audio Test","version":"1.0.0","engine_api":"1.x"})"},
            {"audio/bgm/test_loop.ogg", oggStr}
        }), "Create .onx audio bundle");
    }

    VirtualFileSystem vfs;
    Expect(vfs.MountZipBundle("test.audio", onxPath, err), "Mount .onx audio bundle");

    AudioEngine engine;
    Expect(engine.InitializeHeadless(kRate), "AudioEngine headless init");
    Expect(engine.PlayBgmFromVfs(vfs, "audio/bgm/test_loop.ogg", err), "PlayBgmFromVfs from .onx");

    // Render 1.5 seconds (past loopEnd=13230 frames) and verify seamless looping
    std::vector<float> mixed(33075 * 2, 0.0f);
    engine.RenderFrames(mixed.data(), 33075);
    Expect(engine.BgmLoopCount() >= 1, "BGM seamlessly looped at least once");
    float peakTail = 0.0f;
    for (std::size_t i = 30000 * 2; i < mixed.size(); ++i) peakTail = std::max(peakTail, std::fabs(mixed[i]));
    Expect(peakTail > 0.05f, "Looping BGM audio remains non-silent after loop boundary");

    engine.Shutdown();
    std::filesystem::remove_all(tmp, ec);
}


void TestPhase3Systems() {
    // 1. Two-tier GraphicsOptions presets + JSON round-trip
    GraphicsOptions opts;
    opts.ApplyPreset(GraphicsPreset::Classic2004);
    Expect(!opts.advanced.softPcfShadows && opts.advanced.classicCircleShadows, "Classic2004 preset");
    opts.ApplyPreset(GraphicsPreset::ModernRemasteredGTX1060);
    Expect(opts.advanced.softPcfShadows && opts.advanced.fresnelRimLighting && opts.advanced.hemisphereBounceLighting,
           "ModernRemasteredGTX1060 preset");
    GraphicsOptions parsed;
    std::string err;
    Expect(GraphicsOptions::FromJsonString(opts.ToJsonString(), parsed, err), "GraphicsOptions JSON round-trip");
    Expect(parsed.preset == GraphicsPreset::ModernRemasteredGTX1060 && parsed.advanced.toonBands == 3,
           "GraphicsOptions values preserved");

    // 2. GLB round-trip preserving collision material names + BVH collider surface tags
    ConvertedMesh mesh;
    mesh.name = "test_stage";
    MeshPrimitive floorPrim;
    floorPrim.materialName = "water";
    floorPrim.positions = {-10,0,-10, 10,0,-10, 10,0,10, -10,0,10};
    floorPrim.normals = {0,1,0, 0,1,0, 0,1,0, 0,1,0};
    floorPrim.uvs = {0,0, 1,0, 1,1, 0,1};
    floorPrim.indices = {0,2,1, 0,3,2};
    mesh.primitives.push_back(floorPrim);

    MeshPrimitive wallPrim;
    wallPrim.materialName = "jump";
    wallPrim.positions = {5,0,-5, 5,0,5, 5,10,5, 5,10,-5};
    wallPrim.normals = {-1,0,0, -1,0,0, -1,0,0, -1,0,0};
    wallPrim.uvs = {0,0, 1,0, 1,1, 0,1};
    wallPrim.indices = {0,1,2, 0,2,3};
    mesh.primitives.push_back(wallPrim);

    auto tmpGlb = std::filesystem::temp_directory_path() / "opennexus_unit_mesh.glb";
    Expect(RwMeshToGlb::WriteGlb(tmpGlb, mesh, err), "Write GLB");
    ConvertedMesh loaded;
    Expect(RwMeshToGlb::LoadGlbFile(tmpGlb, loaded, err), "Load GLB back");
    Expect(loaded.primitives.size() == 2 && loaded.primitives[0].materialName == "water" &&
           loaded.primitives[1].materialName == "jump", "GLB preserved material names");
    std::error_code ec;
    std::filesystem::remove(tmpGlb, ec);

    BvhCollider bvh;
    bvh.BuildFromMesh(loaded);
    CollisionHit hit;
    Expect(bvh.IntersectLine({0, 5, 0}, {0, -5, 0}, hit) && hit.attribute == SurfaceAttribute::Water,
           "BVH line hit detected water surface tag");
    CollisionHit wallHit;
    RwV3d vel{-1.0f, 0.0f, 0.0f}; // matches MapCollision.cpp face-to-face dot > cos(135 deg)
    Expect(bvh.IntersectSphere({4.5f, 3.0f, 0.0f}, 1.0f, &vel, kCollCheckWallJump, hit, &wallHit) &&
           wallHit.attribute == SurfaceAttribute::Jump, "BVH sphere wall-jump detected jump tag");

    // 3. UI Timeline widescreen anchor evaluation
    UiElement el;
    el.id = "hud_left";
    el.anchor = UiAnchor::TopLeft;
    el.x = 20.0f; el.y = 10.0f; el.w = 100.0f; el.h = 30.0f;
    UiRect rSafe = UiTimeline::EvaluateElementRect(el, 0.0f, 1280.0f, 720.0f, UiAlignment::Center4x3Safe);
    UiRect rWide = UiTimeline::EvaluateElementRect(el, 0.0f, 1280.0f, 720.0f, UiAlignment::WidescreenEdge);
    Expect(rWide.x < rSafe.x, "WidescreenEdge pins TopLeft element further left than Center4x3Safe");

    // 4. UTF-8, Persian/Arabic shaping & RTL visual reordering
    const std::string persian = "\xD8\xB3\xD9\x84\xD8\xA7\xD9\x85 2004"; // "سلام 2004"
    auto visual = FontEngine::PrepareVisualText(persian);
    Expect(!visual.empty() && FontEngine::ContainsRtl(visual), "Persian RTL text shaped & reordered");
    // Verify embedded digits "2004" stayed LTR
    std::string visUtf8 = FontEngine::EncodeUtf8(visual);
    Expect(visUtf8.find("2004") != std::string::npos, "Embedded LTR digits preserved in RTL line");

    // Optional TrueType atlas check if system font is present
    const char* sysFonts[] = {
        "C:\\Windows\\Fonts\\tahoma.ttf",
        "C:\\Windows\\Fonts\\arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
    };
    for (const char* f : sysFonts) {
        if (std::filesystem::exists(f, ec)) {
            FontEngine fe;
            if (fe.LoadTrueTypeFile(f)) {
                std::vector<GlyphQuad> quads;
                float w = 0.0f;
                Expect(fe.LayoutText("OpenNexus 2004", 24.0f, quads, w) && !quads.empty() && w > 0.0f,
                       "TrueType font layout & rasterization");
                break;
            }
        }
    }

    // 5. NullHeadless render backend contract
    auto nullRen = CreateNullRenderBackend();
    Expect(nullRen->Initialize(nullptr, 320, 240, opts, err), "NullHeadless init");
    CameraState cam{};
    SceneLightState lights{};
    const float clear[4] = {0.1f, 0.1f, 0.15f, 1.0f};
    nullRen->BeginFrame(cam, lights, clear);
    nullRen->EndFrame();
    nullRen->Shutdown();
}

void TestPhase4Systems() {
    auto tmp = std::filesystem::temp_directory_path() / "opennexus_unit_phase4";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    std::filesystem::create_directories(tmp, ec);

    // 1. Luau Sandbox, DetMath & CrashGuard
    {
        LuauRuntimeConfig cfg;
        cfg.maxMemoryBytes = 4u * 1024u * 1024u;
        cfg.maxInstructionsPerCall = 100000ull;
        LuauRuntime rt(cfg);

        int logCount = 0;
        bool achUnlocked = false;
        AchievementManager ach;
        ScriptHostContext h;
        h.onLog = [&](const std::string&, const std::string&, const std::string&) { ++logCount; };
        h.onRegisterAchievement = [&](const std::string& id, const std::string& t, const std::string& d) {
            return ach.Register(id, t, d);
        };
        h.onUnlockAchievement = [&](const std::string& id) {
            achUnlocked = ach.Unlock(id);
            return achUnlocked;
        };
        h.onIsAchievementUnlocked = [&](const std::string& id) { return ach.IsUnlocked(id); };
        h.onReadModFile = [&](const std::string&, const std::string&, std::string& outText) {
            outText = "{\"ok\":true}";
            return true;
        };
        rt.SetHostContext(h);

        ScriptError se;
        bool ok = rt.ExecuteModScript("test.mod", "main.luau", R"(
            assert(io == nil and os == nil and dofile == nil and loadfile == nil and package == nil)
            math.randomseed(42)
            local r1 = math.random(1, 100)
            math.randomseed(42)
            assert(r1 == math.random(1, 100))
            assert(math.abs(math.sin(0)) < 0.001)
            local j = onx.mod.read_json("data/info.json")
            assert(j.ok == true)
            onx.achievements.register("ach:test", "Test", "Test ach")
            onx.achievements.unlock("ach:test")
            assert(onx.achievements.is_unlocked("ach:test") == true)
            onx.log("hello from luau")
        )", se);
        Expect(ok, "Luau sandbox + DetMath + onx.* script passed: " + se.message);
        Expect(logCount == 1 && achUnlocked, "Luau onx.log and onx.achievements.unlock executed");

        // Block ../ path traversal
        Expect(!rt.ExecuteModScript("test.mod", "esc.luau", R"(onx.mod.read_json("../secret.json"))", se),
               "Luau onx.mod.read_json blocks ../ traversal");

        // Instruction limit catches infinite loop
        Expect(!rt.ExecuteModScript("test.mod", "loop.luau", "while true do end", se) &&
               se.message.find("instruction limit") != std::string::npos,
               "Luau instruction limit caught runaway loop");

        // CrashGuard round-trip
        Expect(LuauRuntime::RecordModFault(tmp / "config", se), "CrashGuard record");
        ScriptError loaded;
        Expect(LuauRuntime::LoadLastModFault(tmp / "config", loaded) && loaded.modId == "test.mod",
               "CrashGuard reload");
        LuauRuntime::ClearModFault(tmp / "config");

        // Achievement persistence + Discord payload formatting
        Expect(ach.SaveProfileState(tmp / "saves" / "vanilla"), "Achievement save");
        AchievementManager ach2;
        ach2.Register("ach:test", "Test", "Test ach");
        Expect(ach2.LoadProfileState(tmp / "saves" / "vanilla") && ach2.IsUnlocked("ach:test"),
               "Achievement reload");
        auto discJson = DiscordPresence::FormatActivityJson({"Sewers", "Leonardo", 2, 4});
        Expect(discJson.find("Sewers") != std::string::npos && discJson.find("Leonardo") != std::string::npos,
               "Discord RPC payload formatted");
    }

    // 2. Deep per-ID JSON patching & unlimited >8 character registry
    {
        nlohmann::ordered_json base = nlohmann::ordered_json::parse(R"({
            "items": [{"id": "a", "val": 1}, {"id": "b", "val": 2}]
        })");
        std::unordered_map<std::string, std::string> owners;
        std::vector<JsonFieldConflict> conflicts;
        JsonPatcher::DeepMergeById(base, nlohmann::json::parse(R"({"items": [{"id": "a", "val": 10}]})"),
                                   "mod.one", "data/items.json", owners, conflicts);
        JsonPatcher::DeepMergeById(base, nlohmann::json::parse(R"({"items": [{"id": "a", "val": 99}, {"id": "b", "$delete": true}]})"),
                                   "mod.two", "data/items.json", owners, conflicts);
        Expect(base["items"].size() == 1 && base["items"][0]["val"] == 99, "DeepMergeById merge + $delete");
        Expect(!conflicts.empty() && conflicts[0].losingMod == "mod.one" && conflicts[0].winningMod == "mod.two",
               "DeepMergeById records exact same-field conflict");

        ContentRegistries regs;
        for (int i = 0; i < 5; ++i) {
            regs.RegisterCharacter({"player:custom_" + std::to_string(i), "Custom " + std::to_string(i), "", "", 100, 1, 1, false});
        }
        Expect(regs.Characters().size() == 13, "Additive registry breaks 8-slot PLAYERID limit (13 chars)");
    }

    // 3. Config schema & Modpack round-trip
    {
        ModConfigSchema cs;
        std::vector<std::string> errs;
        Expect(ModConfigSchema::Parse(R"({
            "schema_version": 1,
            "settings": [{"key": "scale", "label": "Scale", "type": "number", "default": 1.5, "min": 0.5, "max": 3.0}]
        })", cs, errs), "Config schema parse");
        Expect(cs.ValidateValues(nlohmann::json::parse(R"({"scale": 2.0})"), errs), "Config schema valid");
        Expect(!cs.ValidateValues(nlohmann::json::parse(R"({"scale": 9.0})"), errs), "Config schema rejects > max");

        Modpack pack{"TestPack", "desc", "1.0.0", {{"mod.a", "1.0.0", true, "", nlohmann::ordered_json::object()}}};
        std::string err;
        Modpack loaded;
        Expect(Modpack::FromJsonString(pack.ToJsonString(), loaded, err) && loaded.name == "TestPack", "Modpack round-trip");
    }

    // 4. Full modkit/ export & ALL 6 templates validated by ModValidator (opennexus-check)
    const auto baseDir = tmp / "base";
    const auto modkitDir = tmp / "modkit";
    const auto modsDir = tmp / "mods";
    std::filesystem::create_directories(baseDir, ec);
    std::filesystem::create_directories(modsDir, ec);
    auto mk = ModkitExporter::Export(baseDir, modkitDir);
    Expect(mk.ok && mk.guidesWritten == 6 && mk.templatesWritten == 6, "ModkitExporter wrote 6 guides + 6 templates");
    Expect(std::filesystem::exists(modkitDir / "AGENTS.md") &&
           std::filesystem::exists(modkitDir / "SKILL.md") &&
           std::filesystem::exists(modkitDir / "llms.txt") &&
           std::filesystem::exists(modkitDir / "onx_api.d.luau"), "Modkit AI entrypoints present");

    const char* tplNames[] = {
        "01_custom_character", "02_custom_enemy_ai", "03_custom_difficulty",
        "04_custom_shader", "05_custom_level", "06_custom_ui_achievement"
    };
    for (const char* t : tplNames) {
        auto rep = ModValidator::Validate(modkitDir / "templates" / t, modkitDir, true);
        Expect(rep.ok, std::string("Template validated OK: ") + t);
    }

    // Reject bad retail filename inside a mod
    const auto badMod = tmp / "bad_retail_mod";
    WriteTextFile(badMod / "mod.json", R"({"id":"bad.retail","name":"Bad","version":"1.0.0","engine_api":"1.x"})");
    WriteTextFile(badMod / "TMNT.DAT", "fake");
    Expect(!ModValidator::Validate(badMod, modkitDir, true).ok, "ModValidator blocks retail TMNT.DAT");

    // Package template -> .onx and validate archive directly
    std::string err;
    const auto onxOut = tmp / "tpl01.onx";
    Expect(ModPackager::PackageFolderToOnx(modkitDir / "templates" / "01_custom_character", onxOut, err), "Package .onx");
    Expect(ModValidator::Validate(onxOut, modkitDir, true).ok, "ModValidator passes .onx bundle");

    // 5. AI Client Configurator backup/merge/disconnect + Context Pack
    {
        const auto cfgFile = tmp / "claude_config.json";
        WriteTextFile(cfgFile, R"({"mcpServers":{"other":{"command":"echo"}}})");
        std::filesystem::path bak;
        Expect(AiClientConfigurator::AutoConfigure(AiClientKind::Claude, cfgFile, "opennexus-mcp.exe", tmp, bak, err),
               "AiClientConfigurator AutoConfigure");
        Expect(std::filesystem::exists(bak), "Backup .opennexus.bak created");
        Expect(AiClientConfigurator::Disconnect(cfgFile, err), "AiClientConfigurator Disconnect");

        std::filesystem::path ctxOut;
        Expect(AiContextPack::Export(ContextPackTopic::Character, modkitDir, ctxOut, err) &&
               std::filesystem::exists(ctxOut), "AI Context Pack exported");
    }

    // 6. MCP Bridge Core & localhost HTTP server (port 0)
    {
        McpBridgeCore core(modsDir, modkitDir);
        std::string pingReply = core.HandleJsonRpc(R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"opennexus_ping","arguments":{}}})");
        Expect(pingReply.find("\"ok\":true") != std::string::npos || pingReply.find("\\\"ok\\\":true") != std::string::npos,
               "MCP ping reply OK");
        Expect(core.IsConnectionVerified(), "MCP Connection Verified flag set");

        std::string escReply = core.HandleJsonRpc(R"({"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"opennexus_validate_mod","arguments":{"path":"../../outside"}}})");
        Expect(escReply.find("Access denied") != std::string::npos, "MCP blocks path traversal outside mods/");

        McpHttpServer srv(core);
        Expect(srv.Start(0, err) && srv.BoundPort() > 0, "McpHttpServer bound ephemeral 127.0.0.1 port");
        srv.Stop();
    }

    // 7. Mod Browser Catalog, SHA-256 verification, dependencies & opennexus:// URI
    {
        const std::string catJson = R"({
            "schema_version": 1,
            "catalog_name": "Test Curated",
            "verified_feed": true,
            "mods": [
                {"id": "dep.lib", "name": "Dep Lib", "version": "1.0.0", "author": "A", "engine_api": "1.x", "download_url": "file:///a", "sha256": "0000000000000000000000000000000000000000000000000000000000000000", "ai_assisted": false},
                {"id": "main.mod", "name": "Main", "version": "1.0.0", "author": "B", "engine_api": "1.x", "download_url": "file:///b", "sha256": "0000000000000000000000000000000000000000000000000000000000000000", "ai_assisted": true, "ai_disclosure": "Luau", "dependencies": [{"id": "dep.lib", "version": "1.x"}]}
            ]
        })";
        ModCatalog cat;
        Expect(ModCatalog::ParseCuratedCatalogJson(catJson, cat, err), "Parse curated catalog");
        Expect(cat.FilterIndices(AiFilterMode::AiAssistedOnly).size() == 1, "Catalog AI filter");
        auto plan = cat.ResolveInstallPlan("main.mod", {});
        Expect(plan.size() == 2 && plan[0] == "dep.lib" && plan[1] == "main.mod", "Dependency install plan order");

        // Reject SHA-256 mismatch
        std::ifstream ifs(onxOut, std::ios::binary | std::ios::ate);
        auto sz = ifs.tellg();
        std::vector<uint8_t> onxBytes(static_cast<std::size_t>(sz));
        ifs.seekg(0, std::ios::beg);
        ifs.read(reinterpret_cast<char*>(onxBytes.data()), static_cast<std::streamsize>(onxBytes.size()));
        const std::string goodHash = Sha256::HashBuffer(onxBytes.data(), onxBytes.size());

        CatalogModEntry entry;
        entry.id = "tpl01.test";
        entry.downloadUrl = "mock://tpl01.onx";
        entry.sha256 = "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff";
        auto mockFn = [&](const std::string&) { return HttpResponse{true, 200, onxBytes, ""}; };
        Expect(!ModCatalog::InstallEntry(entry, modsDir, modkitDir, false, false, mockFn).ok, "Catalog rejects bad SHA-256");

        entry.sha256 = goodHash;
        Expect(ModCatalog::InstallEntry(entry, modsDir, modkitDir, false, false, mockFn).ok, "Catalog installs valid SHA-256 + validated .onx");

        auto uri = UriHandler::Parse("opennexus://install?id=foo.bar&url=https%3A%2F%2Fexample.com%2Ffoo.onx&sha256=abc");
        Expect(uri.valid && uri.action == "install" && uri.id == "foo.bar", "opennexus:// URI parsed");
    }

    // 8. Studio Session Console/REPL & Hot-Reload + FileWatcher
    {
        StudioSession studio;
        studio.ExecuteCommandOrRepl("god");
        Expect(studio.debug.godMode, "Studio console toggled godMode");
        studio.ExecuteCommandOrRepl("warp stage:st14n");
        Expect(studio.debug.currentStage == "stage:st14n", "Studio console warped stage");
        studio.ExecuteCommandOrRepl("spawn enemy:shredder 1 0 2");
        Expect(studio.entities.size() >= 3, "Studio console spawned entity");

        const auto scriptPath = modsDir / "watch_test.luau";
        WriteTextFile(scriptPath, "onx.log('v1')");
        FileWatcher fw(modsDir);
        Expect(studio.HotReloadLuauFile("watch", scriptPath, err), "HotReload valid script");
        WriteTextFile(scriptPath, "function broken(");
        Expect(!studio.HotReloadLuauFile("watch", scriptPath, err), "HotReload rejects broken script & preserves prior state");
    }

    // 9. Level Builder / Creative Sandbox + CutoutVolume + export verified by ModValidator
    {
        BvhCollider baseStage;
        std::vector<BvhTriangle> baseTris;
        baseTris.push_back({{-5,0,-5}, {5,0,5}, {5,0,-5}, {0,1,0}, {255,255,255,255}, "grass", SurfaceAttribute::Grass});
        baseStage.Build(std::move(baseTris));

        LevelBuilderEngine lb;
        lb.doc.name = "Unit Arena";
        ModularPiece wall;
        wall.id = "wall_j"; wall.kind = ModularPieceKind::Wall;
        wall.pos = {10, 4, 0}; wall.scale = {2, 8, 8}; wall.surfaceTag = "jump";
        lb.AddPiece(wall);
        Expect(lb.Undo() && lb.doc.pieces.empty(), "LevelBuilder Undo");
        Expect(lb.Redo() && lb.doc.pieces.size() == 1, "LevelBuilder Redo");
        lb.AddCutout({"cut1", {-10, -2, -10}, {10, 2, 10}});

        auto bvh = lb.BuildPlaytestBvh(&baseStage);
        CollisionHit hit;
        Expect(!bvh.IntersectLine({0, 5, 0}, {0, -5, 0}, hit), "CutoutVolume suppressed base triangle");
        Expect(bvh.IntersectLine({10, 10, 0}, {10, 0, 0}, hit) && hit.attribute == SurfaceAttribute::Jump,
               "LevelBuilder wall-jump surface tag preserved in BVH");

        std::filesystem::path exportedDir;
        Expect(lb.ExportAsMod(modsDir, "custom.unit_arena", false, "", exportedDir, err), "LevelBuilder ExportAsMod");
        Expect(ModValidator::Validate(exportedDir, modkitDir, true).ok, "Exported level mod passes opennexus-check");
    }

    std::filesystem::remove_all(tmp, ec);
}

void TestPhase5Systems() {
    auto tmp = std::filesystem::temp_directory_path() / "opennexus_unit_phase5";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    std::filesystem::create_directories(tmp, ec);

    // 1. Co-op RoomCode, FrameInput, Lockstep & Desync detection
    {
        DetMath::Prng rng;
        rng.Seed(0x2004u);
        std::string code = RoomCode::Generate(rng);
        Expect(RoomCode::IsValid(code), "Generated ONX-XXXX-XXX room code valid: " + code);
        Expect(!RoomCode::IsValid("BAD-123"), "Invalid room code rejected");

        FrameInput fi;
        fi.frame = 12; fi.slot = 0; fi.buttons = 0x15u; fi.moveX = -1234; fi.moveY = 9876;
        fi.rngStateHash = 0xCAFEBABE1234ull;
        fi.inputHash = fi.ComputeInputHash();
        auto bytes = fi.Serialize();
        FrameInput rt;
        Expect(FrameInput::Deserialize(bytes.data(), bytes.size(), rt) &&
               rt.frame == 12 && rt.moveX == -1234 && rt.rngStateHash == fi.rngStateHash,
               "FrameInput binary round-trip");

        LockstepSession ls(2);
        FrameInput p0 = fi; p0.frame = 0; p0.slot = 0; p0.rngStateHash = 0xAAull;
        FrameInput p1 = fi; p1.frame = 0; p1.slot = 1; p1.rngStateHash = 0xAAull;
        ls.SubmitInput(p0);
        ls.SubmitInput(p1);
        uint32_t outF = 99;
        std::vector<FrameInput> outIns;
        DesyncReport ds;
        Expect(ls.TryAdvanceFrame(outF, outIns, ds) && outF == 0 && !ds.desynced, "Lockstep advance synced");

        p0.frame = 1; p0.rngStateHash = 0x11ull;
        p1.frame = 1; p1.rngStateHash = 0x22ull;
        ls.SubmitInput(p0);
        ls.SubmitInput(p1);
        Expect(ls.TryAdvanceFrame(outF, outIns, ds) && ds.desynced && ds.frame == 1, "Lockstep desync detected");

        CoopLobbyOptions opts;
        std::string err;
        CoopLobbyOptions optsRt;
        Expect(CoopLobbyOptions::FromJsonString(opts.ToJsonString(), optsRt, err) &&
               optsRt.classicVanillaSharedScreen, "CoopLobbyOptions JSON round-trip");

        ModRegistry regA, regB;
        auto hA = ModListHandshake::FromRegistry(regA, kEngineApiVersion);
        auto hB = ModListHandshake::FromRegistry(regB, kEngineApiVersion);
        std::string diff;
        Expect(ModListHandshake::VerifyMatch(hA, hB, diff), "ModListHandshake empty match");
    }

    // 2. Real ENet loopback LAN host <-> client
    {
        EnetCoopTransport server, client;
        std::string err;
        Expect(server.Host(39481, 4, err), "ENet host started");
        Expect(client.Connect("127.0.0.1", 39481, err), "ENet client connecting");
        bool connected = false;
        for (int i = 0; i < 40 && !connected; ++i) {
            for (const auto& ev : server.Poll(10)) if (ev.kind == CoopNetEventKind::Connected) connected = true;
            for (const auto& ev : client.Poll(10)) if (ev.kind == CoopNetEventKind::Connected) connected = true;
        }
        Expect(connected, "ENet loopback connected");

        const char msg[] = "ONX_HELLO";
        client.SendReliable(msg, sizeof(msg) - 1);
        bool gotPacket = false;
        for (int i = 0; i < 20 && !gotPacket; ++i) {
            for (const auto& ev : server.Poll(10)) {
                if (ev.kind == CoopNetEventKind::Packet && !ev.payload.empty()) gotPacket = true;
            }
            client.Poll(5);
        }
        Expect(gotPacket, "ENet loopback reliable packet received");
        client.Disconnect();
        server.Disconnect();
    }

    // 3. Real UDP Relay server <-> 2 clients loopback
    {
        UdpRelayServer relay;
        std::string err;
        Expect(relay.Start(0, err) && relay.BoundPort() > 0, "UdpRelayServer bound ephemeral port");
        UdpRelayClient c1, c2;
        Expect(c1.Open("127.0.0.1", relay.BoundPort(), err) && c2.Open("127.0.0.1", relay.BoundPort(), err), "Relay clients open");
        const std::string room = "ONX-TEST-001";
        c1.RegisterRoom(room);
        c2.JoinRoom(room);
        std::vector<uint8_t> tmpPay;
        std::string kind;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        c1.PollPacket(tmpPay, kind);
        c2.PollPacket(tmpPay, kind);

        const std::vector<uint8_t> payload = {1, 2, 3, 4};
        c1.SendRelay(room, payload);
        bool relayed = false;
        for (int i = 0; i < 20 && !relayed; ++i) {
            if (c2.PollPacket(tmpPay, kind) && kind == "D" && tmpPay == payload) relayed = true;
            else std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        Expect(relayed, "UDP relay forwarded packet between peers");
        c1.Close();
        c2.Close();
        relay.Stop();
    }

    // 4. Separate official mods validated by opennexus-check
#if defined(OPENNEXUS_REPO_OFFICIAL_MODS_DIR)
    {
        const std::filesystem::path offDir = OPENNEXUS_REPO_OFFICIAL_MODS_DIR;
        for (const char* m : {"training_mode", "speedrun_timer", "replay_recorder"}) {
            auto rep = ModValidator::Validate(offDir / m, {}, true);
            Expect(rep.ok, std::string("Official mod validated OK: ") + m);
        }
    }
#endif

    // 5. Standalone Legacy Mod Converter (.t2mod v1 + 3 presets)
    {
        const auto modsOut = tmp / "converted_mods";
        const auto t2modPath = tmp / "sample_slashuur.t2mod";
        Expect(CreateZipWithEntries(t2modPath, {
            {"manifest.json", R"({
                "schemaVersion": 1,
                "id": "Ultimate_Slashuur",
                "displayName": "Ultimate Slashuur",
                "version": "1.0.0",
                "description": "Playable Slashuur legacy test package.",
                "resources": [{"id": "feature:playable-slashuur", "mode": "exclusive"}],
                "operations": [{"type": "apply-t2delta", "target": "TMNT2.exe", "payload": "payload/test.t2delta"}]
            })"}
        }), "Create synthetic .t2mod");

        auto cRep = LegacyModConverter::ConvertT2ModPackage(t2modPath, modsOut);
        Expect(cRep.ok && cRep.modId == "legacy.ultimate_slashuur", "ConvertT2ModPackage succeeded");
        Expect(!cRep.warnings.empty(), "apply-t2delta flagged with no-binary-patching notice");

        for (const char* p : {"ultimate_slashuur", "extended_difficulties", "cold_breath"}) {
            auto pr = LegacyModConverter::GenerateLegacyPresetMod(p, modsOut);
            Expect(pr.ok, std::string("Legacy preset mod validated OK: ") + p);
        }
    }

    // 6. PS2 DVD Importer decoders (SPU2 VAG, GS CSM1 CLUT, VIF mesh)
    {
        std::vector<uint8_t> vag(32, 0);
        vag[0] = 0x00; vag[1] = 0x04; // loop start block 0
        vag[16] = 0x00; vag[17] = 0x01; // loop end block 1
        DecodedVagAudio vagOut;
        Expect(Ps2DvdImporter::DecodeSpu2Vag(vag, vagOut) && vagOut.samples.size() == 56 &&
               vagOut.loopStartSample == 0 && vagOut.loopLengthSamples == 56, "PS2 SPU2 VAG decode + loop");

        std::vector<uint8_t> idx(16, 8); // index 8 swaps with 16 in CSM1
        std::vector<uint8_t> clut(256 * 4, 0);
        clut[16 * 4 + 0] = 200; clut[16 * 4 + 3] = 64; // swapped into index 8, alpha 64 -> 128
        std::vector<uint8_t> rgba;
        Expect(Ps2DvdImporter::DecodeGsIndexedTexture(idx.data(), clut.data(), 4, 4, rgba) &&
               rgba[0] == 200 && rgba[3] == 128, "PS2 GS CSM1 CLUT unswizzle + alpha*2");

        ConvertedMesh ps2Mesh;
        Expect(Ps2DvdImporter::UnpackVifVerticesToMesh({0,0,0, 1,0,0, 0,1,0}, "ps2_tri", "water", ps2Mesh) &&
               ps2Mesh.primitives.size() == 1, "PS2 VIF V3-32 mesh unpack");
    }

    // 7. Android Touch Layout, Gamepad Auto-Hide & 5-device Input Prompts
    {
        TouchLayoutConfig touch;
        Expect(touch.ShouldRenderTouchControls(), "Touch visible without gamepad");
        touch.gamepadConnected = true;
        Expect(!touch.ShouldRenderTouchControls(), "Touch auto-hidden when gamepad connected");
        std::string err;
        TouchLayoutConfig touchRt;
        Expect(TouchLayoutConfig::FromJsonString(touch.ToJsonString(), touchRt, err) && !touchRt.buttons.empty(),
               "TouchLayoutConfig JSON round-trip");

        Expect(InputRemapProfile::PromptLabelForAction(InputDeviceKind::Xbox, "jump") == "A", "Xbox prompt");
        Expect(InputRemapProfile::PromptLabelForAction(InputDeviceKind::PlayStation, "jump") == "Cross", "PS prompt");
        Expect(InputRemapProfile::PromptLabelForAction(InputDeviceKind::Switch, "jump") == "B", "Switch prompt");
        Expect(InputRemapProfile::PromptLabelForAction(InputDeviceKind::KeyboardMouse, "jump") == "Space", "KB/M prompt");
        Expect(InputRemapProfile::PromptLabelForAction(InputDeviceKind::Touch, "jump") == "Jump", "Touch prompt");
    }

    std::filesystem::remove_all(tmp, ec);
}

void TestStage61BinaryParsers() {
    auto tmp = std::filesystem::temp_directory_path() / "opennexus_unit_stage61";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    std::filesystem::create_directories(tmp, ec);

    // 1. Multi-texture RtPITexDictionary (0x0023) with trailing rwID_TEXTURE (0x0006) wrapper
    auto pushU16 = [](std::vector<uint8_t>& b, uint16_t v) {
        b.push_back(static_cast<uint8_t>(v & 0xFF)); b.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    };
    auto pushU32 = [](std::vector<uint8_t>& b, uint32_t v) {
        for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>((v >> (i * 8)) & 0xFF));
    };
    auto wrapChunk = [&](uint32_t id, const std::vector<uint8_t>& body) {
        std::vector<uint8_t> c;
        pushU32(c, id); pushU32(c, static_cast<uint32_t>(body.size())); pushU32(c, 0x1803FFFFu);
        c.insert(c.end(), body.begin(), body.end());
        return c;
    };
    auto makeStrChunk = [&](const std::string& s) {
        std::vector<uint8_t> b(s.begin(), s.end());
        b.push_back(0);
        while ((b.size() & 3u) != 0) b.push_back(0);
        return wrapChunk(0x0002u, b);
    };
    auto makeTexEntry = [&](const std::string& name, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
        std::vector<uint8_t> out;
        pushU32(out, 1); // numMips = 1
        std::vector<uint8_t> st;
        pushU32(st, 2); pushU32(st, 2); pushU32(st, 32); pushU32(st, 8);
        for (int i = 0; i < 4; ++i) { st.push_back(r); st.push_back(g); st.push_back(b); st.push_back(a); }
        auto imgBody = wrapChunk(0x0001u, st);
        auto img = wrapChunk(0x0018u, imgBody);
        out.insert(out.end(), img.begin(), img.end());
        std::vector<uint8_t> texBody;
        std::vector<uint8_t> flt; pushU32(flt, 0x00001106u);
        auto fltC = wrapChunk(0x0001u, flt);
        auto nameC = makeStrChunk(name);
        auto maskC = makeStrChunk("");
        auto extC = wrapChunk(0x0003u, {});
        texBody.insert(texBody.end(), fltC.begin(), fltC.end());
        texBody.insert(texBody.end(), nameC.begin(), nameC.end());
        texBody.insert(texBody.end(), maskC.begin(), maskC.end());
        texBody.insert(texBody.end(), extC.begin(), extC.end());
        auto texC = wrapChunk(0x0006u, texBody);
        out.insert(out.end(), texC.begin(), texC.end());
        return out;
    };

    std::vector<uint8_t> dictBody;
    pushU16(dictBody, 2); pushU16(dictBody, 1);
    auto t0 = makeTexEntry("Title_Alpha", 255, 10, 20, 128);
    auto t1 = makeTexEntry("Title_Beta", 30, 200, 40, 255);
    dictBody.insert(dictBody.end(), t0.begin(), t0.end());
    dictBody.insert(dictBody.end(), t1.begin(), t1.end());
    auto dictChunk = wrapChunk(0x0023u, dictBody);

    std::vector<DecodedTexture> decoded;
    std::string err;
    Expect(RwTextureToPng::DecodePITexDictionary(dictChunk, decoded, err), "DecodePITexDictionary with 0x0006");
    Expect(decoded.size() == 2 && decoded[0].name == "Title_Alpha" && decoded[1].name == "Title_Beta",
           "Both textures decoded with real names");
    Expect(decoded[0].rgbaPixels[3] == 128 && decoded[1].rgbaPixels[1] == 200, "Texture alpha and color preserved");

    // 2. GLB round-trip with skeleton nodes, skin (JOINTS_0, WEIGHTS_0, IBM), COLOR_0, and animation
    ConvertedMesh rigged;
    rigged.name = "rig_test";
    SkeletonNode root; root.name = "root"; root.parentIndex = -1; root.translation[1] = 1.0f;
    SkeletonNode bone; bone.name = "arm"; bone.parentIndex = 0; bone.translation[0] = 0.5f;
    rigged.nodes = {root, bone};
    rigged.skin.jointNodeIndices = {0, 1};
    rigged.skin.inverseBindMatrices = {
        1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1,
        1,0,0,0, 0,1,0,0, 0,0,1,0, -0.5f,0,0,1
    };
    MeshPrimitive mp;
    mp.materialName = "skin_mat";
    mp.positions = {0,0,0, 1,0,0, 0,1,0};
    mp.normals = {0,0,1, 0,0,1, 0,0,1};
    mp.uvs = {0,0, 1,0, 0,1};
    mp.colors = {255,0,0,255, 0,255,0,255, 0,0,255,255};
    mp.joints = {0,0,0,0, 1,0,0,0, 0,1,0,0};
    mp.weights = {1,0,0,0, 1,0,0,0, 0.5f,0.5f,0,0};
    mp.indices = {0,1,2};
    rigged.primitives.push_back(mp);

    AnimationClip clip;
    clip.name = "Wave";
    clip.duration = 0.5f;
    AnimChannel ch;
    ch.targetNode = 1;
    ch.times = {0.0f, 0.5f};
    ch.rotations = {0,0,0,1, 0,0,0.7071f,0.7071f};
    ch.translations = {0.5f,0,0, 0.5f,0.2f,0};
    clip.channels.push_back(ch);
    rigged.animations.push_back(clip);

    const auto glbPath = tmp / "rigged.glb";
    Expect(RwMeshToGlb::WriteGlb(glbPath, rigged, err), "Write rigged GLB");
    ConvertedMesh loaded;
    Expect(RwMeshToGlb::LoadGlbFile(glbPath, loaded, err), "Load rigged GLB");
    Expect(loaded.nodes.size() == 2 && loaded.nodes[1].parentIndex == 0, "GLB skeleton nodes preserved");
    Expect(loaded.skin.jointNodeIndices.size() == 2 && loaded.skin.inverseBindMatrices.size() == 32,
           "GLB skin joints + IBM preserved");
    Expect(loaded.primitives[0].colors.size() == 12 &&
           loaded.primitives[0].joints.size() == 12 &&
           loaded.primitives[0].weights.size() == 12, "GLB COLOR_0/JOINTS_0/WEIGHTS_0 preserved");
    Expect(loaded.animations.size() == 1 && loaded.animations[0].name == "Wave" &&
           loaded.animations[0].channels[0].times.size() == 2, "GLB animation clip preserved");

    std::filesystem::remove_all(tmp, ec);
}

int RunE2E(const std::string& mode, const std::vector<std::string>& args) {
    if (mode == "lpac" && args.size() == 2) {
        std::vector<LpacChunk> chunks;
        std::string err;
        if (!LpacReader::LoadFile(args[0], chunks, err)) {
            std::cerr << "[E2E FAIL] lpac load: " << err << "\n";
            return 1;
        }
        std::filesystem::path outDir = args[1];
        int glbOk = 0, texOk = 0, animAttached = 0;
        std::string sampleTexNames;
        bool wrotePrimaryClump = false;
        ConvertedMesh primaryClump;
        std::string primaryClumpName;

        for (const auto& ch : chunks) {
            if (ch.type == LpacType::MODEL_BSP && ch.name == "collision") {
                ConvertedMesh m;
                if (RwMeshToGlb::ParseRwWorld(ch.payload, ch.name, m, err)) {
                    if (RwMeshToGlb::WriteGlb(outDir / "collision.glb", m, err)) {
                        ++glbOk;
                        BvhCollider bvh;
                        bvh.BuildFromMesh(m);
                        std::cout << "[E2E OK] collision.glb tris=" << bvh.TriangleCount()
                                  << " nodes=" << bvh.NodeCount() << "\n";
                        for (const auto& [attr, cnt] : bvh.CountByAttribute()) {
                            std::cout << "  attr " << SurfaceAttributeName(attr) << "=" << cnt << "\n";
                        }
                    }
                } else {
                    std::cout << "[E2E WARN] collision World parse: " << err << "\n";
                }
            } else if (ch.type == LpacType::MODEL || ch.type == LpacType::MODEL_TOON) {
                ConvertedMesh m;
                if (RwMeshToGlb::ParseRwClump(ch.payload, ch.name, m, err)) {
                    if (!wrotePrimaryClump && !m.skin.jointNodeIndices.empty()) {
                        primaryClump = std::move(m);
                        primaryClumpName = ch.name;
                        wrotePrimaryClump = true;
                    } else if (glbOk < 4) {
                        if (RwMeshToGlb::WriteGlb(outDir / (ch.name + ".glb"), m, err)) ++glbOk;
                    }
                }
            } else if (ch.type == LpacType::TEXTURE_DICT || ch.type == LpacType::ADD_TEXTURE_DICT) {
                std::vector<DecodedTexture> texs;
                if (RwTextureToPng::DecodePITexDictionary(ch.payload, texs, err)) {
                    for (std::size_t ti = 0; ti < texs.size(); ++ti) {
                        const auto& t = texs[ti];
                        const std::string fname = ch.name + "_" + t.name + ".png";
                        RwTextureToPng::WritePngRgba(outDir / "textures" / fname,
                                                     t.rgbaPixels.data(), t.width, t.height, err);
                        if (texOk < 5) {
                            if (!sampleTexNames.empty()) sampleTexNames += ",";
                            sampleTexNames += t.name;
                        }
                        ++texOk;
                    }
                } else {
                    std::cout << "[E2E WARN] PITexDict '" << ch.name << "' failed: " << err << "\n";
                }
            }
        }

        if (wrotePrimaryClump) {
            for (const auto& ch : chunks) {
                if (ch.payload.size() >= 32 &&
                    ch.payload[0] == 0x1Bu && ch.payload[1] == 0 && ch.payload[2] == 0 && ch.payload[3] == 0) {
                    AnimationClip clip;
                    if (RwMeshToGlb::ParseRtAnimAnimation(ch.payload, ch.name, primaryClump, clip, err)) {
                        primaryClump.animations.push_back(std::move(clip));
                        ++animAttached;
                    }
                }
            }
            if (RwMeshToGlb::WriteGlb(outDir / (primaryClumpName + ".glb"), primaryClump, err)) {
                ++glbOk;
                int skinnedPrims = 0;
                for (const auto& p : primaryClump.primitives) if (!p.joints.empty()) ++skinnedPrims;
                std::cout << "[E2E OK] rigged " << primaryClumpName << ".glb"
                          << " nodes=" << primaryClump.nodes.size()
                          << " joints=" << primaryClump.skin.jointNodeIndices.size()
                          << " skinnedPrims=" << skinnedPrims
                          << " anims=" << animAttached << "\n";
            }
        }
        std::cout << "[E2E OK] lpac chunks=" << chunks.size() << " glb=" << glbOk
                  << " png=" << texOk << " sampleTex=[" << sampleTexNames << "]\n";
        return 0;
    }
    if (mode == "audit-all-lpacs" && args.size() == 1) {
        std::size_t lpacs = 0, dictsOk = 0, dictsFail = 0, texTotal = 0;
        std::size_t clumpsOk = 0, clumpsSkinned = 0, animsOk = 0, animsFail = 0;
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(args[0], ec)) {
            if (!e.is_regular_file(ec)) continue;
            if (e.path().extension() != ".lpac" && e.path().extension() != ".LPAC") continue;
            std::vector<LpacChunk> chunks;
            std::string err;
            if (!LpacReader::LoadFile(e.path(), chunks, err)) continue;
            ++lpacs;
            ConvertedMesh lastSkinned;
            for (const auto& ch : chunks) {
                if (ch.payload.size() < 12) continue;
                const uint32_t top = static_cast<uint32_t>(ch.payload[0]) |
                                     (static_cast<uint32_t>(ch.payload[1]) << 8) |
                                     (static_cast<uint32_t>(ch.payload[2]) << 16) |
                                     (static_cast<uint32_t>(ch.payload[3]) << 24);
                if (top == 0x0023u) {
                    std::vector<DecodedTexture> texs;
                    if (RwTextureToPng::DecodePITexDictionary(ch.payload, texs, err)) {
                        ++dictsOk;
                        texTotal += texs.size();
                    } else {
                        ++dictsFail;
                        std::cerr << "[AUDIT FAIL] PITexDict " << e.path().filename().string()
                                  << ":" << ch.name << " -> " << err << "\n";
                    }
                } else if (top == 0x0010u) {
                    ConvertedMesh m;
                    if (RwMeshToGlb::ParseRwClump(ch.payload, ch.name, m, err)) {
                        ++clumpsOk;
                        if (!m.skin.jointNodeIndices.empty()) {
                            ++clumpsSkinned;
                            lastSkinned = std::move(m);
                        }
                    }
                } else if (top == 0x001Bu) {
                    AnimationClip clip;
                    if (RwMeshToGlb::ParseRtAnimAnimation(ch.payload, ch.name, lastSkinned, clip, err)) {
                        ++animsOk;
                    } else {
                        ++animsFail;
                    }
                }
            }
        }
        std::cout << "[E2E OK] audit-all-lpacs lpacs=" << lpacs
                  << " dictsOk=" << dictsOk << " dictsFail=" << dictsFail
                  << " texTotal=" << texTotal
                  << " clumpsOk=" << clumpsOk << " clumpsSkinned=" << clumpsSkinned
                  << " animsOk=" << animsOk << " animsFail=" << animsFail << "\n";
        return (dictsFail == 0 && animsFail == 0) ? 0 : 1;
    }
    if (mode == "ui" && args.size() == 2) {
        std::vector<LpacChunk> chunks;
        std::string err;
        if (!LpacReader::LoadFile(args[0], chunks, err)) {
            std::cerr << "[E2E FAIL] ui lpac load: " << err << "\n";
            return 1;
        }
        std::filesystem::path outDir = args[1];
        int uiCount = 0;
        for (const auto& ch : chunks) {
            if (ch.type == LpacType::ANIM2D) {
                auto tl = UiTimeline::FromMaestroChunk(ch.name, ch.payload);
                if (tl.SaveToFile(outDir / (ch.name + ".ui.json"), err)) {
                    std::cout << "[E2E OK] ui " << ch.name << ".ui.json labels=" << tl.extractedLabels.size() << "\n";
                    ++uiCount;
                }
            }
        }
        return uiCount > 0 ? 0 : 1;
    }
    if (mode == "gl-render" && args.size() == 1) {
        GraphicsOptions opts;
        opts.ApplyPreset(GraphicsPreset::ModernRemasteredGTX1060);
        auto gl = CreateGlRenderBackend();
        std::string err;
        if (!gl->Initialize(nullptr, 320, 240, opts, err)) {
            std::cerr << "[E2E FAIL] gl-render init: " << err << "\n";
            return 1;
        }
        MeshDesc md;
        md.vertices = {
            {{-0.6f, -0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}, {0.2f, 0.8f, 0.3f, 1.0f}},
            {{ 0.6f, -0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}, {0.2f, 0.7f, 0.3f, 1.0f}},
            {{ 0.0f,  0.6f, 0.0f}, {0.0f, 0.2f, 1.0f}, {0.5f, 1.0f}, {0.4f, 0.95f, 0.45f, 1.0f}}
        };
        md.indices = {0, 1, 2};
        MeshHandle mh = gl->CreateMesh(md);
        CameraState cam{};
        cam.viewProj[0] = 1.0f; cam.viewProj[5] = 1.0f; cam.viewProj[10] = 1.0f; cam.viewProj[15] = 1.0f;
        cam.eyePos[0] = 0.0f; cam.eyePos[1] = 0.0f; cam.eyePos[2] = 2.0f;
        SceneLightState lights{};
        const float clear[4] = {0.08f, 0.10f, 0.14f, 1.0f};
        gl->BeginFrame(cam, lights, clear);
        DrawMeshCmd cmd;
        cmd.mesh = mh;
        gl->DrawMesh(cmd);
        gl->EndFrame();

        std::vector<uint8_t> rgba;
        int rw = 0, rh = 0;
        if (!gl->ReadbackFramebufferRGBA(rgba, rw, rh)) {
            std::cerr << "[E2E FAIL] gl-render readback failed\n";
            return 1;
        }
        std::size_t nonBg = 0;
        for (std::size_t i = 0; i < rgba.size(); i += 4) {
            if (rgba[i + 1] > 80) ++nonBg;
        }
        RwTextureToPng::WritePngRgba(args[0], rgba.data(), rw, rh, err);
        std::cout << "[E2E OK] gl-render device='" << gl->DeviceName() << "' nonBgPixels=" << nonBg << "\n";
        gl->Shutdown();
        return nonBg > 1000 ? 0 : 1;
    }
    if (mode == "audio" && args.size() == 2) {
        auto sum = AudioBankExtractor::ExtractAllRetailUsaAudio(args[0], args[1], false);
        if (!sum.ok) {
            std::cerr << "[E2E FAIL] audio: " << sum.error << "\n";
            return 1;
        }
        std::cout << "[E2E OK] audio sfx=" << sum.sfxWavesExtracted
                  << " bgm=" << sum.bgmTracksExtracted
                  << " bgm_looping=" << sum.bgmTracksLooping
                  << " voice=" << sum.voiceClipsExtracted << "\n";
        return 0;
    }
    if (mode == "sfd" && args.size() == 2) {
        auto res = SfdRemuxer::Remux(args[0], args[1], 0.6f);
        if (!res.ok) {
            std::cerr << "[E2E FAIL] sfd: " << res.error << "\n";
            return 1;
        }
        std::cout << "[E2E OK] sfd m1v_bytes=" << res.videoBytes
                  << " rate=" << res.sampleRate
                  << " ch=" << res.channels
                  << " samples=" << res.totalSamples << "\n";
        return 0;
    }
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

void TestStage62MaestroAndMovie() {
    // Build a minimal synthetic 0x01B1 Rt2dMaestro chunk with 640x480 bbox + 1 label + 1 rwID_TEXTURE ref.
    std::vector<uint8_t> payload;
    auto pushU32 = [&](uint32_t v) {
        payload.push_back(static_cast<uint8_t>(v & 0xFF));
        payload.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        payload.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        payload.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    };
    auto pushF32 = [&](float f) {
        uint32_t u = 0;
        std::memcpy(&u, &f, 4);
        pushU32(u);
    };
    pushU32(0u);       // maestro version
    pushF32(0.0f);     // bbox x
    pushF32(0.0f);     // bbox y
    pushF32(640.0f);   // bbox w
    pushF32(480.0f);   // bbox h
    pushU32(1u);       // labelCount
    const char lbl[] = "SoundStart";
    pushU32(static_cast<uint32_t>(sizeof(lbl)));
    payload.insert(payload.end(), lbl, lbl + sizeof(lbl));
    pushU32(6u);       // entityType
    pushU32(0u);       // internalData

    // Embed an rwID_TEXTURE (0x0006) containing rwID_STRING (0x0002) "Title_129"
    const char texName[] = "Title_129";
    std::vector<uint8_t> strChunk;
    auto pushChunk = [&](std::vector<uint8_t>& dst, uint32_t id, const std::vector<uint8_t>& body) {
        auto writeU32 = [&](uint32_t v) {
            dst.push_back(static_cast<uint8_t>(v & 0xFF));
            dst.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
            dst.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
            dst.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
        };
        writeU32(id);
        writeU32(static_cast<uint32_t>(body.size()));
        writeU32(0x1C02000Au);
        dst.insert(dst.end(), body.begin(), body.end());
    };
    std::vector<uint8_t> texNameBytes(texName, texName + sizeof(texName));
    pushChunk(strChunk, 0x0002u, texNameBytes);
    // Pad to >= 16 bytes for rwID_TEXTURE scanner
    strChunk.resize(std::max<std::size_t>(strChunk.size(), 24), 0);
    pushChunk(payload, 0x0006u, strChunk);

    std::vector<uint8_t> chunk;
    pushChunk(chunk, 0x01B1u, payload);

    const UiTimeline tl = UiTimeline::FromMaestroChunk("title_test", chunk);
    Expect(tl.schemaVersion == 2, "UiTimeline schemaVersion should be 2");
    Expect(tl.canvasW == 640.0f, "UiTimeline canvasW should be 640");
    Expect(tl.canvasH == 480.0f, "UiTimeline canvasH should be 480");
    Expect(tl.labels.size() == 1, "UiTimeline should parse 1 label");
    Expect(!tl.labels.empty() && tl.labels[0].name == "SoundStart", "UiTimeline label name mismatch");
    Expect(tl.referencedTextures.size() == 1, "UiTimeline should find 1 texture ref");
    Expect(!tl.referencedTextures.empty() && tl.referencedTextures[0] == "Title_129", "UiTimeline texture name mismatch");

    // Verify OnxMoviePlayer external format hook and missing-file handling.
    Expect(OnxMoviePlayer::IsExternalVideoFormat("intro.mp4"), "Should detect .mp4");
    Expect(OnxMoviePlayer::IsExternalVideoFormat("intro.webm"), "Should detect .webm");
    Expect(!OnxMoviePlayer::IsExternalVideoFormat("OP_TMNT1.sfd"), "Should not treat .sfd as external");
    OnxMoviePlayer player;
    std::string err;
    Expect(!player.Open("does_not_exist.sfd", std::filesystem::temp_directory_path(), err), "Missing movie should fail");
    Expect(!err.empty(), "Missing movie should set error message");
}

void TestPhase66Fixes() {
    // 1. BvhCollider multi-hit QueryAllLine & QueryAllSphere with triangleIndex & surface tags
    {
        ConvertedMesh mesh;
        MeshPrimitive p1;
        p1.materialName = "water";
        p1.positions = {-5, 2, -5,  5, 2, -5,  0, 2, 5};
        p1.indices = {0, 1, 2};
        MeshPrimitive p2;
        p2.materialName = "jump";
        p2.positions = {-5, 0, -5,  5, 0, -5,  0, 0, 5};
        p2.indices = {0, 1, 2};
        mesh.primitives.push_back(p1);
        mesh.primitives.push_back(p2);

        BvhCollider bvh;
        bvh.BuildFromMesh(mesh);
        std::vector<CollisionHit> hits;
        bvh.QueryAllLine({0, 5, 0}, {0, -5, 0}, hits);
        Expect(hits.size() == 2, "QueryAllLine should return both stacked triangles");
        if (hits.size() == 2) {
            Expect(hits[0].triangleIndex == 0 && hits[0].attribute == SurfaceAttribute::Water,
                   "First line hit should be water triangle index 0");
            Expect(hits[1].triangleIndex == 1 && hits[1].attribute == SurfaceAttribute::Jump,
                   "Second line hit should be jump triangle index 1");
        }
        bvh.QueryAllSphere({0, 1, 0}, 2.0f, nullptr, 0, hits);
        Expect(hits.size() == 2, "QueryAllSphere should return both triangles within radius");
    }

    // 2. Multi-dict case-insensitive texture lookup
    {
        RwTexDictionary* d1 = RwTexDictionaryCreate();
        RwTexDictionary* d2 = RwTexDictionaryCreate();
        RwTexture* t1 = RwTextureCreate(nullptr);
        RwTextureSetName(t1, "m01t_Kabe1");
        RwTexDictionaryAddTexture(d1, t1);
        RwTexDictionarySetCurrent(d2);
        RwTexture* found = OnxRwCompat_FindTextureAnyDict("M01T_KABE1");
        Expect(found == t1, "OnxRwCompat_FindTextureAnyDict should find texture across dicts case-insensitively");
        RwTexDictionaryDestroy(d2);
        RwTexDictionaryDestroy(d1);
    }

    // 3. Parent -> child bone matrix propagation in RpHAnimHierarchyUpdateMatrices
    {
        RpHAnimHierarchy hier{};
        hier.numNodes = 2;
        hier.pMatrixArray = new RwMatrix[2];
        hier.pNodeInfo = new RpHAnimNodeInfo[2];
        hier.pParentIndices = new RwInt32[2]{-1, 0};
        hier.pBindPose = new RwMatrix[2];
        RwMatrixSetIdentity(&hier.pBindPose[0]);
        RwMatrixSetIdentity(&hier.pBindPose[1]);
        hier.pBindPose[0].pos = {10.0f, 0.0f, 0.0f};
        hier.pBindPose[1].pos = {0.0f, 5.0f, 0.0f};
        hier.pNodeInfo[0].nodeID = 1;
        hier.pNodeInfo[1].nodeID = 2;
        Expect(RpHAnimHierarchyUpdateMatrices(&hier) == rwTRUE, "RpHAnimHierarchyUpdateMatrices returns true");
        Expect(std::fabs(hier.pMatrixArray[1].pos.x - 10.0f) < 0.001f &&
               std::fabs(hier.pMatrixArray[1].pos.y - 5.0f) < 0.001f,
               "Child bone matrix should inherit parent translation");
        delete[] hier.pMatrixArray;
        delete[] hier.pNodeInfo;
        delete[] hier.pParentIndices;
        delete[] hier.pBindPose;
    }

    // 4. Rt2dMaestro message queue & handler dispatch + Font width estimate
    {
        static int s_handled = 0;
        s_handled = 0;
        Rt2dMaestro maestro{};
        maestro.internalMsgQueue = new std::vector<Rt2dMessage>();
        Rt2dMaestroSetMessageHandler(&maestro, [](Rt2dMaestro*, Rt2dMessage* msg) -> Rt2dMessage* {
            if (msg && msg->messageType == rt2dMESSAGETYPEBUTTONBYLABEL) ++s_handled;
            return msg;
        });
        Rt2dMessage msg{};
        msg.messageType = rt2dMESSAGETYPEBUTTONBYLABEL;
        Rt2dMaestroPostMessages(&maestro, &msg, 1);
        Rt2dMaestroProcessMessages(&maestro);
        Expect(s_handled == 1, "Rt2dMaestro should dispatch posted message to handler");
        delete static_cast<std::vector<Rt2dMessage>*>(maestro.internalMsgQueue);

        const RwReal w = Rt2dFontGetStringWidth(nullptr, "TMNT2", 16.0f);
        Expect(w > 0.0f, "Rt2dFontGetStringWidth should return positive width");
    }

    // 5. Bug A: RwStreamFindChunk + Rt2dMaestroStreamRead header rewind
    {
        auto pushU32 = [](std::vector<uint8_t>& v, uint32_t x) {
            v.push_back(static_cast<uint8_t>(x & 0xFF));
            v.push_back(static_cast<uint8_t>((x >> 8) & 0xFF));
            v.push_back(static_cast<uint8_t>((x >> 16) & 0xFF));
            v.push_back(static_cast<uint8_t>((x >> 24) & 0xFF));
        };
        std::vector<uint8_t> payload(32, 0);
        std::vector<uint8_t> streamBuf;
        pushU32(streamBuf, rwID_2DMAESTRO);
        pushU32(streamBuf, static_cast<uint32_t>(payload.size()));
        pushU32(streamBuf, 0x1C02000Au);
        streamBuf.insert(streamBuf.end(), payload.begin(), payload.end());

        RwMemory mem{streamBuf.data(), static_cast<RwUInt32>(streamBuf.size())};
        RwStream* s = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &mem);
        Expect(s != nullptr && RwStreamFindChunk(s, rwID_2DMAESTRO, nullptr, nullptr) == rwTRUE,
               "RwStreamFindChunk should locate rwID_2DMAESTRO");
        Rt2dMaestro* m = Rt2dMaestroStreamRead(s);
        Expect(m != nullptr && m->internalTimeline != nullptr,
               "Rt2dMaestroStreamRead should rewind 12B header after RwStreamFindChunk");
        Rt2dMaestroDestroy(m);
        RwStreamClose(s, nullptr);
    }

    // 6. Bug B: RwTexDictionaryForAllTextures transfer ownership without double-free
    {
        RwTexDictionary* src = RwTexDictionaryCreate();
        RwTexDictionary* dst = RwTexDictionaryCreate();
        RwTexture* a = RwTextureCreate(nullptr);
        RwTexture* b = RwTextureCreate(nullptr);
        RwTextureSetName(a, "tex_a");
        RwTextureSetName(b, "tex_b");
        RwTexDictionaryAddTexture(src, a);
        RwTexDictionaryAddTexture(src, b);

        RwTexDictionaryForAllTextures(src, [](RwTexture* tex, void* data) -> RwTexture* {
            RwTexDictionaryAddTexture(static_cast<RwTexDictionary*>(data), tex);
            return tex;
        }, dst);
        Expect(src->count == 0 && dst->count == 2,
               "Transferring textures via RwTexDictionaryForAllTextures should move all entries safely");
        RwTexDictionaryDestroy(src);
        Expect(RwTexDictionaryFindNamedTexture(dst, "tex_a") == a &&
               RwTexDictionaryFindNamedTexture(dst, "tex_b") == b,
               "Transferred textures must remain alive after destroying source dict");
        RwTexDictionaryDestroy(dst);
    }
}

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
    TestDetMathAndDecoupledGameMath64();
    TestWavOggAndAudioEngineLooping();
    TestPhase3Systems();
    TestPhase4Systems();
    TestPhase5Systems();
    TestStage61BinaryParsers();
    TestStage62MaestroAndMovie();
    TestPhase66Fixes();

    if (g_failures > 0) {
        std::cerr << g_failures << " test(s) FAILED.\n";
        return 1;
    }
    std::cout << "All OpenNexus Phase 1-5 & Stage 6.1 unit tests PASSED.\n";
    return 0;
}
