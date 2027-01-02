#pragma once
#include <Arduino.h>
#include "../game/Leaderboard.h"

void showSplash();
void showMenu(byte selected);
void refreshMainMenu(byte selected, byte previous);
void showSongMenu(byte selected);
void refreshSongMenu(byte selected, byte previous);
void showSettings(byte volume, bool muted, bool menuMusic, byte selected);
void refreshSettingsVolume(byte volume, bool muted, bool menuMusic, byte selected, byte previous);
void showResults(bool completed, float accuracy, float rate, bool hardcoreFailed, uint8_t rank);
void drawRecordNotice(uint8_t rank, bool highlight);
void showLeaderboard(uint8_t song, bool hardcore, const RankTable& table, int8_t savedRank, bool saveError);
void refreshLeaderboard(uint8_t song, bool hardcore, const RankTable& table, int8_t savedRank, bool saveError);
void showNameEntry(const char* name, uint8_t index, uint8_t rank);
void refreshNameEntry(const char* name, uint8_t index);
void showNameEntrySaveError();


void showLevelList(byte selected, const byte* rows, byte count);
void showLevelSources(byte selected, const byte* sources, byte count);
void showLevelRecording(byte source, byte firstLane);
void refreshLevelRecording(unsigned long time, unsigned long first, uint16_t count);
void showLevelReview(uint16_t count, bool capped, bool saveError);
void showLevelDelete(byte slot);
void showLevelMessage(const __FlashStringHelper* message);

void showLevelPlay(byte selected);

void refreshLevelList(byte selected, byte previous, const byte* rows);
void refreshLevelSources(byte selected, byte previous, const byte* sources, byte count);
