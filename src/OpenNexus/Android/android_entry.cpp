#include "Android/AndroidPlatform.hpp"
#include "Core/SemVer.hpp"
#include "Core/StoragePaths.hpp"
#include "Math/DetMath.hpp"
#include "Net/CoopProtocol.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

int main(int, char**) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        SDL_Log("OpenNexus Android init failed: %s", SDL_GetError());
        return 1;
    }

    const auto paths = opennexus::StoragePaths::Resolve(".");
    opennexus::DetMath::Prng prng;
    prng.Seed(0x2004u);
    const std::string room = opennexus::RoomCode::Generate(prng);

    opennexus::TouchLayoutConfig touch;
    touch.gamepadConnected = false;

    SDL_Log("OpenNexus v%s (API %s) Android ARM64 ready. root=%s coop=%s touch=%s",
            opennexus::kEngineVersion,
            opennexus::kEngineApiVersion,
            paths.root.string().c_str(),
            room.c_str(),
            touch.ShouldRenderTouchControls() ? "visible" : "auto-hidden");

    SDL_Quit();
    return 0;
}
