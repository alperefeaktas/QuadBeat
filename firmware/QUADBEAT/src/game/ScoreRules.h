#pragma once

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
