#include "GameRenderer.h"
#include "../core/Config.h"
#include "../core/Hardware.h"
#include "../charts/Chart.h"
#include "../game/GameEngine.h"
#include "../game/ScoreRules.h"

const uint16_t colors[4] = {
    ILI9341_GREEN,
    ILI9341_RED,
    ILI9341_BLUE,
    ILI9341_YELLOW
};

bool previous[4][ROWS] = {};

unsigned long shownScore = 0;
int shownCombo = 0;
int shownMaxCombo = 0;
byte shownMultiplier = 0;
char hudCache[4][13] = {};

// Four non-overlapping fields; six pixels per character.
void header() {
    tft.fillRect(0, 21, 240, 13, BG);
    shownScore = (unsigned long)-1;
    shownCombo = -1;
    shownMaxCombo = -1;
    shownMultiplier = 0;
    memset(hudCache, 0, sizeof(hudCache));
}

void drawHUDColumn(byte column, int x, byte width, uint16_t color,
                   const char *text, bool force = false) {
    tft.setTextSize(1);
    tft.setTextColor(color, BG);
    const size_t length = strlen(text);
    for (byte i = 0; i < width; i++) {
        char ch = i < length ? text[i] : ' ';
        if (!force && hudCache[column][i] == ch) continue;
        tft.setCursor(x + 6 * i, 23);
        tft.write(ch);
        hudCache[column][i] = ch;
        pollButtons();
    }
}

static uint16_t multiplierColor(byte multiplier) {
    if (multiplier == 10) return 0xFEA0; // Gold
    if (multiplier >= 7) return ILI9341_ORANGE;
    if (multiplier >= 4) return ILI9341_CYAN;
    if (multiplier >= 2) return ILI9341_GREEN;
    return ILI9341_WHITE;
}

void updateHUD() {
    char buf[20];
    // Snapshot combo and multiplier together, even if input arrives during drawing.
    const int comboSnapshot = combo;
    const byte multiplier = comboMultiplier(comboSnapshot);
    if (shownScore != score) {
        unsigned long snapshot = score;
        snprintf(buf, sizeof(buf), "SCORE:%lu", snapshot);
        drawHUDColumn(0, 4, 13, ILI9341_WHITE, buf);
        shownScore = snapshot;
    }
    if (shownCombo != comboSnapshot) {
        snprintf(buf, sizeof(buf), "COMBO:%d", comboSnapshot);
        drawHUDColumn(1, 84, 10, ILI9341_GREEN, buf);
        shownCombo = comboSnapshot;
    }
    if (shownMaxCombo != maxCombo) {
        int snapshot = maxCombo;
        snprintf(buf, sizeof(buf), "MAX:%d", snapshot);
        drawHUDColumn(2, 146, 8, ILI9341_YELLOW, buf);
        shownMaxCombo = snapshot;
    }
    if (shownMultiplier != multiplier) {
        snprintf(buf, sizeof(buf), "x%u", (unsigned int)multiplier);
        drawHUDColumn(3, 202, 5, multiplierColor(multiplier), buf, true);
        shownMultiplier = multiplier;
    }
}

void drawSongTitle() {
    tft.fillRect(0, 0, 240, 20, BG);
    tft.setTextSize(2);
    tft.setTextColor(ILI9341_WHITE);
    const int titleWidth = 12 * strlen_P((PGM_P)songTitle());
    tft.setCursor(max(0, (240 - titleWidth) / 2), 5);
    tft.print(songTitle());
}

void drawCountdown(byte seconds) {
    tft.fillRect(0, 0, 240, 20, BG);
    tft.setTextSize(2);
    tft.setTextColor(ILI9341_YELLOW);
    tft.setCursor(48, 5);
    tft.print(F("GET READY "));
    tft.print(seconds);
}
// Static game interface
void drawScreen() {

    tft.fillScreen(BG);

    drawSongTitle();

    for (byte lane = 0; lane < 4; lane++) {

        int x = lane * 60;

        tft.drawRect(
            x, 35, 60, 265,
            ILI9341_DARKGREY
        );

        tft.drawRect(
            x + 7, HIT_Y,
            NOTE_W, NOTE_H,
            colors[lane]
        );

        tft.setTextColor(colors[lane]);
        tft.setCursor(x + 24, 303);
        tft.print(lane + 1);
    }

    tft.drawFastHLine(
        0, HIT_Y, 240,
        ILI9341_WHITE
    );

    memset(previous, 0, sizeof(previous));

    header();
    updateHUD();
}


// Render moving notes
void renderLane(byte lane, long time) {

    bool target[ROWS] = {};

    for (int i = firstPending; i < noteCount; i++) {

        Note note = readNote(i);
        long remaining = (long)note.timestamp - time;

        if (remaining > (long)TRAVEL_TIME) break;

        if (isJudged(i) ||
            note.lane != lane + 1) {

            continue;
        }

        if (remaining < -GOOD_WINDOW) continue;

        if (remaining < 0) remaining = 0;

        int distance = HIT_Y - NOTE_H - TOP_Y;

        int pos =
            ((TRAVEL_TIME - remaining) * distance)
            / TRAVEL_TIME;

        int height = min(NOTE_H, ROWS - pos);
        if (height > 0) memset(target + pos, 1, height * sizeof(target[0]));
    }

    int x = lane * 60 + 7;
    int row = 0;

    // One SPI transaction per dirty lane; poll input between bursts.
    bool writing = false;
    // Update only changed pixels
    while (row < ROWS) {

        if (target[row] == previous[lane][row]) {

            row++;
            continue;
        }

        bool color = target[row];
        int start = row;

        while (row < ROWS &&
               row - start < DRAW_CHUNK_ROWS &&
               target[row] == color &&
               previous[lane][row] != color) {

            previous[lane][row] = color;
            row++;
        }

        if (!writing) { tft.startWrite(); writing = true; }
        tft.writeFillRect(
            x,
            TOP_Y + start,
            NOTE_W,
            row - start,
            color ? colors[lane] : BG
        );

        pollButtons();
    }
    if (writing) tft.endWrite();
}
