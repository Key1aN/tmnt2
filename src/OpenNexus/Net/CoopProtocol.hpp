#pragma once

#include "Math/DetMath.hpp"
#include "Mod/ModRegistry.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace opennexus {

struct FrameInput {
    uint32_t frame = 0;
    uint8_t slot = 0; // 0..3
    uint32_t buttons = 0;
    int16_t moveX = 0; // quantized [-32767..32767]
    int16_t moveY = 0;
    uint8_t movieFinished = 0;
    uint8_t voicePlaying = 0;
    uint8_t syncLoadComplete = 1;
    uint32_t rngEpoch = 0;
    uint64_t rngCallCount = 0;
    uint64_t rngStateHash = 0;
    uint64_t inputHash = 0;

    uint64_t ComputeInputHash() const;
    std::vector<uint8_t> Serialize() const;
    static bool Deserialize(const uint8_t* data, std::size_t size, FrameInput& out);
};

class RoomCode {
public:
    // Generates an ONX-XXXX-XXX room code using DetMath::Prng.
    static std::string Generate(DetMath::Prng& rng);
    static std::string Normalize(const std::string& raw);
    static bool IsValid(const std::string& code);
};

struct CoopLobbyOptions {
    bool classicVanillaSharedScreen = true;
    bool independentPerPlayerCamera = false;
    bool unlockedTetherDistance = false;
    bool separateHpBarsAndRevive = false;

    std::string ToJsonString() const;
    static bool FromJsonString(const std::string& jsonText, CoopLobbyOptions& out, std::string& outError);
};

struct ModListHandshake {
    std::string engineApi;
    std::vector<std::pair<std::string, std::string>> mods; // sorted (id, version)
    std::string digestSha256;

    static ModListHandshake FromRegistry(const ModRegistry& reg, const std::string& engineApi);
    static bool VerifyMatch(
        const ModListHandshake& local,
        const ModListHandshake& remote,
        std::string& outDiff);
};

struct DesyncReport {
    bool desynced = false;
    uint32_t frame = 0;
    uint64_t expectedHash = 0;
    uint64_t actualHash = 0;
    uint8_t slotA = 0;
    uint8_t slotB = 0;
};

class LockstepSession {
public:
    explicit LockstepSession(uint8_t activePlayerCount = 2);

    void SubmitInput(const FrameInput& input);
    bool TryAdvanceFrame(uint32_t& outFrame, std::vector<FrameInput>& outInputs, DesyncReport& outDesync);
    uint32_t CurrentFrame() const { return m_nextFrame; }
    uint8_t ActivePlayerCount() const { return m_playerCount; }

private:
    uint8_t m_playerCount = 2;
    uint32_t m_nextFrame = 0;
    std::unordered_map<uint32_t, std::unordered_map<uint8_t, FrameInput>> m_buffer;
};

} // namespace opennexus
