#pragma once
#include <stdint.h>

// Score multiplier uses the combo including the newly judged note.
inline unsigned char comboMultiplier(int combo) {
    const int multiplier = 1 + combo / 3;
    return multiplier > 10 ? 10 : (unsigned char)multiplier;
}

inline unsigned long hitPoints(bool perfectHit, int combo) {
    return (perfectHit ? 100UL : 50UL) * comboMultiplier(combo);
}

inline float hitAccuracy(int perfect, int good, int miss) {
    const int count = perfect + good + miss;
    return count ? (100.0f * perfect + 50.0f * good) / count : 0.0f;
}

inline float hitRate(int perfect, int good, int miss) {
    const int count = perfect + good + miss;
    return count ? 100.0f * (perfect + good) / count : 0.0f;
}


// The same rounded hundredths used by saved leaderboard entries.
inline uint16_t accuracyHundredths(float accuracy) {
    if (accuracy <= 0.0f) return 0;
    if (accuracy >= 100.0f) return 10000;
    return static_cast<uint16_t>(accuracy * 100.0f + 0.5f);
}
inline char accuracyGrade(uint16_t accuracy100) {
    if (accuracy100 >= 10000) return 'M';
    if (accuracy100 >= 9500) return 'S';
    if (accuracy100 >= 9000) return 'A';
    if (accuracy100 >= 7500) return 'B';
    if (accuracy100 >= 6000) return 'C';
    if (accuracy100 >= 3000) return 'D';
    return 'F';
}
