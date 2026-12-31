#include "Social/DiscordPresence.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstring>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace opennexus {

std::string DiscordPresence::FormatActivityJson(const DiscordPresenceState& state) {
    nlohmann::ordered_json j = {
        {"cmd", "SET_ACTIVITY"},
        {"args", {
            {"activity", {
                {"details", "Stage: " + state.stageName},
                {"state", "Playing as " + state.characterName},
                {"party", {{"size", {state.partySize, state.partyMax}}}}
            }}
        }},
        {"nonce", "opennexus-1"}
    };
    return j.dump();
}

bool DiscordPresence::Update(const DiscordPresenceState& state) const {
    if (!enabled) return false;
#if defined(_WIN32)
    HANDLE pipe = CreateFileA(R"(\\.\pipe\discord-ipc-0)", GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (pipe == INVALID_HANDLE_VALUE) return false;
    const std::string payload = FormatActivityJson(state);
    uint32_t header[2] = {1u, static_cast<uint32_t>(payload.size())};
    DWORD written = 0;
    WriteFile(pipe, header, sizeof(header), &written, nullptr);
    WriteFile(pipe, payload.data(), static_cast<DWORD>(payload.size()), &written, nullptr);
    CloseHandle(pipe);
    return true;
#else
    (void)state;
    return false;
#endif
}

} // namespace opennexus
