#include "SettingsStore.h"
#include <Arduino.h>
#include <EEPROM.h>
#include <stddef.h>

namespace {
constexpr int BASE = 1760; // outside leaderboard region 1024..1743
constexpr uint8_t VALID = 0xA6;
constexpr uint8_t LEGACY_SCHEMA = 1;
constexpr uint8_t SCHEMA = 2;
constexpr uint8_t MUTED_BIT = 1;
constexpr uint8_t MENU_MUSIC_OFF_BIT = 2;
struct __attribute__((packed)) Slot {
    uint8_t marker;
    uint8_t schema;
    uint32_t sequence;
    uint8_t volume;
    uint8_t flags; // legacy schema 1: mute only; schema 2: mute + menu-music-off
    uint16_t checksum;
};
static_assert(sizeof(Slot) == 10, "Unexpected settings layout");

int addr(uint8_t bank) { return BASE + bank * sizeof(Slot); }
bool available() { return BASE + 2 * sizeof(Slot) <= EEPROM.length(); }

uint16_t checksum(const Slot& slot) {
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&slot);
    uint16_t crc = 0xFFFF;
    for (size_t i = 1; i < offsetof(Slot, checksum); ++i) {
        crc ^= static_cast<uint16_t>(bytes[i]) << 8;
        for (uint8_t b = 0; b < 8; ++b)
            crc = (crc & 0x8000) ? static_cast<uint16_t>((crc << 1) ^ 0x1021) : static_cast<uint16_t>(crc << 1);
    }
    return crc;
}
bool read(uint8_t bank, Slot& slot) {
    EEPROM.get(addr(bank), slot);
    return slot.marker == VALID && (slot.schema == SCHEMA || slot.schema == LEGACY_SCHEMA) &&
        slot.volume <= 30 && slot.flags <= (slot.schema == LEGACY_SCHEMA ? 1 : 3) &&
        slot.checksum == checksum(slot);
}
int8_t latest(Slot& slot) {
    Slot a, b;
    const bool va = read(0, a), vb = read(1, b);
    if (!va && !vb) { slot = {}; return -1; }
    if (va && (!vb || static_cast<int32_t>(a.sequence - b.sequence) >= 0)) {
        slot = a; return 0;
    }
    slot = b; return 1;
}
} // namespace

SavedSettings loadSettings() {
    if (!available()) return {20, false, true};
    Slot slot;
    if (latest(slot) < 0) return {20, false, true};
    return {slot.volume, (slot.flags & MUTED_BIT) != 0, (slot.flags & MENU_MUSIC_OFF_BIT) == 0};
}

bool saveSettings(const SavedSettings& settings) {
    if (!available() || settings.volume > 30) return false;
    Slot current;
    const int8_t active = latest(current);
    const uint8_t flags = (settings.muted ? MUTED_BIT : 0) |
                          (settings.menuMusic ? 0 : MENU_MUSIC_OFF_BIT);
    // No writes on untouched defaults or when settings did not change.
    if ((active < 0 && settings.volume == 20 && flags == 0) ||
        (active >= 0 && current.volume == settings.volume && current.flags == flags)) return true;
    Slot next = {};
    next.schema = SCHEMA;
    next.sequence = current.sequence + 1;
    next.volume = settings.volume;
    next.flags = flags;
    next.checksum = checksum(next);
    const uint8_t target = active == 0 ? 1 : 0;
    const int dest = addr(target);
    EEPROM.update(dest, 0);
    EEPROM.put(dest, next);
    EEPROM.update(dest, VALID);
    Slot check;
    return read(target, check) && check.sequence == next.sequence;
}
