#include "Leaderboard.h"
#include <Arduino.h>
#include <EEPROM.h>
#include <stddef.h>
#include <string.h>

namespace {
// Schema 3 uses its own region; schemas 1 and 2 and settings remain intact.
constexpr int EEPROM_BASE = 3072;
constexpr int V2_BASE = 2048;
constexpr int LEGACY_BASE = 1024;
constexpr uint8_t VALID = 0xA5;
constexpr uint8_t SCHEMA = 3;
constexpr uint8_t STORED_SONGS = 4;

struct __attribute__((packed)) LegacyEntry {
    uint32_t score;
    uint16_t accuracy100;
    uint16_t maxCombo;
    char name[4];
};
struct __attribute__((packed)) LegacySlot {
    uint8_t marker;
    uint8_t schema;
    uint8_t key;
    uint32_t sequence;
    LegacyEntry entries[LEADERBOARD_SIZE];
    uint16_t checksum;
};
struct __attribute__((packed)) V2Entry {
    uint32_t score;
    uint16_t accuracy100;
    uint16_t maxCombo;
    char name[6];
};
struct __attribute__((packed)) V2Slot {
    uint8_t marker;
    uint8_t schema;
    uint8_t key;
    uint32_t sequence;
    V2Entry entries[LEADERBOARD_SIZE];
    uint16_t checksum;
};
struct __attribute__((packed)) Slot {
    uint8_t marker;
    uint8_t schema;
    uint8_t key;
    uint32_t sequence;
    RankTable table;
    uint16_t checksum;
};
static_assert(sizeof(LegacyEntry) == 12, "Unexpected legacy entry layout");
static_assert(sizeof(LegacySlot) == 45, "Unexpected legacy slot layout");
static_assert(sizeof(V2Entry) == 14, "Unexpected V2 entry layout");
static_assert(sizeof(V2Slot) == 51, "Unexpected V2 slot layout");
static_assert(sizeof(RankEntry) == 15, "Unexpected score entry layout");
static_assert(sizeof(Slot) == 54, "Unexpected EEPROM slot layout");
static_assert(V2_BASE + STORED_SONGS * 4 * sizeof(V2Slot) <= EEPROM_BASE, "V2 overlaps V3");
static_assert(EEPROM_BASE + STORED_SONGS * 4 * sizeof(Slot) <= 4096, "Leaderboard exceeds Mega EEPROM");

template <typename T>
uint16_t checksum(const T& slot) {
    const uint8_t* data = reinterpret_cast<const uint8_t*>(&slot);
    uint16_t crc = 0xFFFF;
    for (size_t i = 1; i < offsetof(T, checksum); ++i) {
        crc ^= static_cast<uint16_t>(data[i]) << 8;
        for (uint8_t b = 0; b < 8; ++b)
            crc = (crc & 0x8000) ? static_cast<uint16_t>((crc << 1) ^ 0x1021) : static_cast<uint16_t>(crc << 1);
    }
    return crc;
}

bool validNameChar(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

// Names may be 1..capacity characters, with a NUL and zero-filled remainder.
// This accepts existing three/five-character records when converting schemas.
bool validName(const char* name, uint8_t capacity) {
    uint8_t i = 0;
    while (i < capacity && name[i]) {
        if (!validNameChar(name[i])) return false;
        ++i;
    }
    if (!i || name[i] != 0) return false;
    for (++i; i <= capacity; ++i) if (name[i] != 0) return false;
    return true;
}
bool validStoredName(const char* name) {
    return validName(name, NAME_LENGTH);
}
bool validTable(const RankTable& table) {
    bool foundEmpty = false;
    for (uint8_t i = 0; i < LEADERBOARD_SIZE; ++i) {
        const RankEntry& entry = table.entries[i];
        if (!entry.score) { foundEmpty = true; continue; }
        if (foundEmpty || entry.accuracy100 > 10000 || !validStoredName(entry.name)) return false;
        if (i && ranksHigher(entry, table.entries[i - 1])) return false;
    }
    return true;
}
bool boardKey(uint8_t song, bool hardcore, uint8_t& key) {
    if (song >= STORED_SONGS) return false;
    if (EEPROM_BASE + STORED_SONGS * 4 * sizeof(Slot) > EEPROM.length()) return false;
    key = song * 2 + (hardcore ? 1 : 0);
    return true;
}
int address(uint8_t key, uint8_t bank) {
    return EEPROM_BASE + (key * 2 + bank) * sizeof(Slot);
}
bool readSlot(uint8_t key, uint8_t bank, Slot& slot) {
    EEPROM.get(address(key, bank), slot);
    if (slot.marker != VALID || slot.schema != SCHEMA || slot.key != key || slot.checksum != checksum(slot)) return false;
    RankTable table;
    memcpy(&table, &slot.table, sizeof(table));
    return validTable(table);
}
int8_t currentSlot(uint8_t key, Slot& current) {
    Slot a, b;
    const bool va = readSlot(key, 0, a);
    const bool vb = readSlot(key, 1, b);
    if (!va && !vb) { memset(&current, 0, sizeof(current)); return -1; }
    if (va && (!vb || static_cast<int32_t>(a.sequence - b.sequence) >= 0)) {
        current = a;
        return 0;
    }
    current = b;
    return 1;
}

// Read old banks without touching their bytes. Keep old initials unchanged.
bool readLegacyBank(uint8_t key, uint8_t bank, RankTable& table, uint32_t& sequence) {
    LegacySlot slot;
    EEPROM.get(LEGACY_BASE + (key * 2 + bank) * sizeof(LegacySlot), slot);
    if (slot.marker != VALID || slot.schema != 1 || slot.key != key || slot.checksum != checksum(slot)) return false;
    memset(&table, 0, sizeof(table));
    for (uint8_t i = 0; i < LEADERBOARD_SIZE; ++i) {
        LegacyEntry old;
        memcpy(&old, &slot.entries[i], sizeof(old));
        RankEntry& entry = table.entries[i];
        if (!old.score) continue;
        if (!validName(old.name, 3)) return false;
        entry.score = old.score;
        entry.accuracy100 = old.accuracy100;
        entry.maxCombo = old.maxCombo;
        memcpy(entry.name, old.name, sizeof(old.name));
    }
    sequence = slot.sequence;
    return validTable(table);
}
bool readLegacy(uint8_t key, RankTable& table) {
    RankTable a, b;
    uint32_t sa = 0, sb = 0;
    const bool va = readLegacyBank(key, 0, a, sa);
    const bool vb = readLegacyBank(key, 1, b, sb);
    if (!va && !vb) { memset(&table, 0, sizeof(table)); return false; }
    table = va && (!vb || static_cast<int32_t>(sa - sb) >= 0) ? a : b;
    return true;
}
bool readV2Bank(uint8_t key, uint8_t bank, RankTable& table, uint32_t& sequence) {
    V2Slot slot;
    EEPROM.get(V2_BASE + (key * 2 + bank) * sizeof(V2Slot), slot);
    if (slot.marker != VALID || slot.schema != 2 || slot.key != key || slot.checksum != checksum(slot)) return false;
    memset(&table, 0, sizeof(table));
    for (uint8_t i = 0; i < LEADERBOARD_SIZE; ++i) {
        V2Entry old;
        memcpy(&old, &slot.entries[i], sizeof(old));
        if (!old.score) continue;
        if (!validName(old.name, 5)) return false;
        RankEntry& entry = table.entries[i];
        entry.score = old.score;
        entry.accuracy100 = old.accuracy100;
        entry.maxCombo = old.maxCombo;
        memcpy(entry.name, old.name, sizeof(old.name));
    }
    sequence = slot.sequence;
    return validTable(table);
}
bool readV2(uint8_t key, RankTable& table) {
    RankTable a, b;
    uint32_t sa = 0, sb = 0;
    const bool va = readV2Bank(key, 0, a, sa);
    const bool vb = readV2Bank(key, 1, b, sb);
    if (!va && !vb) return false;
    table = va && (!vb || static_cast<int32_t>(sa - sb) >= 0) ? a : b;
    return true;
}
bool readOlder(uint8_t key, RankTable& table) {
    if (readV2(key, table)) return true;
    return readLegacy(key, table);
}
} // namespace

bool readLeaderboard(uint8_t song, bool hardcore, RankTable& table) {
    memset(&table, 0, sizeof(table));
    uint8_t key;
    if (!boardKey(song, hardcore, key)) return false;
    Slot current;
    if (currentSlot(key, current) < 0) return readOlder(key, table);
    memcpy(&table, &current.table, sizeof(table));
    return true;
}

bool saveLeaderboardEntry(uint8_t song, bool hardcore, const RankEntry& entry, uint8_t& rank) {
    rank = NO_RANK;
    uint8_t key;
    if (!boardKey(song, hardcore, key) || !entry.score || !validName(entry.name, NAME_LENGTH)) return false;
    Slot current;
    const int8_t active = currentSlot(key, current);
    RankTable table;
    if (active < 0) readOlder(key, table);
    else memcpy(&table, &current.table, sizeof(table));
    const uint8_t pos = rankPosition(table, entry);
    if (pos == NO_RANK) return false;
    insertAt(table, entry, pos);
    Slot next = {};
    next.schema = SCHEMA;
    next.key = key;
    next.sequence = current.sequence + 1;
    memcpy(&next.table, &table, sizeof(table));
    next.checksum = checksum(next);
    const uint8_t target = active == 0 ? 1 : 0;
    const int dest = address(key, target);
    // Commit marker last; previous bank or legacy records survive interrupted writes.
    EEPROM.update(dest, 0);
    EEPROM.put(dest, next);
    EEPROM.update(dest, VALID);
    Slot verified;
    if (!readSlot(key, target, verified) || verified.sequence != next.sequence) return false;
    rank = pos;
    return true;
}

