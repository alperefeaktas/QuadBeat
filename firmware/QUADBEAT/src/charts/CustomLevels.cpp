#include "CustomLevels.h"
#include <EEPROM.h>
#include <stddef.h>

namespace {
constexpr uint8_t VALID = 0xB7;
constexpr uint8_t LEGACY_SCHEMA = 1;
constexpr uint8_t SCHEMA = 2;
constexpr int SLOT_BYTES = 512;
constexpr int BASE = 0; // 0..1023 only; legacy leaderboard starts at 1024
struct __attribute__((packed)) Level {
    uint8_t marker, schema, source, firstLane;
    uint16_t taps;
    uint32_t firstTime; // schema 2: low 16 bits first ms, high 16 bits cutoff ticks (0 = full audio)
    uint16_t crc;
    uint16_t events[CUSTOM_MAX_TAPS];
};
static_assert(sizeof(Level) == SLOT_BYTES, "Unexpected custom level EEPROM layout");
static_assert(BASE + CUSTOM_LEVEL_SLOTS * SLOT_BYTES <= 1024, "Custom levels overlap leaderboard");
Level draft = {};

int address(byte slot) { return BASE + slot * SLOT_BYTES; }
bool available(byte slot) {
    return slot < CUSTOM_LEVEL_SLOTS && address(slot) + SLOT_BYTES <= EEPROM.length();
}
uint16_t addCrc(uint16_t crc, uint8_t value) {
    crc ^= uint16_t(value) << 8;
    for (byte b = 0; b < 8; ++b)
        crc = (crc & 0x8000) ? uint16_t((crc << 1) ^ 0x1021) : uint16_t(crc << 1);
    return crc;
}
uint16_t checksum(const Level& level) {
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&level);
    uint16_t crc = 0xFFFF;
    for (size_t i = 1; i < offsetof(Level, crc); ++i) crc = addCrc(crc, bytes[i]);
    for (size_t i = offsetof(Level, events); i < offsetof(Level, events) + level.taps * 2; ++i)
        crc = addCrc(crc, bytes[i]);
    return crc;
}
unsigned long firstTimestamp(const Level& v) { return v.firstTime & 0xFFFFUL; }
uint16_t cutoffTicks(const Level& v) { return uint16_t(v.firstTime >> 16); }
bool valid(const Level& v) {
    if (v.marker != VALID || (v.schema != SCHEMA && v.schema != LEGACY_SCHEMA) ||
        v.source >= CUSTOM_AUDIO_SOURCES || v.firstLane < 1 || v.firstLane > 4 ||
        firstTimestamp(v) > 60000UL || v.taps > CUSTOM_MAX_TAPS || !v.taps) return false;
    if (v.schema == LEGACY_SCHEMA && cutoffTicks(v)) return false;
    if (cutoffTicks(v) > 16383U) return false;
    for (uint16_t i = 0; i < v.taps; ++i)
        if (v.events[i] < 4 || (i && v.events[i] <= v.events[i-1])) return false;
    if (cutoffTicks(v) && cutoffTicks(v) < (v.events[v.taps - 1] >> 2)) return false;
    return v.crc == checksum(v);
}
bool readLevel(byte slot, Level& v) {
    if (!available(slot)) return false;
    EEPROM.get(address(slot), v);
    return valid(v);
}
} // namespace

bool customLevelInfo(byte slot, CustomLevelInfo& info) {
    Level v;
    if (!readLevel(slot, v)) return false;
    info = {v.source, uint16_t(v.taps + 1)};
    return true;
}
bool loadCustomLevel(byte slot) { return readLevel(slot, draft); }
bool deleteCustomLevel(byte slot) {
    if (!available(slot)) return false;
    EEPROM.update(address(slot), 0);
    return EEPROM.read(address(slot)) != VALID;
}
void beginCustomRecording(byte source, Note first) {
    memset(&draft, 0, sizeof(draft));
    draft.schema = SCHEMA;
    draft.source = source;
    draft.firstLane = first.lane;
    draft.firstTime = first.timestamp;
}
bool appendCustomTap(unsigned long time, byte lane) {
    const unsigned long first = firstTimestamp(draft);
    if (lane < 1 || lane > 4 || draft.taps >= CUSTOM_MAX_TAPS || time <= first || cutoffTicks(draft)) return false;
    const unsigned long elapsed = time - first;
    if (elapsed > 16383UL * CUSTOM_TICK_MS) return false;
    const unsigned long ticks = (elapsed + CUSTOM_TICK_MS / 2) / CUSTOM_TICK_MS;
    if (!ticks || ticks > 16383UL) return false;
    const uint16_t packed = uint16_t((ticks << 2) | (lane - 1));
    uint16_t at = draft.taps;
    while (at && draft.events[at - 1] > packed) --at;
    if (at && draft.events[at - 1] == packed) return false;
    for (uint16_t i = draft.taps; i > at; --i) draft.events[i] = draft.events[i - 1];
    draft.events[at] = packed;
    ++draft.taps;
    return true;
}
void setCustomRecordingEnd(unsigned long time) {
    // New, manually stopped recordings retain the cutoff without reducing note
    // capacity or changing the 512-byte slot format. Preserve the exact first ms.
    if (!draft.taps || draft.schema != SCHEMA) return;
    const unsigned long first = firstTimestamp(draft);
    const unsigned long elapsed = time > first ? time - first : 0;
    unsigned long ticks = (elapsed + CUSTOM_TICK_MS - 1) / CUSTOM_TICK_MS;
    const uint16_t last = draft.events[draft.taps - 1] >> 2;
    if (ticks < last) ticks = last;
    if (ticks > 16383UL) ticks = 16383UL;
    draft.firstTime = first | (ticks << 16);
}
unsigned long customPlaybackEnd() {
    if (!draft.taps) return 0;
    // Older saved charts do not distinguish a manual stop from natural audio
    // completion. End after the final note, with a short audible grace period.
    if (draft.schema == LEGACY_SCHEMA) return customNoteAt(draft.taps).timestamp + 200UL;
    const uint16_t ticks = cutoffTicks(draft);
    return ticks ? firstTimestamp(draft) + (unsigned long)ticks * CUSTOM_TICK_MS : 0;
}
bool saveCustomLevel(byte slot) {
    if (!available(slot) || !draft.taps) return false;
    // Never overwrite an existing valid level.
    Level old;
    if (readLevel(slot, old)) return false;
    draft.marker = VALID;
    draft.crc = checksum(draft);
    if (!valid(draft)) return false;
    const int dest = address(slot);
    EEPROM.update(dest, 0);
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&draft);
    for (size_t i = 1; i < offsetof(Level, events) + draft.taps * 2; ++i)
        EEPROM.update(dest + i, bytes[i]);
    EEPROM.update(dest, VALID);
    return readLevel(slot, old) && old.crc == draft.crc;
}
uint16_t customNoteCount() { return uint16_t(draft.taps + 1); }
byte customSource() { return draft.source; }
Note customFirstNote() { return {firstTimestamp(draft), draft.firstLane}; }
Note customNoteAt(uint16_t index) {
    if (!index) return customFirstNote();
    if (index > draft.taps) return {0, 0};
    uint16_t packed = draft.events[index - 1];
    return {firstTimestamp(draft) + (unsigned long)(packed >> 2) * CUSTOM_TICK_MS, byte((packed & 3) + 1)};
}
bool customRecordingFull() { return draft.taps >= CUSTOM_MAX_TAPS; }
