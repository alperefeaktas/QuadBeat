#include "Menus.h"
#include "CoverArt.h"
#include "../core/Hardware.h"
#include "../game/GameEngine.h"
#include "../game/ScoreRules.h"
#include "../charts/Chart.h"
#include "../charts/CustomLevels.h"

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

template <typename Text>
static void centered(Text value, int y, byte size, uint16_t color) {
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
    const int y = 144 + 25 * i;
    rowFrame(y, 23, i == selected);
    tft.setTextSize(2); tft.setTextColor(i == selected ? mint() : ILI9341_WHITE);
    tft.setCursor(23, y + 4);
    if (i == 0) tft.print(F("PLAY"));
    else if (i == 1) tft.print(F("LEVELS"));
    else if (i == 2) tft.print(F("LEADERBOARD"));
    else if (i == 3) tft.print(F("SETTINGS"));
    else tft.print(F("QUIT"));
}

void refreshMainMenu(byte selected, byte previous) {
    mainRow(previous, selected);
    if (selected != previous) mainRow(selected, selected);
}

void showMenu(byte selected) {
    page(F("MAIN MENU"));
    for (byte i = 0; i < 5; i++) mainRow(i, selected);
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

static void settingsRow(byte i, byte selected, byte volume, bool muted, bool menuMusic) {
    const int y = 144 + i * 32;
    rowFrame(y, 30, i == selected);
    tft.setTextSize(2); tft.setTextColor(i == selected ? mint() : ILI9341_WHITE);
    tft.setCursor(23, y + 7);
    if (i == 0) {
        tft.print(F("VOLUME"));
        tft.setCursor(150, y + 7); tft.print(volume); tft.print(F("/30"));
    } else if (i == 1 || i == 2) {
        const bool enabled = i == 1 ? !muted : menuMusic;
        tft.print(i == 1 ? F("SOUND") : F("MENU MUSIC"));
        tft.setTextColor(enabled ? mint() : ILI9341_RED);
        tft.setCursor(165, y + 7); tft.print(enabled ? F("ON") : F("OFF"));
    } else tft.print(F("CREDITS"));
}

static void settingsFooter(byte selected) {
    tft.fillRect(0, 292, 240, 11, night());
    if (selected == 0) {
        footer(12, 293, F("GREEN: -"), ILI9341_GREEN);
        footer(132, 293, F("YELLOW: +"), ILI9341_YELLOW);
    } else if (selected == 1 || selected == 2) {
        footer(12, 293, F("GREEN: TOGGLE"), ILI9341_GREEN);
        footer(132, 293, F("YELLOW: TOGGLE"), ILI9341_YELLOW);
    } else footer(12, 293, F("GREEN: SELECT"), ILI9341_GREEN);
}

void refreshSettingsVolume(byte volume, bool muted, bool menuMusic, byte selected, byte previous) {
    settingsRow(previous, selected, volume, muted, menuMusic);
    if (selected != previous) { settingsRow(selected, selected, volume, muted, menuMusic); settingsFooter(selected); }
}

void showSettings(byte volume, bool muted, bool menuMusic, byte selected) {
    page(F("SETTINGS"));
    for (byte i = 0; i < 4; i++) settingsRow(i, selected, volume, muted, menuMusic);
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

// Compact beveled rank badge, using the same palette for results and records.
struct GradeColors { uint16_t face, highlight, bevel, ink; };
static GradeColors gradeColors(char grade) {
    switch (grade) {
        case 'M': return {0xE5A3, 0xFFF1, 0x8AC0, 0x2124}; // gold mastery
        case 'S': return {0x7817, 0xC43F, 0x380D, ILI9341_WHITE}; // violet
        case 'A': return {0x0495, 0x67FF, 0x0250, ILI9341_WHITE}; // cyan
        case 'B': return {0x258B, 0x8FB4, 0x1347, ILI9341_WHITE}; // mint green
        case 'C': return {0xC4C3, 0xFFAB, 0x7A40, 0x2124}; // amber
        case 'D': return {0xD2C4, 0xFDC9, 0x9201, ILI9341_WHITE}; // orange
        case 'F': return {0xA146, 0xFBAE, 0x6002, ILI9341_WHITE}; // crimson
        default:  return {0x3186, 0x73AE, 0x18C3, ILI9341_WHITE}; // incomplete
    }
}
static void drawGradeBadge(int x, int y, int w, int h, char grade, byte textSize) {
    const GradeColors c = gradeColors(grade);
    tft.fillRect(x + 2, y + 2, w, h, c.bevel);
    tft.fillRect(x, y, w, h, c.face);
    tft.drawFastHLine(x, y, w, c.highlight);
    tft.drawFastVLine(x, y, h, c.highlight);
    tft.drawFastHLine(x + 1, y + h - 1, w - 1, c.bevel);
    tft.drawFastVLine(x + w - 1, y + 1, h - 1, c.bevel);
    tft.setTextSize(textSize);
    tft.setTextColor(c.ink);
    tft.setCursor(x + (w - 6 * textSize) / 2, y + (h - 8 * textSize) / 2);
    tft.print(grade);
}
static void resultLabel(const __FlashStringHelper* label, int y) {
    tft.setTextSize(1);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(12, y + 4);
    tft.print(label);
    tft.setTextSize(2);
    tft.setCursor(79, y);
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
    const uint16_t accuracy100 = accuracyHundredths(accuracy);
    resultLabel(F("SCORE"), 154);
    if (score >= 10000000UL) tft.setTextSize(1);
    tft.print(score);
    resultLabel(F("ACCURACY"), 175);
    tft.print(accuracy100 / 100.0f, 2); tft.print('%');
    resultLabel(F("HIT RATE"), 196);
    tft.print(rate, 1); tft.print('%');
    resultLabel(F("MAX COMBO"), 217);
    tft.setTextColor(gold); tft.print(maxCombo);
    tft.setTextSize(1); tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(184, 148); tft.print(F("GRADE"));
    drawGradeBadge(174, 161, 50, 65, completed ? accuracyGrade(accuracy100) : '-', 4);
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
            // Reserve the right edge for the grade; long scores shrink, not overlap.
            char scoreText[11];
            snprintf(scoreText, sizeof(scoreText), "%lu", (unsigned long)entry.score);
            const byte scoreSize = strlen(scoreText) <= 6 ? 2 : 1;
            tft.setTextSize(scoreSize);
            tft.setCursor(197 - 6 * scoreSize * strlen(scoreText), y + (scoreSize == 2 ? 3 : 7));
            tft.print(scoreText);
            tft.setTextSize(1);
            tft.setCursor(48, y + 19);
            tft.print(entry.accuracy100 / 100.0f, 2); tft.print(F("% / C"));
            tft.print(entry.maxCombo);
            drawGradeBadge(203, y + 2, 23, 23, accuracyGrade(entry.accuracy100), 2);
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
    footer(12, 242, F("GREEN: PREV LETTER"), ILI9341_GREEN);
    footer(12, 254, F("YELLOW: NEXT LETTER"), ILI9341_YELLOW);
    footer(12, 266, F("RED: CHANGE -"), ILI9341_RED);
    footer(120, 266, F("BLUE: CHANGE +"), 0x7DFF);
    centered(F("ACTION: SAVE & QUIT"), 280, 1, ILI9341_WHITE);
    armMenuButtons();
}








void showNameEntrySaveError() {
    tft.fillRect(0, 294, 240, 14, night());
    centered(F("SAVE FAILED - TRY AGAIN"), 296, 1, ILI9341_RED);
}


static void levelRow(byte i, byte selected, byte id) {
    const int y = 141 + 19 * i;
    rowFrame(y, 17, i == selected);
    tft.setTextSize(1);
    tft.setTextColor(i == selected ? mint() : ILI9341_WHITE);
    tft.setCursor(19, y + 5);
    if (id < SONG_COUNT) {
        tft.print(songTitle(id));
        footer(192, y + 5, F("BASE"), ILI9341_DARKGREY);
    } else if (id < SONG_COUNT + CUSTOM_LEVEL_SLOTS) {
        CustomLevelInfo info;
        if (customLevelInfo(id - SONG_COUNT, info)) {
            tft.print(F("C")); tft.print(id - SONG_COUNT + 1); tft.print(F(": "));
            tft.print(levelSourceTitle(info.source));
            footer(192, y + 5, F("USER"), mint());
        }
    } else tft.print(F("+ NEW LEVEL"));
}
static void levelListFooter(byte id) {
    tft.fillRect(0, 292, 240, 11, night());
    footer(12, 293, F("GREEN: SELECT"), ILI9341_GREEN);
    if (id >= SONG_COUNT && id < SONG_COUNT + CUSTOM_LEVEL_SLOTS)
        footer(132, 293, F("YELLOW: DELETE"), ILI9341_YELLOW);
}
void showLevelList(byte selected, const byte* rows, byte count) {
    page(F("LEVELS"));
    for (byte i = 0; i < count; ++i) levelRow(i, selected, rows[i]);
    verticalFooter();
    levelListFooter(rows[selected]);
    backFooter();
    armMenuButtons();
}
void refreshLevelList(byte selected, byte previous, const byte* rows) {
    levelRow(previous, selected, rows[previous]);
    if (previous != selected) levelRow(selected, selected, rows[selected]);
    levelListFooter(rows[selected]);
}

static constexpr byte SOURCE_PAGE_ROWS = 7;
static void levelSourceRow(byte i, byte selected, byte source) {
    const int y = 141 + 19 * (i % SOURCE_PAGE_ROWS);
    rowFrame(y, 17, selected == i);
    tft.setTextSize(1);
    tft.setTextColor(selected == i ? mint() : ILI9341_WHITE);
    tft.setCursor(20, y + 6);
    tft.print(levelSourceTitle(source));
    if (source >= SONG_COUNT) footer(199, y + 6, F("SD"), cyan());
}
static void drawSourcePage(byte selected, const byte* sources, byte count) {
    const unsigned int start = (selected / SOURCE_PAGE_ROWS) * SOURCE_PAGE_ROWS;
    tft.fillRect(0, 139, 240, 140, night());
    for (unsigned int i = start; i < count && i < start + SOURCE_PAGE_ROWS; ++i)
        levelSourceRow(byte(i), selected, sources[i]);
    tft.fillRect(187, 124, 52, 11, night());
    tft.setTextSize(1); tft.setTextColor(cyan()); tft.setCursor(187, 124);
    tft.print(selected / SOURCE_PAGE_ROWS + 1); tft.print('/');
    tft.print((count + SOURCE_PAGE_ROWS - 1) / SOURCE_PAGE_ROWS);
}
void showLevelSources(byte selected, const byte* sources, byte count) {
    page(F("NEW LEVEL"));
    drawSourcePage(selected, sources, count);
    verticalFooter();
    footer(78, 293, F("GREEN: RECORD"), ILI9341_GREEN);
    backFooter();
    armMenuButtons();
}
void refreshLevelSources(byte selected, byte previous, const byte* sources, byte count) {
    if (selected / SOURCE_PAGE_ROWS != previous / SOURCE_PAGE_ROWS) {
        drawSourcePage(selected, sources, count);
        return;
    }
    levelSourceRow(previous, selected, sources[previous]);
    if (selected != previous) levelSourceRow(selected, selected, sources[selected]);
}
static uint16_t recordLaneColor(byte lane) {
    const uint16_t palette[] = {ILI9341_GREEN, ILI9341_RED, ILI9341_BLUE, ILI9341_YELLOW};
    return palette[(lane >= 1 && lane <= 4) ? lane - 1 : 0];
}

static int8_t recordView = -1;
static char recordText[25] = {};
static void clearRecordReadout() {
    // At 2 MHz, keep each drawing burst short so tap polling stays responsive.
    for (int y = 218; y < 266; y += 2) {
        tft.fillRect(0, y, 240, 2, night());
        pollButtons();
    }
    memset(recordText, 0, sizeof(recordText));
}
static void recordReadout(const char* value, int x, int y, byte size, uint16_t color, byte width) {
    tft.setTextSize(size);
    tft.setTextColor(color, night());
    const size_t length = strlen(value);
    for (byte i = 0; i < width; ++i) {
        const char ch = i < length ? value[i] : ' ';
        if (recordText[i] == ch) continue;
        tft.setCursor(x + 6 * size * i, y);
        tft.write(ch);
        recordText[i] = ch;
        pollButtons();
    }
}

void showLevelRecording(byte source, byte firstLane) {
    recordView = -1;
    page(F("RECORD MODE"));
    centered(levelSourceTitle(source), 148, 1, ILI9341_WHITE);
    centered(F("FIXED FIRST NOTE"), 168, 1, cyan());
    for (byte lane = 1; lane <= 4; ++lane) {
        int x = 24 + 49 * (lane - 1);
        tft.drawRect(x, 180, 42, 29, recordLaneColor(lane));
        if (lane == firstLane) tft.fillRect(x + 3, 183, 36, 23, recordLaneColor(lane));
        tft.setTextSize(1); tft.setTextColor(lane == firstLane ? ILI9341_BLACK : ILI9341_WHITE);
        tft.setCursor(x + 18, 191); tft.print(lane);
    }
    centered(F("Waiting for audio..."), 223, 1, mint());
    centered(F("Tap the four lane buttons"), 271, 1, ILI9341_WHITE);
    centered(F("ACTION: FINISH"), 301, 1, ILI9341_WHITE);
    armMenuButtons();
}

void refreshLevelRecording(unsigned long time, unsigned long first, uint16_t count) {
    const int8_t view = time < first ? 0 : 1;
    if (view != recordView) {
        clearRecordReadout();
        recordView = view;
        centered(view == 0 ? F("FIRST NOTE IN") : F("RECORDING"),
                 220, view == 0 ? 1 : 2, view == 0 ? cyan() : ILI9341_RED);
        pollButtons();
    }
    char value[24];
    if (view == 0) {
        const unsigned long remaining = (first - time + 99UL) / 100UL;
        snprintf(value, sizeof(value), "%lu.%lus", remaining / 10, remaining % 10);
        recordReadout(value, 84, 239, 2, mint(), 7);
    } else {
        snprintf(value, sizeof(value), "NOTES: %u/%u", (unsigned int)count, (unsigned int)(CUSTOM_MAX_TAPS + 1));
        recordReadout(value, 72, 246, 1, ILI9341_WHITE, 16);
    }
}
void showLevelReview(uint16_t count, bool capped, bool saveError) {
    page(count > 1 ? F("RECORD COMPLETE") : F("NO TAPS RECORDED"));
    if (saveError) centered(F("SAVE FAILED - TRY AGAIN"), 153, 1, ILI9341_RED);
    else if (capped) centered(F("RECORDING LIMIT REACHED"), 153, 1, ILI9341_YELLOW);
    tft.setTextSize(2); tft.setTextColor(mint()); tft.setCursor(42, 187);
    tft.print(F("NOTES: ")); tft.print(count);
    if (count <= 1) centered(F("NO TAPS RECORDED"), 220, 1, ILI9341_RED);
    else centered(F("GREEN: SAVE LEVEL"), 246, 1, ILI9341_GREEN);
    centered(F("ACTION: DISCARD"), 286, 1, ILI9341_WHITE);
    armMenuButtons();
}
void showLevelDelete(byte slot) {
    page(F("DELETE LEVEL?"));
    tft.setTextSize(2); tft.setTextColor(mint()); tft.setCursor(48, 178);
    tft.print(F("CUSTOM ")); tft.print(slot + 1);
    centered(F("This deletes the saved chart."), 217, 1, ILI9341_WHITE);
    centered(F("GREEN: CONFIRM"), 253, 1, ILI9341_GREEN);
    centered(F("ACTION: CANCEL"), 286, 1, ILI9341_WHITE);
    armMenuButtons();
}
void showLevelMessage(const __FlashStringHelper* message) {
    page(F("LEVELS"));
    centered(message, 190, 1, ILI9341_YELLOW);
    centered(F("ACTION: BACK"), 286, 1, ILI9341_WHITE);
    armMenuButtons();
}
void showLevelPlay(byte selected) {
    page(F("PLAY LEVEL"));
    centered(songTitle(), 149, 1, ILI9341_WHITE);
    if (isCustomChart()) centered(F("CUSTOM CHART"), 163, 1, mint());
    rowFrame(178, 37, selected == 0);
    centered(hardcoreMode ? F("HARDCORE") : F("NORMAL"), 188, 2,
             hardcoreMode ? ILI9341_RED : mint());
    rowFrame(221, 37, selected == 1);
    centered(F("START GAME"), 231, 2, selected == 1 ? mint() : ILI9341_WHITE);
    verticalFooter();
    footer(65, 293, selected == 0 ? F("GREEN/YELLOW: MODE") : F("GREEN: START"), ILI9341_GREEN);
    backFooter();
    armMenuButtons();
}
