#pragma once

#include <array>
#include <cstdint>

namespace opennexus {

// Exact binary layout matching src/Game/System/SaveLoad/SaveLoadTMNT2.hpp
// and CSaveLoadDataBase::HEADER for retail PC USA tmntsave.dat (1,412 bytes).
#pragma pack(push, 1)

struct LegacySaveHeader {
    int32_t version = 3;
    uint32_t size = 0x584; // sizeof(LegacySaveHeader) + sizeof(LegacySavePayload)
    uint32_t checksum = 0; // sum(payload bytes) & 0xFF
};

struct LegacyPlayOption {
    uint8_t autosaveFlag = 1;
    uint8_t pad[3]{0, 0, 0};
    int32_t difficulty = 1; // Vanilla: 0=Easy, 1=Normal, 2=Hard
};

struct LegacySoundOption {
    int32_t mode = 1;
    int32_t volumeSE = 10;
    int32_t volumeBGM = 10;
    int32_t volumeVoice = 10;
};

struct LegacyDisplayOption {
    uint8_t playerMarkerFlag = 1;
    uint8_t fontEffectFlag = 1;
    uint8_t helpFlag = 1;
    uint8_t pad = 0;
    int32_t videomodeNo = 0;
};

struct LegacyGamepadOption {
    uint32_t buttonAssign[7]{};
    uint8_t vibration = 1;
    uint8_t pad[3]{0, 0, 0};
};

struct LegacyKeyboardOption {
    int32_t keyAssign[13]{};
};

struct LegacyOptionRawData {
    LegacyPlayOption play{};
    LegacySoundOption sound{};
    LegacyDisplayOption display{};
    LegacyGamepadOption gamepads[6]{};
    LegacyKeyboardOption keyboard{};
};

struct LegacySavePayload {
    LegacyOptionRawData option{};
    uint8_t recordRaw[0x464]{};
};

#pragma pack(pop)

static_assert(sizeof(LegacySaveHeader) == 0x0C, "LegacySaveHeader must be 12 bytes");
static_assert(sizeof(LegacyPlayOption) == 0x08, "LegacyPlayOption must be 8 bytes");
static_assert(sizeof(LegacySoundOption) == 0x10, "LegacySoundOption must be 16 bytes");
static_assert(sizeof(LegacyDisplayOption) == 0x08, "LegacyDisplayOption must be 8 bytes");
static_assert(sizeof(LegacyGamepadOption) == 0x20, "LegacyGamepadOption must be 32 bytes");
static_assert(sizeof(LegacyKeyboardOption) == 0x34, "LegacyKeyboardOption must be 52 bytes");
static_assert(sizeof(LegacyOptionRawData) == 0x114, "LegacyOptionRawData must be 276 bytes");
static_assert(sizeof(LegacySavePayload) == 0x578, "LegacySavePayload must be 1400 bytes");

// Exact offsets inside recordRaw (0x464 bytes)
inline constexpr std::size_t kRecordOffsetTimestamp = 0x000;
inline constexpr std::size_t kRecordOffsetItem      = 0x004;
inline constexpr std::size_t kRecordSizeItem        = 0x018;
inline constexpr std::size_t kRecordOffsetAntique   = 0x01C;
inline constexpr std::size_t kRecordSizeAntique     = 0x11C;
inline constexpr std::size_t kRecordOffsetDatabase  = 0x138;
inline constexpr std::size_t kRecordSizeDatabase    = 0x02C;
inline constexpr std::size_t kRecordOffsetNexus     = 0x164;
inline constexpr std::size_t kRecordSizeNexus       = 0x164;
inline constexpr std::size_t kRecordOffsetArea      = 0x2C8;
inline constexpr std::size_t kRecordSizeArea        = 0x174;
inline constexpr std::size_t kRecordOffsetSecret    = 0x43C;
inline constexpr std::size_t kRecordSizeSecret      = 0x028;

} // namespace opennexus
