#pragma once
#include <Arduino.h>
#include "../game/Leaderboard.h"

void showSplash();
void showMenu(byte selected);
void refreshMainMenu(byte selected, byte previous);
void showSongMenu(byte selected);
void refreshSongMenu(byte selected, byte previous);
void showSettings(byte volume, bool muted, byte selected);
void refreshSettingsVolume(byte volume, bool muted, byte selected, byte previous);
void showResults(bool completed, float accuracy, float rate, bool hardcoreFailed, uint8_t rank);
void drawRecordNotice(uint8_t rank, bool highlight);
void showLeaderboard(uint8_t song, bool hardcore, const RankTable& table, int8_t savedRank, bool saveError);
void refreshLeaderboard(uint8_t song, bool hardcore, const RankTable& table, int8_t savedRank, bool saveError);
void showNameEntry(const char* name, uint8_t index, uint8_t rank);
void refreshNameEntry(const char* name, uint8_t index);
void showNameEntrySaveError();

