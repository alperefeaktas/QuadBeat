#pragma once
#include <stdint.h>
struct SavedSettings {
    uint8_t volume;
    bool muted;
};
SavedSettings loadSettings();
bool saveSettings(const SavedSettings& settings);
