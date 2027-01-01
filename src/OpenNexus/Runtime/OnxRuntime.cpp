#include "Runtime/OnxRuntime.hpp"

#include "Assets/LpacReader.hpp"
#include "Assets/RwMeshToGlb.hpp"
#include "Assets/RwTextureToPng.hpp"
#include "Assets/UiTimeline.hpp"
#include "Audio/AudioEngine.hpp"
#include "Compat/RwCompat/rpworld.h"
#include "Compat/RwCompat/rpcollis.h"
#include "Compat/RwCompat/rphanim.h"
#include "Compat/RwCompat/rpskin.h"
#include "Compat/RwCompat/rptoon.h"
#include "Compat/RwCompat/rpuvanim.h"
#include "Compat/RwCompat/rppvs.h"
#include "Compat/RwCompat/rprandom.h"
#include "Compat/RwCompat/rplodatm.h"
#include "Compat/RwCompat/rpmatfx.h"
#include "Compat/RwCompat/rt2d.h"
#include "Compat/RwCompat/rt2danim.h"
#include "Compat/RwCompat/rtpitexd.h"
#include "Compat/RwCompat/rwcore.h"
#include "Core/StoragePaths.hpp"
#include "Render/GlRenderBackend.hpp"
#include "Render/GraphicsOptions.hpp"
#include "Save/SaveProfileManager.hpp"
#include "Video/OnxMoviePlayer.hpp"
#include "Vfs/VirtualFileSystem.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <vector>

namespace opennexus {

namespace {

enum class AppMode {
    Title,
    Stage,
    Movie
};

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

void BuildPerspectiveViewProj(
    float out[16],
    const float eye[3],
    const float target[3],
    float fovYDeg,
    float aspect,
    float zNear,
    float zFar) {
    auto sub = [](const float a[3], const float b[3], float r[3]) {
        r[0] = a[0] - b[0]; r[1] = a[1] - b[1]; r[2] = a[2] - b[2];
    };
    auto normalize = [](float v[3]) {
        const float len = std::sqrt(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
        if (len > 1e-6f) { v[0] /= len; v[1] /= len; v[2] /= len; }
    };
    auto cross = [](const float a[3], const float b[3], float r[3]) {
        r[0] = a[1]*b[2] - a[2]*b[1];
        r[1] = a[2]*b[0] - a[0]*b[2];
        r[2] = a[0]*b[1] - a[1]*b[0];
    };
    auto dot = [](const float a[3], const float b[3]) {
        return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
    };

    float f[3]; sub(target, eye, f); normalize(f);
    const float upHint[3] = {0.0f, 1.0f, 0.0f};
    float s[3]; cross(f, upHint, s); normalize(s);
    float u[3]; cross(s, f, u);

    float view[16]{};
    view[0] = s[0]; view[4] = s[1]; view[8]  = s[2]; view[12] = -dot(s, eye);
    view[1] = u[0]; view[5] = u[1]; view[9]  = u[2]; view[13] = -dot(u, eye);
    view[2] = -f[0]; view[6] = -f[1]; view[10] = -f[2]; view[14] = dot(f, eye);
    view[15] = 1.0f;

    const float fTan = 1.0f / std::tan((fovYDeg * 0.5f) * 3.1415926535f / 180.0f);
    float proj[16]{};
    proj[0] = fTan / (aspect > 0.01f ? aspect : 1.0f);
    proj[5] = fTan;
    proj[10] = -(zFar + zNear) / (zFar - zNear);
    proj[11] = -1.0f;
    proj[14] = -(2.0f * zFar * zNear) / (zFar - zNear);

    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            out[col * 4 + row] =
                proj[0 * 4 + row] * view[col * 4 + 0] +
                proj[1 * 4 + row] * view[col * 4 + 1] +
                proj[2 * 4 + row] * view[col * 4 + 2] +
                proj[3 * 4 + row] * view[col * 4 + 3];
        }
    }
}

bool SaveFramebufferPng(IRenderBackend& backend, const std::filesystem::path& outPath, std::string& outError) {
    std::vector<uint8_t> raw;
    int w = 0, h = 0;
    if (!backend.ReadbackFramebufferRGBA(raw, w, h) || w <= 0 || h <= 0) {
        outError = "Framebuffer readback failed.";
        return false;
    }
    // Flip vertically from OpenGL origin (bottom-left) to PNG origin (top-left).
    std::vector<uint8_t> flipped(raw.size());
    const std::size_t rowBytes = static_cast<std::size_t>(w) * 4u;
    for (int y = 0; y < h; ++y) {
        std::memcpy(
            flipped.data() + static_cast<std::size_t>(y) * rowBytes,
            raw.data() + static_cast<std::size_t>(h - 1 - y) * rowBytes,
            rowBytes);
    }
    return RwTextureToPng::WritePngRgba(outPath, flipped.data(), w, h, outError);
}

std::filesystem::path FindLpac(const std::filesystem::path& baseDir, const std::string& name) {
    const std::string target = ToLower(name.find(".lpac") != std::string::npos ? name : name + ".lpac");
    const std::vector<std::filesystem::path> candidates = {
        baseDir / "afs" / "common" / (name + ".lpac"),
        baseDir / "afs" / "stage" / (name + ".lpac"),
        baseDir / "afs" / "player" / (name + ".lpac"),
        baseDir / (name + ".lpac"),
    };
    for (const auto& c : candidates) {
        if (std::filesystem::exists(c)) return c;
    }
    if (std::filesystem::exists(baseDir / "afs")) {
        std::error_code ec;
        for (auto it = std::filesystem::recursive_directory_iterator(baseDir / "afs", ec);
             it != std::filesystem::recursive_directory_iterator(); ++it) {
            if (!it->is_regular_file()) continue;
            if (ToLower(it->path().filename().string()) == target) {
                return it->path();
            }
        }
    }
    return {};
}

struct LoadedStage {
    RpWorld* world = nullptr;
    RwTexDictionary* texDict = nullptr;
    std::vector<RpClump*> clumps;
    std::vector<RtAnimAnimation*> anims;
    float center[3]{0.0f, 0.0f, 0.0f};
    float radius = 15.0f;

    void Clear() {
        for (auto* a : anims) RtAnimAnimationDestroy(a);
        anims.clear();
        for (auto* c : clumps) RpClumpDestroy(c);
        clumps.clear();
        if (world) { RpWorldDestroy(world); world = nullptr; }
        if (texDict) { RwTexDictionaryDestroy(texDict); texDict = nullptr; }
    }
};

struct LoadedTitle {
    RwTexDictionary* texDict = nullptr;
    Rt2dMaestro* maestro = nullptr;
    std::vector<RwTexture*> layerTextures;

    void Clear() {
        layerTextures.clear();
        if (maestro) { Rt2dMaestroDestroy(maestro); maestro = nullptr; }
        if (texDict) { RwTexDictionaryDestroy(texDict); texDict = nullptr; }
    }
};

void ComputeStageBounds(const std::vector<LpacChunk>& chunks, float center[3], float& radius) {
    float minV[3] = {1e9f, 1e9f, 1e9f};
    float maxV[3] = {-1e9f, -1e9f, -1e9f};
    bool any = false;
    for (const auto& ch : chunks) {
        if (ch.type != LpacType::MODEL_BSP && ch.type != LpacType::MAP_MODEL) continue;
        ConvertedMesh m;
        std::string err;
        if (!RwMeshToGlb::ParseRwWorld(ch.payload, ch.name, m, err)) continue;
        for (const auto& p : m.primitives) {
            for (std::size_t i = 0; i + 2 < p.positions.size(); i += 3) {
                for (int k = 0; k < 3; ++k) {
                    const float v = p.positions[i + k];
                    if (std::isfinite(v)) {
                        minV[k] = std::min(minV[k], v);
                        maxV[k] = std::max(maxV[k], v);
                        any = true;
                    }
                }
            }
        }
    }
    if (any) {
        for (int k = 0; k < 3; ++k) center[k] = 0.5f * (minV[k] + maxV[k]);
        const float dx = maxV[0] - minV[0];
        const float dy = maxV[1] - minV[1];
        const float dz = maxV[2] - minV[2];
        radius = std::max(5.0f, 0.5f * std::sqrt(dx*dx + dy*dy + dz*dz));
    }
}

bool LoadStageAssets(const std::filesystem::path& baseDir, const std::string& stageId, LoadedStage& out) {
    out.Clear();
    const auto stagePath = FindLpac(baseDir, stageId);
    if (stagePath.empty()) {
        std::cerr << "[OpenNexus] Stage LPAC not found for: " << stageId << "\n";
        return false;
    }

    std::vector<LpacChunk> chunks;
    std::string err;
    if (!LpacReader::LoadFile(stagePath, chunks, err)) {
        std::cerr << "[OpenNexus] Failed reading " << stagePath << ": " << err << "\n";
        return false;
    }

    out.texDict = RwTexDictionaryCreate();
    RwTexDictionarySetCurrent(out.texDict);

    // 1. Load all texture dictionaries first so worlds/clumps resolve real textures.
    for (const auto& ch : chunks) {
        if (ch.type != LpacType::TEXTURE_DICT && ch.type != LpacType::ADD_TEXTURE_DICT) continue;
        RwMemory mem{const_cast<RwUInt8*>(ch.payload.data()), static_cast<RwUInt32>(ch.payload.size())};
        if (RwStream* s = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &mem)) {
            if (RwTexDictionary* td = RtPITexDictionaryStreamRead(s)) {
                for (RwInt32 i = 0; i < td->count; ++i) {
                    if (td->textures[i]) {
                        RwTexDictionaryAddTexture(out.texDict, td->textures[i]);
                        td->textures[i] = nullptr;
                    }
                }
                RwTexDictionaryDestroy(td);
            }
            RwStreamClose(s, nullptr);
        }
    }

    // 2. Load stage world geometry + BVH collision (prefer visual world chunk over 'collision').
    ComputeStageBounds(chunks, out.center, out.radius);
    const LpacChunk* visualWorld = nullptr;
    const LpacChunk* fallbackWorld = nullptr;
    for (const auto& ch : chunks) {
        if (ch.type != LpacType::MODEL_BSP && ch.type != LpacType::MAP_MODEL) continue;
        if (ch.name != "collision") {
            visualWorld = &ch;
            break;
        }
        if (!fallbackWorld) fallbackWorld = &ch;
    }
    const LpacChunk* chosenWorld = visualWorld ? visualWorld : fallbackWorld;
    if (chosenWorld) {
        RwMemory mem{const_cast<RwUInt8*>(chosenWorld->payload.data()), static_cast<RwUInt32>(chosenWorld->payload.size())};
        if (RwStream* s = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &mem)) {
            out.world = RpWorldStreamRead(s);
            RwStreamClose(s, nullptr);
        }
        std::cout << "[OpenNexus] World chunk: '" << chosenWorld->name << "' (size=" << chosenWorld->payload.size() << ")\n";
    }

    // 3. Load up to 2 enemy/prop clumps from the stage LPAC.
    for (const auto& ch : chunks) {
        if (ch.type != LpacType::MODEL && ch.type != LpacType::MODEL_TOON) continue;
        if (out.clumps.size() >= 2) break;
        RwMemory mem{const_cast<RwUInt8*>(ch.payload.data()), static_cast<RwUInt32>(ch.payload.size())};
        if (RwStream* s = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &mem)) {
            if (RpClump* c = RpClumpStreamRead(s)) {
                if (RwFrame* f = RpClumpGetFrame(c)) {
                    f->modelling.pos = {out.center[0] + 2.5f, out.center[1], out.center[2]};
                }
                out.clumps.push_back(c);
            }
            RwStreamClose(s, nullptr);
        }
    }

    // 4. Load Leonardo player clump from leonardo.lpac if available.
    const auto leoPath = FindLpac(baseDir, "leonardo");
    if (!leoPath.empty()) {
        std::vector<LpacChunk> leoChunks;
        if (LpacReader::LoadFile(leoPath, leoChunks, err)) {
            for (const auto& ch : leoChunks) {
                if (ch.type != LpacType::TEXTURE_DICT && ch.type != LpacType::ADD_TEXTURE_DICT) continue;
                RwMemory mem{const_cast<RwUInt8*>(ch.payload.data()), static_cast<RwUInt32>(ch.payload.size())};
                if (RwStream* s = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &mem)) {
                    if (RwTexDictionary* td = RtPITexDictionaryStreamRead(s)) {
                        for (RwInt32 i = 0; i < td->count; ++i) {
                            if (td->textures[i]) {
                                RwTexDictionaryAddTexture(out.texDict, td->textures[i]);
                                td->textures[i] = nullptr;
                            }
                        }
                        RwTexDictionaryDestroy(td);
                    }
                    RwStreamClose(s, nullptr);
                }
            }
            for (const auto& ch : leoChunks) {
                if (ch.type != LpacType::MODEL && ch.type != LpacType::MODEL_TOON) continue;
                RwMemory mem{const_cast<RwUInt8*>(ch.payload.data()), static_cast<RwUInt32>(ch.payload.size())};
                if (RwStream* s = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &mem)) {
                    if (RpClump* c = RpClumpStreamRead(s)) {
                        if (RwFrame* f = RpClumpGetFrame(c)) {
                            f->modelling.pos = {out.center[0], out.center[1], out.center[2]};
                        }
                        out.clumps.insert(out.clumps.begin(), c);
                        RwStreamClose(s, nullptr);
                        break;
                    }
                    RwStreamClose(s, nullptr);
                }
            }
        }
    }

            // Also log sample textures & world materials on first frame
            std::cout << "[OpenNexus] Stage textures=" << out.texDict->count << " sample=[";
            for (RwInt32 i = 0; i < std::min<RwInt32>(out.texDict->count, 5); ++i) {
                if (i) std::cout << ",";
                std::cout << (out.texDict->textures[i] ? out.texDict->textures[i]->name : "?");
            }
            std::cout << "] worldMats=" << (out.world ? out.world->numMaterials : 0) << " [";
            if (out.world) {
                for (RwInt32 i = 0; i < std::min<RwInt32>(out.world->numMaterials, 5); ++i) {
                    if (i) std::cout << ",";
                    std::cout << (out.world->materials[i] ? out.world->materials[i]->name : "?");
                }
            }
            std::cout << "]\n";
    return true;
}

bool LoadTitleAssets(const std::filesystem::path& baseDir, LoadedTitle& out) {
    out.Clear();
    const auto titlePath = FindLpac(baseDir, "Title2");
    if (titlePath.empty()) {
        std::cerr << "[OpenNexus] Title2.lpac not found under " << baseDir << "\n";
        return false;
    }

    std::vector<LpacChunk> chunks;
    std::string err;
    if (!LpacReader::LoadFile(titlePath, chunks, err)) {
        std::cerr << "[OpenNexus] Failed reading Title2.lpac: " << err << "\n";
        return false;
    }

    out.texDict = RwTexDictionaryCreate();
    RwTexDictionarySetCurrent(out.texDict);

    for (const auto& ch : chunks) {
        if (ch.type == LpacType::TEXTURE_DICT || ch.type == LpacType::ADD_TEXTURE_DICT) {
            RwMemory mem{const_cast<RwUInt8*>(ch.payload.data()), static_cast<RwUInt32>(ch.payload.size())};
            if (RwStream* s = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &mem)) {
                if (RwTexDictionary* td = RtPITexDictionaryStreamRead(s)) {
                    for (RwInt32 i = 0; i < td->count; ++i) {
                        if (td->textures[i]) {
                            out.layerTextures.push_back(td->textures[i]);
                            RwTexDictionaryAddTexture(out.texDict, td->textures[i]);
                            td->textures[i] = nullptr;
                        }
                    }
                    RwTexDictionaryDestroy(td);
                }
                RwStreamClose(s, nullptr);
            }
        } else if (ch.type == LpacType::ANIM2D && !out.maestro) {
            RwMemory mem{const_cast<RwUInt8*>(ch.payload.data()), static_cast<RwUInt32>(ch.payload.size())};
            if (RwStream* s = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &mem)) {
                out.maestro = Rt2dMaestroStreamRead(s);
                RwStreamClose(s, nullptr);
            }
        }
    }

    std::cout << "[OpenNexus] Loaded Title2.lpac | textures=" << out.layerTextures.size()
              << " | maestro=" << (out.maestro ? "ok" : "missing") << "\n";
    return true;
}

} // namespace

OnxLaunchOptions ParseLaunchArgs(int argc, char* argv[]) {
    OnxLaunchOptions opts;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--root" && i + 1 < argc) {
            opts.rootDir = argv[++i];
        } else if (arg == "--profile" && i + 1 < argc) {
            opts.profile = argv[++i];
        } else if (arg == "--safe-mode") {
            opts.safeMode = true;
        } else if (arg == "--headless") {
            opts.headless = true;
        } else if (arg.rfind("--dev-stage=", 0) == 0) {
            opts.devStage = arg.substr(12);
        } else if (arg.rfind("--play-movie=", 0) == 0) {
            opts.playMovie = arg.substr(13);
        } else if (arg == "--smoke-frames" && i + 1 < argc) {
            opts.smokeFrames = std::max(0, std::atoi(argv[++i]));
        } else if (arg == "--screenshot" && i + 1 < argc) {
            opts.screenshotPath = argv[++i];
        } else if (arg == "--inject-input" && i + 1 < argc) {
            opts.injectInput = argv[++i];
        } else if (arg == "--width" && i + 1 < argc) {
            opts.width = std::max(320, std::atoi(argv[++i]));
        } else if (arg == "--height" && i + 1 < argc) {
            opts.height = std::max(240, std::atoi(argv[++i]));
        }
    }
    if (opts.rootDir.empty()) {
        opts.rootDir = std::filesystem::current_path();
    }
    return opts;
}

int RunOpenNexusApp(const OnxLaunchOptions& opts) {
    const std::filesystem::path baseDir = opts.rootDir / "base";
    const std::filesystem::path savesDir = opts.rootDir / "saves";
    const std::filesystem::path cacheDir = opts.rootDir / "cache";

    std::error_code ec;
    std::filesystem::create_directories(savesDir, ec);
    std::filesystem::create_directories(cacheDir, ec);

    // 1. Mount VFS (read-only base/).
    VirtualFileSystem vfs;
    std::string vfsErr;
    if (std::filesystem::exists(baseDir)) {
        vfs.MountLooseFolder("base", baseDir, vfsErr);
    }
    OnxRwCompat_SetVfs(&vfs);

    // 2. Load/verify JSON save profile (pure vanilla 0/1/2 difficulty).
    SaveProfileManager saveMgr(savesDir);
    ModernSaveData saveData = ModernSaveData::CreateDefault(opts.profile);
    std::string saveErr;
    if (!saveMgr.LoadProfile(opts.profile, saveData, saveErr)) {
        saveData = ModernSaveData::CreateDefault(opts.profile);
        saveData.payload.option.play.difficulty = 1; // vanilla Normal
        saveMgr.SaveProfile(opts.profile, saveData, saveErr);
    }
    std::cout << "[OpenNexus] Save profile '" << opts.profile
              << "' ready | difficulty=" << saveData.payload.option.play.difficulty
              << " | path=" << saveMgr.ProfileSavePath(opts.profile).string() << "\n";

    // 3. Init SDL3 window (hidden offscreen when --headless).
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | (opts.headless ? 0u : SDL_INIT_AUDIO))) {
        std::cerr << "[OpenNexus] SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    SDL_Window* window = nullptr;
    if (!opts.headless) {
        window = SDL_CreateWindow(
            "OpenNexus — TMNT2 (64-bit)",
            opts.width,
            opts.height,
            SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
        if (!window) {
            std::cerr << "[OpenNexus] SDL_CreateWindow failed: " << SDL_GetError() << "\n";
            SDL_Quit();
            return 1;
        }
    }

    GraphicsOptions gfxOpts{};
    gfxOpts.width = opts.width;
    gfxOpts.height = opts.height;
    gfxOpts.vsync = !opts.headless;

    auto backend = CreateGlRenderBackend();
    std::string glErr;
    if (!backend->Initialize(window, opts.width, opts.height, gfxOpts, glErr)) {
        std::cerr << "[OpenNexus] OpenGL backend init failed: " << glErr << "\n";
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    std::cout << "[OpenNexus] Renderer: " << backend->DeviceName()
              << " (" << opts.width << "x" << opts.height
              << (opts.headless ? ", headless" : "") << ")\n";
    OnxRwCompat_SetRenderBackend(backend.get());
    OnxRwCompat_SetLogoEnabled(false); // Unconditionally disabled

    AudioEngine audio;
    if (opts.headless) {
        audio.InitializeHeadless(48000);
    } else {
        std::string aerr;
        audio.Initialize(48000, &aerr);
    }

    RwEngineInit(nullptr, rwENGINEINITFREELISTS, (4u << 20));
    RpWorldPluginAttach();
    RpCollisionPluginAttach();
    RpHAnimPluginAttach();
    RpSkinPluginAttach();
    RpToonPluginAttach();
    RpUVAnimPluginAttach();
    RpPVSPluginAttach();
    RpRandomPluginAttach();
    RpLODAtomicPluginAttach();
    RpMatFXPluginAttach();
    RtAnimInitialize();

    AppMode mode = AppMode::Title;
    if (!opts.playMovie.empty()) mode = AppMode::Movie;
    else if (!opts.devStage.empty()) mode = AppMode::Stage;

    LoadedStage stage;
    LoadedTitle title;
    OnxMoviePlayer movie;
    TextureHandle movieTex = 0;

    if (mode == AppMode::Stage) {
        LoadStageAssets(baseDir, opts.devStage, stage);
    } else if (mode == AppMode::Movie) {
        std::filesystem::path mpath = opts.playMovie;
        if (!std::filesystem::exists(mpath)) {
            mpath = baseDir / "movies" / opts.playMovie;
        }
        std::string merr;
        if (!movie.Open(mpath, cacheDir, merr)) {
            std::cerr << "[OpenNexus] Movie open failed: " << merr << "\n";
            if (!opts.headless) {
                backend->Shutdown();
                if (window) SDL_DestroyWindow(window);
                SDL_Quit();
                return 1;
            }
        } else {
            std::cout << "[OpenNexus] Playing movie " << mpath.filename().string()
                      << " (" << movie.Width() << "x" << movie.Height()
                      << " @ " << movie.FrameRate() << " fps, " << movie.DurationSec() << "s)\n";
        }
    } else {
        LoadTitleAssets(baseDir, title);
    }

    bool running = true;
    int frameCount = 0;
    int decodedMovieFrames = 0;
    float camYaw = 0.45f;
    float camPitch = 0.35f;
    float playerPos[3] = {stage.center[0], stage.center[1], stage.center[2]};
    const uint64_t startTicks = SDL_GetTicks();

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                if (ev.key.key == SDLK_ESCAPE) {
                    running = false;
                } else if (mode == AppMode::Title && (ev.key.key == SDLK_RETURN || ev.key.key == SDLK_SPACE)) {
                    mode = AppMode::Stage;
                    LoadStageAssets(baseDir, "st01t", stage);
                    std::memcpy(playerPos, stage.center, sizeof(playerPos));
                }
            }
        }

        if (!opts.headless && mode == AppMode::Stage) {
            const bool* keys = SDL_GetKeyboardState(nullptr);
            const float moveSpeed = 0.18f;
            if (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]) playerPos[0] -= moveSpeed;
            if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) playerPos[0] += moveSpeed;
            if (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]) playerPos[2] -= moveSpeed;
            if (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) playerPos[2] += moveSpeed;
            if (keys[SDL_SCANCODE_Q]) camYaw -= 0.03f;
            if (keys[SDL_SCANCODE_E]) camYaw += 0.03f;
            if (!stage.clumps.empty() && stage.clumps[0]->frame) {
                stage.clumps[0]->frame->modelling.pos = {playerPos[0], playerPos[1], playerPos[2]};
            }
        }

        const float elapsed = static_cast<float>(SDL_GetTicks() - startTicks) * 0.001f;
        CameraState cam{};
        SceneLightState lights{};
        lights.keyDir[0] = 0.45f; lights.keyDir[1] = 0.85f; lights.keyDir[2] = 0.50f;
        lights.keyColor[0] = 1.0f; lights.keyColor[1] = 0.96f; lights.keyColor[2] = 0.88f;

        if (mode == AppMode::Stage) {
            const float dist = std::clamp(stage.radius * 0.65f, 8.0f, 38.0f);
            const float angle = camYaw + elapsed * 0.15f;
            const float eye[3] = {
                playerPos[0] + std::sin(angle) * std::cos(camPitch) * dist,
                playerPos[1] + std::sin(camPitch) * dist * 0.85f + 2.5f,
                playerPos[2] + std::cos(angle) * std::cos(camPitch) * dist
            };
            BuildPerspectiveViewProj(
                cam.viewProj,
                eye,
                playerPos,
                55.0f,
                static_cast<float>(opts.width) / static_cast<float>(opts.height),
                0.2f,
                stage.radius * 6.0f + 200.0f);
            std::memcpy(cam.eyePos, eye, sizeof(eye));

            const float clearRgba[4] = {0.10f, 0.13f, 0.19f, 1.0f};
            backend->BeginFrame(cam, lights, clearRgba);
            if (stage.world) RpWorldRender(stage.world);
            for (auto* c : stage.clumps) RpClumpRender(c);
        } else if (mode == AppMode::Movie) {
            const float clearRgba[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            backend->BeginFrame(cam, lights, clearRgba);
            if (movie.IsOpen()) {
                MovieFrame mf;
                if (movie.DecodeNextFrame(mf) && !mf.rgbaPixels.empty()) {
                    ++decodedMovieFrames;
                    if (!movieTex) {
                        uint64_t lumSum = 0;
                        for (std::size_t k = 0; k < mf.rgbaPixels.size(); k += 4) lumSum += mf.rgbaPixels[k];
                        std::cout << "[OpenNexus] Movie first frame: " << mf.width << "x" << mf.height
                                  << " rSum=" << lumSum << "\n";
                        TextureDesc td;
                        td.width = mf.width;
                        td.height = mf.height;
                        td.rgbaPixels = mf.rgbaPixels;
                        td.clampToEdge = true;
                        movieTex = backend->CreateTexture(td);
                    } else {
                        backend->UpdateTextureRGBA(movieTex, mf.width, mf.height, mf.rgbaPixels.data());
                    }
                }
                if (decodedMovieFrames > 0 && opts.smokeFrames > 0 && frameCount + 1 == opts.smokeFrames) {
                    uint64_t lumSum = 0;
                    for (std::size_t k = 0; k < mf.rgbaPixels.size(); k += 4) lumSum += mf.rgbaPixels[k];
                    std::cout << "[OpenNexus] Movie decoded frames=" << decodedMovieFrames
                              << " lastFrame rSum=" << lumSum
                              << " aSum=" << (mf.rgbaPixels.size() >= 4 ? (int)mf.rgbaPixels[3] : -1) << "\n";
                }
                if (movieTex) {
                    const float sw = static_cast<float>(opts.width);
                    const float sh = static_cast<float>(opts.height);
                    const float aspect = static_cast<float>(movie.Width()) / static_cast<float>(std::max(1, movie.Height()));
                    float dw = sw;
                    float dh = sw / aspect;
                    if (dh > sh) { dh = sh; dw = sh * aspect; }
                    DrawQuad2DCmd q{};
                    q.x = (sw - dw) * 0.5f;
                    q.y = (sh - dh) * 0.5f;
                    q.w = dw;
                    q.h = dh;
                    q.texture = movieTex;
                    backend->DrawQuad2D(q);
                }
            }
        } else {
            const float clearRgba[4] = {0.06f, 0.07f, 0.10f, 1.0f};
            backend->BeginFrame(cam, lights, clearRgba);
            if (title.maestro) {
                Rt2dMaestroAddDeltaTime(title.maestro, 1.0f / 60.0f);
                Rt2dMaestroRender(title.maestro);
            }
            // Fallback layered showcase from real Title2.lpac textures in neutral widescreen layout.
            if (!title.layerTextures.empty()) {
                const float sw = static_cast<float>(opts.width);
                const float sh = static_cast<float>(opts.height);
                const int cols = 5;
                const float tileW = sw / static_cast<float>(cols);
                const float tileH = sh / 4.0f;
                for (std::size_t i = 0; i < title.layerTextures.size() && i < 20; ++i) {
                    RwTexture* t = title.layerTextures[i];
                    if (!t || !t->raster || !t->raster->gpuHandle) continue;
                    const int cx = static_cast<int>(i % cols);
                    const int cy = static_cast<int>(i / cols);
                    DrawQuad2DCmd q{};
                    q.x = cx * tileW + 8.0f;
                    q.y = cy * tileH + 8.0f;
                    q.w = tileW - 16.0f;
                    q.h = tileH - 16.0f;
                    q.texture = t->raster->gpuHandle;
                    backend->DrawQuad2D(q);
                }
            }
        }

        if (!opts.screenshotPath.empty() &&
            ((opts.smokeFrames > 0 && frameCount + 1 == opts.smokeFrames) ||
             (opts.smokeFrames == 0 && frameCount == 2))) {
            std::string perr;
            if (SaveFramebufferPng(*backend, opts.screenshotPath, perr)) {
                std::cout << "[OpenNexus] Wrote screenshot: " << opts.screenshotPath.string() << "\n";
            } else {
                std::cerr << "[OpenNexus] Screenshot failed: " << perr << "\n";
            }
        }

        backend->EndFrame();
        ++frameCount;

        if (opts.smokeFrames > 0 && frameCount >= opts.smokeFrames) {
            running = false;
        }
    }

    if (movieTex) backend->DestroyTexture(movieTex);
    movie.Close();
    stage.Clear();
    title.Clear();
    audio.Shutdown();
    backend->Shutdown();
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

} // namespace opennexus
