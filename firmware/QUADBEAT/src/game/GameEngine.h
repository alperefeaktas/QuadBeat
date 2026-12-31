#pragma once
#include <Arduino.h>

void beginGame();
void updateGame();
void pollButtons();
void armMenuButtons();

// Read by the renderer and results screen.
extern int firstPending;
extern unsigned long score;
extern int combo;
extern int maxCombo;

// Menu navigation state shared with the menu module.
extern bool allowStart;
extern bool showingResults;
extern bool hardcoreMode;