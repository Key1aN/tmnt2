#include "Launcher/LauncherApp.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>

int main(int argc, char* argv[]) {
    std::optional<std::filesystem::path> overrideRoot;
    bool smokeTest = false;
    bool enableAiBridge = false;
    int aiBridgePort = 39471;
    std::string pendingUri;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--smoke-test") == 0) {
            smokeTest = true;
        } else if (std::strcmp(argv[i], "--root") == 0 && i + 1 < argc) {
            overrideRoot = std::filesystem::path(argv[++i]);
        } else if (std::strcmp(argv[i], "--ai-bridge") == 0) {
            enableAiBridge = true;
        } else if (std::strcmp(argv[i], "--ai-bridge-port") == 0 && i + 1 < argc) {
            aiBridgePort = std::atoi(argv[++i]);
        } else if (std::strncmp(argv[i], "opennexus://", 12) == 0) {
            pendingUri = argv[i];
        }
    }

    const std::filesystem::path exeDir =
        (argc > 0 && argv[0] != nullptr)
            ? std::filesystem::absolute(argv[0]).parent_path()
            : std::filesystem::current_path();

    opennexus::LauncherApp app(exeDir, overrideRoot);
    app.Initialize();
    if (enableAiBridge) {
        app.SetAiBridgeEnabled(true, static_cast<uint16_t>(aiBridgePort));
    }
    if (!pendingUri.empty()) {
        app.HandleUriArgument(pendingUri);
    }

    if (smokeTest) {
        if (!app.SmokeTestCheck()) return 1;
        return 0;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "OpenNexus Launcher",
        1120,
        720,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_SetRenderVSync(renderer, 1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    app.ApplyNeutralTheme();

    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            }
        }

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        app.Render();

        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 28, 30, 33, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
    }

    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
