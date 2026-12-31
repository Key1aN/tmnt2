#include "Net/CoopProtocol.hpp"

#include "Core/Sha256.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstring>

namespace opennexus {

namespace {

void WriteU8(std::vector<uint8_t>& b, uint8_t v) { b.push_back(v); }
void WriteU16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(static_cast<uint8_t>(v & 0xFFu));
    b.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
}
void WriteU32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFFu));
}
void WriteU64(std::vector<uint8_t>& b, uint64_t v) {
    for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFFu));
}

bool ReadU8(const uint8_t* d, std::size_t s, std::size_t& off, uint8_t& out) {
    if (off + 1 > s) return false;
    out = d[off++];
    return true;
}
bool ReadU16(const uint8_t* d, std::size_t s, std::size_t& off, uint16_t& out) {
    if (off + 2 > s) return false;
    out = static_cast<uint16_t>(d[off] | (uint16_t(d[off + 1]) << 8));
    off += 2;
    return true;
}
bool ReadU32(const uint8_t* d, std::size_t s, std::size_t& off, uint32_t& out) {
    if (off + 4 > s) return false;
    out = 0;
    for (int i = 0; i < 4; ++i) out |= (uint32_t(d[off + i]) << (8 * i));
    off += 4;
    return true;
}
bool ReadU64(const uint8_t* d, std::size_t s, std::size_t& off, uint64_t& out) {
    if (off + 8 > s) return false;
    out = 0;
    for (int i = 0; i < 8; ++i) out |= (uint64_t(d[off + i]) << (8 * i));
    off += 8;
    return true;
}

uint64_t Fnv1aMix(uint64_t h, uint64_t v) {
    h ^= v;
    h *= 1099511628211ull;
    return h;
}

} // namespace

uint64_t FrameInput::ComputeInputHash() const {
    uint64_t h = 14695981039346656037ull;
    h = Fnv1aMix(h, frame);
    h = Fnv1aMix(h, slot);
    h = Fnv1aMix(h, buttons);
    h = Fnv1aMix(h, static_cast<uint16_t>(moveX));
    h = Fnv1aMix(h, static_cast<uint16_t>(moveY));
    h = Fnv1aMix(h, movieFinished);
    h = Fnv1aMix(h, voicePlaying);
    h = Fnv1aMix(h, syncLoadComplete);
    return h;
}

std::vector<uint8_t> FrameInput::Serialize() const {
    std::vector<uint8_t> b;
    b.reserve(40);
    WriteU32(b, frame);
    WriteU8(b, slot);
    WriteU32(b, buttons);
    WriteU16(b, static_cast<uint16_t>(moveX));
    WriteU16(b, static_cast<uint16_t>(moveY));
    WriteU8(b, movieFinished);
    WriteU8(b, voicePlaying);
    WriteU8(b, syncLoadComplete);
    WriteU32(b, rngEpoch);
    WriteU64(b, rngCallCount);
    WriteU64(b, rngStateHash);
    WriteU64(b, inputHash ? inputHash : ComputeInputHash());
    return b;
}

bool FrameInput::Deserialize(const uint8_t* data, std::size_t size, FrameInput& out) {
    out = {};
    std::size_t off = 0;
    uint16_t mx = 0, my = 0;
    if (!ReadU32(data, size, off, out.frame)) return false;
    if (!ReadU8(data, size, off, out.slot)) return false;
    if (!ReadU32(data, size, off, out.buttons)) return false;
    if (!ReadU16(data, size, off, mx)) return false;
    if (!ReadU16(data, size, off, my)) return false;
    if (!ReadU8(data, size, off, out.movieFinished)) return false;
    if (!ReadU8(data, size, off, out.voicePlaying)) return false;
    if (!ReadU8(data, size, off, out.syncLoadComplete)) return false;
    if (!ReadU32(data, size, off, out.rngEpoch)) return false;
    if (!ReadU64(data, size, off, out.rngCallCount)) return false;
    if (!ReadU64(data, size, off, out.rngStateHash)) return false;
    if (!ReadU64(data, size, off, out.inputHash)) return false;
    out.moveX = static_cast<int16_t>(mx);
    out.moveY = static_cast<int16_t>(my);
    return true;
}

std::string RoomCode::Generate(DetMath::Prng& rng) {
    static constexpr char kAlphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    constexpr uint32_t kLen = 32;
    std::string out = "ONX-";
    for (int i = 0; i < 4; ++i) out.push_back(kAlphabet[rng.Next() % kLen]);
    out.push_back('-');
    for (int i = 0; i < 3; ++i) out.push_back(kAlphabet[rng.Next() % kLen]);
    return out;
}

std::string RoomCode::Normalize(const std::string& raw) {
    std::string out;
    for (char c : raw) {
        if (std::isspace(static_cast<unsigned char>(c))) continue;
        out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    }
    return out;
}

bool RoomCode::IsValid(const std::string& code) {
    if (code.size() != 12) return false;
    if (code.compare(0, 4, "ONX-") != 0 || code[8] != '-') return false;
    const std::size_t kIdx[] = {4, 5, 6, 7, 9, 10, 11};
    for (std::size_t i : kIdx) {
        unsigned char c = static_cast<unsigned char>(code[i]);
        if (!std::isalnum(c)) return false;
    }
    return true;
}

std::string CoopLobbyOptions::ToJsonString() const {
    return nlohmann::ordered_json{
        {"classic_vanilla_shared_screen", classicVanillaSharedScreen},
        {"independent_per_player_camera", independentPerPlayerCamera},
        {"unlocked_tether_distance", unlockedTetherDistance},
        {"separate_hp_bars_and_revive", separateHpBarsAndRevive}
    }.dump(2) + "\n";
}

bool CoopLobbyOptions::FromJsonString(const std::string& jsonText, CoopLobbyOptions& out, std::string& outError) {
    out = {};
    try {
        auto j = nlohmann::json::parse(jsonText);
        out.classicVanillaSharedScreen = j.value("classic_vanilla_shared_screen", true);
        out.independentPerPlayerCamera = j.value("independent_per_player_camera", false);
        out.unlockedTetherDistance = j.value("unlocked_tether_distance", false);
        out.separateHpBarsAndRevive = j.value("separate_hp_bars_and_revive", false);
        return true;
    } catch (const std::exception& e) {
        outError = e.what();
        return false;
    }
}

ModListHandshake ModListHandshake::FromRegistry(const ModRegistry& reg, const std::string& engineApi) {
    ModListHandshake h;
    h.engineApi = engineApi;
    for (const auto& e : reg.Entries()) {
        if (!e.enabled) continue;
        h.mods.emplace_back(e.manifest.id, e.manifest.version);
    }
    std::sort(h.mods.begin(), h.mods.end());
    std::string canonical = "api=" + engineApi + ";";
    for (const auto& [id, ver] : h.mods) {
        canonical += id + "@" + ver + ";";
    }
    h.digestSha256 = Sha256::HashString(canonical);
    return h;
}

bool ModListHandshake::VerifyMatch(
    const ModListHandshake& local,
    const ModListHandshake& remote,
    std::string& outDiff) {
    if (local.digestSha256 == remote.digestSha256) {
        outDiff.clear();
        return true;
    }
    if (local.engineApi != remote.engineApi) {
        outDiff = "Engine API mismatch: local " + local.engineApi + " vs remote " + remote.engineApi;
    } else {
        outDiff = "Active mod list hash mismatch: local " + local.digestSha256.substr(0, 12) +
                  " vs remote " + remote.digestSha256.substr(0, 12);
    }
    return false;
}

LockstepSession::LockstepSession(uint8_t activePlayerCount)
    : m_playerCount(std::max<uint8_t>(1, std::min<uint8_t>(4, activePlayerCount))) {}

void LockstepSession::SubmitInput(const FrameInput& input) {
    if (input.slot >= m_playerCount) return;
    m_buffer[input.frame][input.slot] = input;
}

bool LockstepSession::TryAdvanceFrame(
    uint32_t& outFrame,
    std::vector<FrameInput>& outInputs,
    DesyncReport& outDesync) {
    outDesync = {};
    auto it = m_buffer.find(m_nextFrame);
    if (it == m_buffer.end() || it->second.size() < m_playerCount) {
        return false;
    }

    outFrame = m_nextFrame;
    outInputs.clear();
    outInputs.reserve(m_playerCount);

    for (uint8_t slot = 0; slot < m_playerCount; ++slot) {
        outInputs.push_back(it->second.at(slot));
    }

    // Verify deterministic RNG state hash matches across all peers on this frame.
    const uint64_t refHash = outInputs[0].rngStateHash;
    for (uint8_t slot = 1; slot < m_playerCount; ++slot) {
        if (outInputs[slot].rngStateHash != refHash) {
            outDesync.desynced = true;
            outDesync.frame = m_nextFrame;
            outDesync.expectedHash = refHash;
            outDesync.actualHash = outInputs[slot].rngStateHash;
            outDesync.slotA = 0;
            outDesync.slotB = slot;
            break;
        }
    }

    m_buffer.erase(it);
    ++m_nextFrame;
    return true;
}

} // namespace opennexus
