#pragma once
#include "Note.h"

constexpr byte CUSTOM_LEVEL_SLOTS = 2;
constexpr uint16_t CUSTOM_MAX_TAPS = 250; // plus fixed first note
constexpr byte CUSTOM_AUDIO_SOURCES = 255; // one-byte persisted source IDs 0..254
constexpr unsigned long CUSTOM_FIRST_MS = 3000;
constexpr uint16_t CUSTOM_TICK_MS = 20;

struct CustomLevelInfo {
    byte source;
    uint16_t count;
};

bool customLevelInfo(byte slot, CustomLevelInfo& info);
bool loadCustomLevel(byte slot);
bool deleteCustomLevel(byte slot);
bool saveCustomLevel(byte slot);
void beginCustomRecording(byte source, Note first);
bool appendCustomTap(unsigned long time, byte lane);
uint16_t customNoteCount();
byte customSource();
Note customFirstNote();
Note customNoteAt(uint16_t index);
bool customRecordingFull();

void setCustomRecordingEnd(unsigned long time);
unsigned long customPlaybackEnd(); // zero = wait for natural audio end
