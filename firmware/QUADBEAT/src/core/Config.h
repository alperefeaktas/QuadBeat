#pragma once
#include <Arduino.h>

// Hardware settings
const byte buttonPins[4] = {3, 2, 18, 19};
const byte busyPin = 22;

const byte TFT_CS = 49;
const byte TFT_DC = 48;
const byte TFT_RST = 47;

// Gameplay settings
const int PERFECT_WINDOW = 50;
const int GOOD_WINDOW = 150;
const int DEBOUNCE = 10;

const unsigned long ANCHOR = 8895;
const unsigned long TRAVEL_TIME = 2200;
const unsigned long FRAME_INTERVAL = 33;

// Display settings
const int TOP_Y = 45;
const int HIT_Y = 280;
const int NOTE_H = 14;
const int NOTE_W = 46;
const int ROWS = HIT_Y - TOP_Y;

const uint16_t BG = 0x1082;
