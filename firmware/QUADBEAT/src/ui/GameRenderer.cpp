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
// Periodically resend a small slice of the intended image, even if the
// cached pixels agree. A dropped SPI write then cannot leave a permanent trail.
static constexpr int REPAIR_ROWS = 4;
static int repairCursor[4] = {};
static constexpr unsigned long HIT_FEEDBACK_MS = 120;
static HitFeedback pendingFeedback[4] = {};
static HitFeedback shownFeedback[4] = {};
static unsigned long feedbackAt[4] = {};

void queueHitFeedback(byte lane, HitFeedback feedback) {
    if (lane < 1 || lane > 4) return;
    --lane;
    pendingFeedback[lane] = feedback;
    feedbackAt[lane] = millis();
}

static void renderHitFeedback(byte lane) {
    if (millis() - feedbackAt[lane] >= HIT_FEEDBACK_MS)
        pendingFeedback[lane] = HitFeedback::None;
    const HitFeedback feedback = pendingFeedback[lane];
    if (feedback == shownFeedback[lane]) return;
    uint16_t color = BG;
    if (feedback == HitFeedback::Perfect) color = 0x07E0;
    else if (feedback == HitFeedback::Good) color = 0xFFE0;
    else if (feedback == HitFeedback::Miss) color = 0xF800;

    // An inset outline avoids overwriting the persistent lane-colored box
    // or white hit line. Only 92 pixels on a 46x14 hit box, twice per flash.
    const int x = lane * 60 + 10, y = HIT_Y + 3;
    const int w = NOTE_W - 6, h = NOTE_H - 6;
    tft.startWrite();
    tft.writeFastHLine(x, y, w, color);
    tft.writeFastHLine(x, y + h - 1, w, color);
    tft.writeFastVLine(x, y + 1, h - 2, color);
    tft.writeFastVLine(x + w - 1, y + 1, h - 2, color);
    tft.endWrite();
    shownFeedback[lane] = feedback;
    pollButtons(); // never draw from a button callback or nested transaction
}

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
    const int titleWidth = 12 * strlen(songTitle());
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
    memset(repairCursor, 0, sizeof(repairCursor));
    memset(pendingFeedback, 0, sizeof(pendingFeedback));
    memset(shownFeedback, 0, sizeof(shownFeedback));
    memset(feedbackAt, 0, sizeof(feedbackAt));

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
    const int repairBegin = repairCursor[lane];
    const int repairEnd = min(ROWS, repairBegin + REPAIR_ROWS);
    // One SPI transaction per dirty lane; poll input between bursts.
    bool writing = false;
    // Changed pixels plus one bounded repair slice (no full-screen redraw).
    while (row < ROWS) {

        if (target[row] == previous[lane][row] &&
            (row < repairBegin || row >= repairEnd)) {

            row++;
            continue;
        }

        bool color = target[row];
        int start = row;

        while (row < ROWS &&
               row - start < DRAW_CHUNK_ROWS &&
               target[row] == color &&
               (previous[lane][row] != color ||
                (row >= repairBegin && row < repairEnd))) {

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
    repairCursor[lane] = repairEnd == ROWS ? 0 : repairEnd;
    renderHitFeedback(lane);
}
