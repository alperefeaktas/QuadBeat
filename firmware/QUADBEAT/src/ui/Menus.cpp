#include "Menus.h"
#include "CoverArt.h"
#include "../core/Hardware.h"
#include "../game/GameEngine.h"
#include "../charts/Chart.h"

void drawCoverRows(byte rows) {
    uint16_t line[240];
    uint16_t offset = 0;
    tft.startWrite();
    tft.setAddrWindow(0, 0, 240, 2 * rows);
    for (byte y = 0; y < rows; y++) {
        int x = 0;
        while (x < 240) {
            byte length = pgm_read_byte(coverRuns + offset++);
            byte index = pgm_read_byte(coverRuns + offset++);
            uint16_t color = pgm_read_word(coverPalette + index);
            while (length--) {
                line[x++] = color;
                line[x++] = color;
            }
        }
        tft.writePixels(line, 240);
        tft.writePixels(line, 240);
    }
    tft.endWrite();
}

static uint16_t night() { return pgm_read_word(coverPalette); }
static uint16_t mint() { return pgm_read_word(coverPalette + 19); }
static uint16_t cyan() { return pgm_read_word(coverPalette + 14); }

static void centered(const __FlashStringHelper* value, int y, byte size, uint16_t color) {
    int16_t bx, by; uint16_t w, h;
    tft.setTextSize(size); tft.setTextColor(color);
    tft.getTextBounds(value, 0, y, &bx, &by, &w, &h);
    tft.setCursor((240 - (int)w) / 2, y); tft.print(value);
}

static void page(const __FlashStringHelper* title) {
    allowStart = false; showingResults = false;
    drawCoverRows(52);
    tft.fillRect(0, 104, 240, 216, night());
    tft.setTextWrap(false);
    centered(title, 112, 2, cyan());
    tft.drawFastHLine(12, 136, 216, cyan());
}

static void footer(int x, int y, const __FlashStringHelper* caption, uint16_t color) {
    tft.setTextSize(1); tft.setTextColor(color);
    tft.setCursor(x, y); tft.print(caption);
}

static void backFooter() { footer(84, 306, F("ACTION: BACK"), ILI9341_WHITE); }
static void verticalFooter() {
    footer(12, 280, F("RED: PREV"), ILI9341_RED);
    footer(132, 280, F("BLUE: NEXT"), 0x7DFF);
}

void showSplash() {
    allowStart = false; showingResults = false;
    drawCoverRows(100);
    tft.fillRect(0, 200, 240, 120, night());
    tft.setTextWrap(false);
    centered(F("An Arduino Mega 2560-Powered"), 215, 1, ILI9341_WHITE);
    centered(F("Rhythm Game"), 230, 1, ILI9341_WHITE);
    centered(F("PRESS ANY BUTTON"), 271, 2, mint());
    centered(F("TO CONTINUE"), 294, 1, ILI9341_WHITE);
    armMenuButtons();
}

static void rowFrame(int y, int h, bool selected) {
    tft.fillRect(12, y, 216, h, night());
    tft.drawRect(12, y, 216, h, selected ? mint() : ILI9341_DARKGREY);
}

static void mainRow(byte i, byte selected) {
    const int y = 144 + 31 * i;
    rowFrame(y, 28, i == selected);
    tft.setTextSize(2); tft.setTextColor(i == selected ? mint() : ILI9341_WHITE);
    tft.setCursor(23, y + 6);
    if (i == 0) tft.print(F("PLAY"));
    else if (i == 1) tft.print(F("LEADERBOARD"));
    else if (i == 2) tft.print(F("SETTINGS"));
    else tft.print(F("QUIT"));
}

void refreshMainMenu(byte selected, byte previous) {
    mainRow(previous, selected);
    if (selected != previous) mainRow(selected, selected);
}

void showMenu(byte selected) {
    page(F("MAIN MENU"));
    for (byte i = 0; i < 4; i++) mainRow(i, selected);
    verticalFooter();
    footer(78, 295, F("GREEN: SELECT"), ILI9341_GREEN);
    armMenuButtons();
}

static void songRow(byte i, byte selected) {
    const int y = 146 + i * 42;
    rowFrame(y, 38, i == selected);
    tft.setTextColor(i == selected ? mint() : ILI9341_WHITE);
    if (i == 0) {
        centered(F("SONG"), y + 4, 1, cyan());
        centered(songTitle(), y + 18, 2, i == selected ? mint() : ILI9341_WHITE);
    } else if (i == 1) {
        centered(F("MODE"), y + 4, 1, cyan());
        centered(hardcoreMode ? F("HARDCORE") : F("NORMAL"), y + 18, 2,
                 hardcoreMode ? ILI9341_RED : mint());
    } else centered(F("START GAME"), y + 11, 2, i == selected ? mint() : ILI9341_WHITE);
}

static void songFooter(byte selected) {
    tft.fillRect(0, 292, 240, 11, night());
    if (selected == 2) footer(12, 293, F("GREEN: START"), ILI9341_GREEN);
    else if (selected == 1) {
        footer(12, 293, F("GREEN: TOGGLE"), ILI9341_GREEN);
        footer(132, 293, F("YELLOW: TOGGLE"), ILI9341_YELLOW);
    } else {
        footer(12, 293, F("GREEN: LEFT"), ILI9341_GREEN);
        footer(132, 293, F("YELLOW: RIGHT"), ILI9341_YELLOW);
    }
}
void refreshSongMenu(byte selected, byte previous) {
    songRow(previous, selected);
    if (selected != previous) { songRow(selected, selected); songFooter(selected); }
}

void showSongMenu(byte selected) {
    page(F("PLAY"));
    for (byte i = 0; i < 3; i++) songRow(i, selected);
    verticalFooter();
    songFooter(selected);
    backFooter();
    armMenuButtons();
}

static void settingsRow(byte i, byte selected, byte volume, bool muted) {
    const int y = 146 + i * 42;
    rowFrame(y, 38, i == selected);
    tft.setTextSize(2); tft.setTextColor(i == selected ? mint() : ILI9341_WHITE);
    tft.setCursor(23, y + 11);
    if (i == 0) {
        tft.print(F("VOLUME"));
        tft.setCursor(150, y + 11); tft.print(volume); tft.print(F("/30"));
    } else if (i == 1) {
        tft.print(F("SOUND"));
        tft.setTextColor(muted ? ILI9341_RED : mint());
        tft.setCursor(165, y + 11); tft.print(muted ? F("OFF") : F("ON"));
    } else tft.print(F("CREDITS"));
}

static void settingsFooter(byte selected) {
    tft.fillRect(0, 292, 240, 11, night());
    if (selected == 0) {
        footer(12, 293, F("GREEN: -"), ILI9341_GREEN);
        footer(132, 293, F("YELLOW: +"), ILI9341_YELLOW);
    } else if (selected == 1) {
        footer(12, 293, F("GREEN: TOGGLE"), ILI9341_GREEN);
        footer(132, 293, F("YELLOW: TOGGLE"), ILI9341_YELLOW);
    } else footer(12, 293, F("GREEN: SELECT"), ILI9341_GREEN);
}

void refreshSettingsVolume(byte volume, bool muted, byte selected, byte previous) {
    settingsRow(previous, selected, volume, muted);
    if (selected != previous) { settingsRow(selected, selected, volume, muted); settingsFooter(selected); }
}

void showSettings(byte volume, bool muted, byte selected) {
    page(F("SETTINGS"));
    for (byte i = 0; i < 3; i++) settingsRow(i, selected, volume, muted);
    verticalFooter();
    settingsFooter(selected);
    backFooter();
    armMenuButtons();
}

void drawRecordNotice(uint8_t rank, bool highlight) {
    const uint16_t night = pgm_read_word(coverPalette);
    const uint16_t gold = pgm_read_word(coverPalette + 10);
    const uint16_t mint = pgm_read_word(coverPalette + 19);
    tft.fillRect(12, 242, 216, 23, night);
    if (rank == 0 && highlight) tft.drawRect(12, 242, 216, 23, gold);
    tft.setTextSize(2);
    tft.setTextColor(highlight ? gold : mint);
    tft.setCursor(18, 246);
    tft.print(rank == 0 ? F("NEW RECORD!") : F("TOP 3 SCORE!"));
}

void showResults(bool completed, float accuracy, float rate, bool hardcoreFailed, uint8_t rank) {
    showingResults = true;
    const uint16_t night = pgm_read_word(coverPalette);
    const uint16_t mint = pgm_read_word(coverPalette + 19);
    const uint16_t cyan = pgm_read_word(coverPalette + 14);
    const uint16_t gold = pgm_read_word(coverPalette + 10);
    drawCoverRows(52);
    tft.fillRect(0, 104, 240, 216, night);
    tft.setTextWrap(false);
    tft.setTextSize(2);
    tft.setTextColor(cyan);
    tft.setCursor(hardcoreFailed ? 30 : (completed ? 42 : 60), 113);
    tft.setTextColor(hardcoreFailed ? ILI9341_RED : cyan);
    tft.print(hardcoreFailed ? F("HARDCORE FAILED") : (completed ? F("GAME COMPLETE") : F("GAME ENDED")));
    tft.drawFastHLine(18, 139, 204, cyan);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(18, 154); tft.print(F("SCORE"));
    tft.setCursor(18, 175); tft.print(F("ACCURACY"));
    tft.setCursor(18, 196); tft.print(F("HIT RATE"));
    tft.setCursor(18, 217); tft.print(F("MAX COMBO"));
    tft.setCursor(150, 154); tft.print(score);
    tft.setCursor(150, 175); tft.print(accuracy, 1); tft.print('%');
    tft.setCursor(150, 196); tft.print(rate, 1); tft.print('%');
    tft.setTextColor(gold);
    tft.setCursor(150, 217); tft.print(maxCombo);
    tft.drawFastHLine(18, 238, 204, cyan);
    if (rank != NO_RANK) {
        drawRecordNotice(rank, true);
        tft.setTextSize(1);
        tft.setTextColor(ILI9341_WHITE);
        tft.setCursor(18, 274); tft.print(F("ACTION: ENTER NAME"));
        tft.setCursor(18, 288); tft.print(F("OTHER BUTTONS: RETURN"));
    } else {
        centered(F("PRESS ANYTHING"), 255, 2, mint);
        centered(F("TO RETURN TO MENU"), 280, 2, ILI9341_WHITE);
    }
    armMenuButtons();
}

void refreshLeaderboard(uint8_t song, bool hardcore, const RankTable& table, int8_t savedRank, bool saveError) {
    const uint16_t night = pgm_read_word(coverPalette);
    const uint16_t mint = pgm_read_word(coverPalette + 19);
    const uint16_t cyan = pgm_read_word(coverPalette + 14);
    tft.fillRect(0, 104, 240, 216, night);
    tft.setTextWrap(false);
    tft.setTextSize(2);
    tft.setTextColor(cyan);
    tft.setCursor(54, 110); tft.print(F("LEADERBOARD"));
    tft.setTextSize(1);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(12, 133); tft.print(songTitle(song));
    tft.setCursor(12, 146);
    tft.setTextColor(hardcore ? ILI9341_RED : mint);
    tft.print(hardcore ? F("HARDCORE") : F("NORMAL"));
    for (byte i = 0; i < LEADERBOARD_SIZE; ++i) {
        const int y = 160 + i * 31;
        const RankEntry& entry = table.entries[i];
        tft.drawRect(10, y, 220, 29, savedRank == i ? mint : ILI9341_DARKGREY);
        tft.setTextSize(2);
        tft.setTextColor(ILI9341_WHITE);
        tft.setCursor(15, y + 3); tft.print(i + 1); tft.print('.');
        tft.setCursor(45, y + 3);
        if (entry.score) {
            tft.print(entry.name);
            tft.setCursor(126, y + 3); if (entry.score >= 100000000UL) tft.setTextSize(1); tft.print(entry.score);
            tft.setTextSize(1);
            tft.setCursor(48, y + 19);
            tft.print(entry.accuracy100 / 100.0f, 2); tft.print(F("% / C"));
            tft.print(entry.maxCombo);
        } else {
            tft.print(F("---"));
        }
    }
    tft.setTextSize(1);
    tft.setCursor(12, 257);
    tft.setTextColor(saveError ? ILI9341_RED : mint);
    if (saveError) tft.print(F("SAVE FAILED - OLD RECORDS KEPT"));
    else if (savedRank >= 0) tft.print(F("RECORD SAVED"));
    tft.setTextColor(ILI9341_WHITE);
    footer(12, 273, F("RED: PREV SONG"), ILI9341_RED); footer(128, 273, F("BLUE: NEXT SONG"), 0x7DFF);
    footer(12, 285, F("GREEN: TOGGLE MODE"), ILI9341_GREEN);
    backFooter();
}

void showLeaderboard(uint8_t song, bool hardcore, const RankTable& table, int8_t savedRank, bool saveError) {
    allowStart = false;
    showingResults = false;
    drawCoverRows(52);
    refreshLeaderboard(song, hardcore, table, savedRank, saveError);
    armMenuButtons();
}

void refreshNameEntry(const char* name, uint8_t index) {
    const uint16_t night = pgm_read_word(coverPalette);
    const uint16_t mint = pgm_read_word(coverPalette + 19);
    for (byte i = 0; i < NAME_LENGTH; ++i) {
        const int x = 8 + i * 38;
        tft.fillRect(x, 170, 34, 52, night);
        tft.drawRect(x, 170, 34, 52, i == index ? mint : ILI9341_DARKGREY);
        tft.setTextSize(3);
        tft.setTextColor(i == index ? mint : ILI9341_WHITE);
        tft.setCursor(x + 8, 183); tft.print(name[i]);
    }
}

void showNameEntry(const char* name, uint8_t index, uint8_t rank) {
    allowStart = false;
    const uint16_t night = pgm_read_word(coverPalette);
    const uint16_t mint = pgm_read_word(coverPalette + 19);
    drawCoverRows(52);
    tft.fillRect(0, 104, 240, 216, night);
    tft.setTextWrap(false);
    tft.setTextSize(2);
    tft.setTextColor(mint);
    tft.setCursor(24, 115); tft.print(F("ENTER YOUR NAME"));
    tft.setTextSize(1);
    tft.setCursor(24, 145); tft.print(F("RANK #")); tft.print(rank + 1);
    refreshNameEntry(name, index);
    tft.setTextSize(1);
    tft.setTextColor(ILI9341_WHITE);
    centered(F("EMPTY NAME: ANONYM"), 229, 1, ILI9341_WHITE);
    footer(12, 242, F("GREEN: NEXT LETTER"), ILI9341_GREEN);
    footer(12, 254, F("YELLOW: PREV LETTER"), ILI9341_YELLOW);
    footer(12, 266, F("RED: CHANGE -"), ILI9341_RED);
    footer(120, 266, F("BLUE: CHANGE +"), 0x7DFF);
    centered(F("ACTION: SAVE & QUIT"), 280, 1, ILI9341_WHITE);
    armMenuButtons();
}








void showNameEntrySaveError() {
    tft.fillRect(0, 294, 240, 14, night());
    centered(F("SAVE FAILED - TRY AGAIN"), 296, 1, ILI9341_RED);
}

