#include "Save/SaveConverter.hpp"

#include <nlohmann/json.hpp>

#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace opennexus {

namespace {

std::string BytesToHex(const uint8_t* data, std::size_t size) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.resize(size * 2);
    for (std::size_t i = 0; i < size; ++i) {
        out[i * 2] = kHex[(data[i] >> 4) & 0xF];
        out[i * 2 + 1] = kHex[data[i] & 0xF];
    }
    return out;
}

bool HexToBytes(const std::string& hex, uint8_t* out, std::size_t expectedSize) {
    if (hex.size() != expectedSize * 2) return false;
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return -1;
    };
    for (std::size_t i = 0; i < expectedSize; ++i) {
        int hi = nibble(hex[i * 2]);
        int lo = nibble(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return true;
}

uint32_t ComputePayloadChecksum(const LegacySavePayload& payload) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(&payload);
    uint32_t sum = 0;
    for (std::size_t i = 0; i < sizeof(LegacySavePayload); ++i) {
        sum += p[i];
    }
    return sum & 0xFFu;
}

int CountBits(const uint8_t* data, std::size_t byteCount) {
    int count = 0;
    for (std::size_t i = 0; i < byteCount; ++i) {
        uint8_t v = data[i];
        while (v) {
            count += (v & 1u);
            v >>= 1;
        }
    }
    return count;
}

} // namespace

int ModernSaveData::NormalizeDifficulty(int rawDifficulty, std::optional<int>& outNormalizedFrom) {
    // Blueprint Rule #5: strictly vanilla Easy=0, Normal=1, Hard=2.
    if (rawDifficulty >= 3) {
        outNormalizedFrom = rawDifficulty;
        return 2; // clamp legacy custom difficulties (3/4/5/...) to Hard
    }
    if (rawDifficulty < 0) {
        outNormalizedFrom = rawDifficulty;
        return 1; // Normal
    }
    outNormalizedFrom = std::nullopt;
    return rawDifficulty;
}

SaveSummary ModernSaveData::ComputeSummary() const {
    SaveSummary s;
    const uint8_t* rec = payload.recordRaw;

    // Secret flags occupy the first 0x20 bytes of CSecretRecord (unlocked + unnotified).
    s.secretsUnlocked = CountBits(rec + kRecordOffsetSecret, 4);

    // Antique states follow the 4-byte SHOPSTATE enum in CAntiqueRecord.
    for (std::size_t i = 4; i < 4 + 55 && (kRecordOffsetAntique + i) < sizeof(payload.recordRaw); ++i) {
        if (rec[kRecordOffsetAntique + i] != 0) ++s.antiquesCollected;
    }

    // Database item states follow the 4-byte DBSTATE enum in CDatabaseRecord.
    for (std::size_t i = 4; i < kRecordSizeDatabase; ++i) {
        if (rec[kRecordOffsetDatabase + i] != 0) ++s.databaseEntries;
    }

    std::memcpy(&s.attackEnhance, rec + kRecordOffsetSecret + kRecordSizeSecret - 8, sizeof(float));
    std::memcpy(&s.defenceEnhance, rec + kRecordOffsetSecret + kRecordSizeSecret - 4, sizeof(float));
    return s;
}

std::string ModernSaveData::ToJsonString(int indent) const {
    const auto& opt = payload.option;
    uint32_t ts = 0;
    std::memcpy(&ts, payload.recordRaw + kRecordOffsetTimestamp, sizeof(uint32_t));
    const SaveSummary summary = ComputeSummary();

    nlohmann::ordered_json gamepads = nlohmann::ordered_json::array();
    for (int i = 0; i < 6; ++i) {
        nlohmann::ordered_json btns = nlohmann::ordered_json::array();
        for (int b = 0; b < 7; ++b) btns.push_back(opt.gamepads[i].buttonAssign[b]);
        gamepads.push_back({
            {"button_assign", btns},
            {"vibration", opt.gamepads[i].vibration != 0}
        });
    }

    nlohmann::ordered_json keys = nlohmann::ordered_json::array();
    for (int k = 0; k < 13; ++k) keys.push_back(opt.keyboard.keyAssign[k]);

    nlohmann::ordered_json j;
    j["schema_version"] = schemaVersion;
    j["profile"] = profile;
    if (normalizedFromLegacyDifficulty.has_value()) {
        j["normalized_from_legacy_difficulty"] = *normalizedFromLegacyDifficulty;
    } else {
        j["normalized_from_legacy_difficulty"] = nullptr;
    }
    j["options"] = {
        {"play", {
            {"difficulty", opt.play.difficulty},
            {"autosave", opt.play.autosaveFlag != 0}
        }},
        {"sound", {
            {"mode", opt.sound.mode},
            {"se_volume", opt.sound.volumeSE},
            {"bgm_volume", opt.sound.volumeBGM},
            {"voice_volume", opt.sound.volumeVoice}
        }},
        {"display", {
            {"player_marker", opt.display.playerMarkerFlag != 0},
            {"font_effect", opt.display.fontEffectFlag != 0},
            {"help", opt.display.helpFlag != 0},
            {"videomode_no", opt.display.videomodeNo}
        }},
        {"gamepads", gamepads},
        {"keyboard", {{"key_assign", keys}}}
    };
    j["record"] = {
        {"timestamp_init", ts},
        {"raw_hex", BytesToHex(payload.recordRaw, sizeof(payload.recordRaw))},
        {"summary", {
            {"secrets_unlocked", summary.secretsUnlocked},
            {"antiques_collected", summary.antiquesCollected},
            {"database_entries", summary.databaseEntries},
            {"attack_enhance", summary.attackEnhance},
            {"defence_enhance", summary.defenceEnhance}
        }}
    };
    return j.dump(indent) + "\n";
}

bool ModernSaveData::FromJsonString(const std::string& jsonText, ModernSaveData& out, std::string& outError) {
    out = ModernSaveData{};
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(jsonText);
    } catch (const std::exception& e) {
        outError = std::string("Invalid save JSON: ") + e.what();
        return false;
    }

    if (!j.is_object() || j.value("schema_version", 0) != 1) {
        outError = "Unsupported or missing save schema_version (expected 1).";
        return false;
    }
    out.schemaVersion = 1;
    out.profile = j.value("profile", "vanilla");
    if (j.contains("normalized_from_legacy_difficulty") && j["normalized_from_legacy_difficulty"].is_number_integer()) {
        out.normalizedFromLegacyDifficulty = j["normalized_from_legacy_difficulty"].get<int>();
    }

    try {
        const auto& opt = j.at("options");
        const auto& play = opt.at("play");
        std::optional<int> clampedFrom;
        out.payload.option.play.difficulty = NormalizeDifficulty(play.at("difficulty").get<int>(), clampedFrom);
        if (clampedFrom.has_value()) {
            out.normalizedFromLegacyDifficulty = clampedFrom;
        }
        out.payload.option.play.autosaveFlag = play.at("autosave").get<bool>() ? 1 : 0;

        const auto& snd = opt.at("sound");
        out.payload.option.sound.mode = snd.at("mode").get<int32_t>();
        out.payload.option.sound.volumeSE = snd.at("se_volume").get<int32_t>();
        out.payload.option.sound.volumeBGM = snd.at("bgm_volume").get<int32_t>();
        out.payload.option.sound.volumeVoice = snd.at("voice_volume").get<int32_t>();

        const auto& disp = opt.at("display");
        out.payload.option.display.playerMarkerFlag = disp.at("player_marker").get<bool>() ? 1 : 0;
        out.payload.option.display.fontEffectFlag = disp.at("font_effect").get<bool>() ? 1 : 0;
        out.payload.option.display.helpFlag = disp.at("help").get<bool>() ? 1 : 0;
        out.payload.option.display.videomodeNo = disp.at("videomode_no").get<int32_t>();

        const auto& gps = opt.at("gamepads");
        for (std::size_t i = 0; i < 6 && i < gps.size(); ++i) {
            const auto& btns = gps[i].at("button_assign");
            for (std::size_t b = 0; b < 7 && b < btns.size(); ++b) {
                out.payload.option.gamepads[i].buttonAssign[b] = btns[b].get<uint32_t>();
            }
            out.payload.option.gamepads[i].vibration = gps[i].at("vibration").get<bool>() ? 1 : 0;
        }

        const auto& keys = opt.at("keyboard").at("key_assign");
        for (std::size_t k = 0; k < 13 && k < keys.size(); ++k) {
            out.payload.option.keyboard.keyAssign[k] = keys[k].get<int32_t>();
        }

        const std::string rawHex = j.at("record").at("raw_hex").get<std::string>();
        if (!HexToBytes(rawHex, out.payload.recordRaw, sizeof(out.payload.recordRaw))) {
            outError = "Invalid record.raw_hex length or hex characters.";
            return false;
        }
    } catch (const std::exception& e) {
        outError = std::string("Save JSON missing or malformed fields: ") + e.what();
        return false;
    }

    return true;
}

std::vector<uint8_t> ModernSaveData::ToLegacyBinary() const {
    LegacySaveHeader hdr;
    hdr.version = 3;
    hdr.size = sizeof(LegacySaveHeader) + sizeof(LegacySavePayload);
    hdr.checksum = ComputePayloadChecksum(payload);

    std::vector<uint8_t> out(sizeof(LegacySaveHeader) + sizeof(LegacySavePayload));
    std::memcpy(out.data(), &hdr, sizeof(hdr));
    std::memcpy(out.data() + sizeof(hdr), &payload, sizeof(payload));
    return out;
}

bool ModernSaveData::FromLegacyBinary(
    const std::vector<uint8_t>& bytes,
    const std::string& profile,
    ModernSaveData& out,
    std::string& outError) {
    out = ModernSaveData{};
    out.profile = profile;

    if (bytes.size() == sizeof(LegacySaveHeader) + sizeof(LegacySavePayload)) {
        LegacySaveHeader hdr{};
        std::memcpy(&hdr, bytes.data(), sizeof(hdr));
        if (hdr.version != 3) {
            outError = "Unsupported tmntsave.dat version: " + std::to_string(hdr.version) + " (expected 3).";
            return false;
        }
        if (hdr.size != bytes.size()) {
            outError = "tmntsave.dat header size mismatch: header=" + std::to_string(hdr.size) +
                       ", file=" + std::to_string(bytes.size());
            return false;
        }
        std::memcpy(&out.payload, bytes.data() + sizeof(hdr), sizeof(out.payload));
        const uint32_t calc = ComputePayloadChecksum(out.payload);
        if (hdr.checksum != calc) {
            outError = "tmntsave.dat checksum mismatch: header=" + std::to_string(hdr.checksum) +
                       ", computed=" + std::to_string(calc);
            return false;
        }
    } else if (bytes.size() == sizeof(LegacySavePayload)) {
        std::memcpy(&out.payload, bytes.data(), sizeof(out.payload));
    } else {
        outError = "Unexpected legacy save size: " + std::to_string(bytes.size()) +
                   " bytes (expected 1412 wrapped or 1400 raw).";
        return false;
    }

    // Enforce vanilla difficulty values (0/1/2).
    out.payload.option.play.difficulty =
        NormalizeDifficulty(out.payload.option.play.difficulty, out.normalizedFromLegacyDifficulty);
    return true;
}

bool ModernSaveData::LoadFromLegacyFile(
    const std::filesystem::path& path,
    const std::string& profile,
    ModernSaveData& out,
    std::string& outError) {
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        outError = "Failed to open legacy save file: " + path.string();
        return false;
    }
    const std::streamsize sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(static_cast<std::size_t>(sz > 0 ? sz : 0));
    if (sz > 0) ifs.read(reinterpret_cast<char*>(buf.data()), sz);
    return FromLegacyBinary(buf, profile, out, outError);
}

ModernSaveData ModernSaveData::CreateDefault(const std::string& profile) {
    ModernSaveData s;
    s.profile = profile;
    const float one = 1.0f;
    std::memcpy(s.payload.recordRaw + kRecordOffsetSecret + kRecordSizeSecret - 8, &one, sizeof(float));
    std::memcpy(s.payload.recordRaw + kRecordOffsetSecret + kRecordSizeSecret - 4, &one, sizeof(float));
    return s;
}

ModernSaveData ModernSaveData::CreateAllUnlockedSandbox() {
    ModernSaveData s = CreateDefault("sandbox");
    s.payload.option.play.difficulty = 1; // Normal (vanilla)
    // Mark secrets unlocked (bitmask) and database/antiques open for sandbox experimentation.
    std::memset(s.payload.recordRaw + kRecordOffsetSecret, 0xFF, 4);
    const uint32_t openState = 2;
    std::memcpy(s.payload.recordRaw + kRecordOffsetDatabase, &openState, sizeof(uint32_t));
    std::memset(s.payload.recordRaw + kRecordOffsetDatabase + 4, 2, kRecordSizeDatabase - 4);
    const uint32_t shopCompleted = 3;
    std::memcpy(s.payload.recordRaw + kRecordOffsetAntique, &shopCompleted, sizeof(uint32_t));
    std::memset(s.payload.recordRaw + kRecordOffsetAntique + 4, 2, 55);
    return s;
}

} // namespace opennexus
