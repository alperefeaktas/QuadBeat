#include "GameRenderer.h"
#include "../core/Config.h"
#include "../core/Hardware.h"
#include "../charts/Chart.h"
#include "../game/GameEngine.h"

const uint16_t colors[4] = {
    ILI9341_GREEN,
    ILI9341_RED,
    ILI9341_YELLOW,
    ILI9341_BLUE
};

bool previous[4][ROWS] = {};

unsigned long shownScore = 0;
int shownCombo = 0;
int shownMaxCombo = 0;

// HUD: three independent 80-pixel columns
void header() {
    tft.fillRect(0, 21, 240, 13, BG);
    shownScore = (unsigned long)-1;
    shownCombo = -1;
    shownMaxCombo = -1;
}

void drawHUDColumn(int x, uint16_t color, const char *text) {
    tft.setTextSize(1);
    tft.setTextColor(color, BG);
    tft.setCursor(x, 23);

    // Keep input polling responsive while updating the text.
    for (byte i = 0; text[i] && i < 12; i++) {
        tft.write(text[i]);
        pollButtons();
    }
}

void updateHUD() {
    char buf[20];

    if (shownScore != score) {
        unsigned long snapshot = score;
        snprintf(buf, sizeof(buf), "SCORE:%-6lu", snapshot);
        drawHUDColumn(4, ILI9341_WHITE, buf);
        shownScore = snapshot;
    }

    if (shownCombo != combo) {
        int snapshot = combo;
        snprintf(buf, sizeof(buf), "COMBO:%-6d", snapshot);
        drawHUDColumn(84, ILI9341_GREEN, buf);
        shownCombo = snapshot;
    }

    if (shownMaxCombo != maxCombo) {
        int snapshot = maxCombo;
        snprintf(buf, sizeof(buf), "MAX:%-8d", snapshot);
        drawHUDColumn(164, ILI9341_YELLOW, buf);
        shownMaxCombo = snapshot;
    }
}


// Static game interface
void drawScreen() {

    tft.fillScreen(BG);

    tft.setTextSize(2);
    tft.setTextColor(ILI9341_WHITE);

    tft.setCursor(65, 5);
    tft.print(F("QUADBEAT"));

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
void renderLane(byte lane, unsigned long time) {

    bool target[ROWS] = {};

    for (int i = firstPending; i < noteCount; i++) {

        long remaining =
            (long)chart[i].timestamp - (long)time;

        if (remaining > (long)TRAVEL_TIME) break;

        if (judged[i] ||
            chart[i].lane != lane + 1) {

            continue;
        }

        if (remaining < -GOOD_WINDOW) continue;

        if (remaining < 0) remaining = 0;

        int distance = HIT_Y - NOTE_H - TOP_Y;

        int pos =
            ((TRAVEL_TIME - remaining) * distance)
            / TRAVEL_TIME;

        for (int j = pos;
             j < pos + NOTE_H && j < ROWS;
             j++) {

            target[j] = true;
        }
    }

    int x = lane * 60 + 7;
    int row = 0;

    // Update only changed pixels
    while (row < ROWS) {

        if (target[row] == previous[lane][row]) {

            row++;
            continue;
        }

        bool color = target[row];
        int start = row;

        while (row < ROWS &&
               row - start < 4 &&
               target[row] == color &&
               previous[lane][row] != color) {

            previous[lane][row] = color;
            row++;
        }

        tft.fillRect(
            x,
            TOP_Y + start,
            NOTE_W,
            row - start,
            color ? colors[lane] : BG
        );

        pollButtons();
    }
}
