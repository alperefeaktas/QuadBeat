#pragma once
#include <Arduino.h>

void drawScreen();
void drawSongTitle();
void drawCountdown(byte seconds);
void updateHUD();
void renderLane(byte lane, long time);
// Queue only; actual SPI drawing runs in the renderer, outside input polling.
enum class HitFeedback : byte { None, Perfect, Good, Miss };
void queueHitFeedback(byte lane, HitFeedback feedback); // one-based lane
