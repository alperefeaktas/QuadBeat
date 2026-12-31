#pragma once
#include <Arduino.h>

void drawScreen();
void drawSongTitle();
void drawCountdown(byte seconds);
void updateHUD();
void renderLane(byte lane, long time);