#pragma once
#include "Note.h"

const byte SONG_COUNT = 4;
extern byte selectedSong;
extern int noteCount;

void selectSong(byte index);
Note readNote(int index);
void clearJudgments();
bool isJudged(int index);
void markJudged(int index);
uint16_t songTrack();
const __FlashStringHelper* songTitle();
const __FlashStringHelper* songTitle(byte index);
uint16_t songClockScale();
unsigned long songClockAnchor();
