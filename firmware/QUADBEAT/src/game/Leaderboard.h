#pragma once
#include <stdint.h>

constexpr uint8_t LEADERBOARD_SIZE = 3;
constexpr uint8_t NO_RANK = 255;
constexpr uint8_t NAME_LENGTH = 6;

struct RankEntry {
    uint32_t score;
    uint16_t accuracy100; // 0..10000, hundredths of a percent
    uint16_t maxCombo;
    char name[NAME_LENGTH + 1]; // up to six characters plus terminator
};
struct RankTable {
    RankEntry entries[LEADERBOARD_SIZE];
};

inline bool ranksHigher(const RankEntry& a, const RankEntry& b) {
    if (a.score != b.score) return a.score > b.score;
    if (a.accuracy100 != b.accuracy100) return a.accuracy100 > b.accuracy100;
    return a.maxCombo > b.maxCombo;
}
inline uint8_t rankPosition(const RankTable& table, const RankEntry& candidate) {
    if (!candidate.score || candidate.accuracy100 > 10000) return NO_RANK;
    for (uint8_t i = 0; i < LEADERBOARD_SIZE; ++i) {
        if (!table.entries[i].score || ranksHigher(candidate, table.entries[i])) return i;
    }
    return NO_RANK;
}
inline void insertAt(RankTable& table, const RankEntry& candidate, uint8_t rank) {
    if (rank >= LEADERBOARD_SIZE) return;
    for (uint8_t i = LEADERBOARD_SIZE - 1; i > rank; --i) table.entries[i] = table.entries[i - 1];
    table.entries[rank] = candidate;
}

bool readLeaderboard(uint8_t song, bool hardcore, RankTable& table);
bool saveLeaderboardEntry(uint8_t song, bool hardcore, const RankEntry& entry, uint8_t& rank);

