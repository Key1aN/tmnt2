#pragma once

#include <string>

namespace opennexus {

struct DiscordPresenceState {
    std::string stageName = "Main Menu";
    std::string characterName = "Leonardo";
    int partySize = 1;
    int partyMax = 4;
};

class DiscordPresence {
public:
    bool enabled = false;

    static std::string FormatActivityJson(const DiscordPresenceState& state);
    // Non-blocking best-effort IPC update; safely returns false if Discord is not running.
    bool Update(const DiscordPresenceState& state) const;
};

} // namespace opennexus
