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

static int8_t lastMenuSelection = -1;

static void drawSongMenuRow(byte i, uint16_t night, uint16_t mint) {
    const bool chosen = i == selectedSong;
    const int y = 139 + i * 23;
    tft.fillRect(12, y, 216, 22, night);
    tft.drawRect(12, y, 216, 22, chosen ? mint : ILI9341_DARKGREY);
    tft.setTextColor(chosen ? mint : ILI9341_WHITE);
    tft.setTextSize(2);
    tft.setCursor(19, y + 3);
    tft.print(i + 1);
    tft.setCursor(38, y + 3);
    tft.print(songTitle(i));
}

void refreshSongMenu() {
    const uint16_t night = pgm_read_word(coverPalette);
    const uint16_t cyan = pgm_read_word(coverPalette + 14);
    const uint16_t mint = pgm_read_word(coverPalette + 19);
    tft.setTextWrap(false);
    if (lastMenuSelection >= 0) {
        if (lastMenuSelection != selectedSong) {
            drawSongMenuRow(lastMenuSelection, night, mint);
            drawSongMenuRow(selectedSong, night, mint);
        }
        lastMenuSelection = selectedSong;
        return;
    }
    tft.fillRect(0, 104, 240, 216, night);
    tft.setTextSize(2);
    tft.setTextColor(cyan);
    tft.setCursor(18, 113); tft.print(F("SELECT SONG"));
    for (byte i = 0; i < SONG_COUNT; i++) drawSongMenuRow(i, night, mint);
    lastMenuSelection = selectedSong;
    tft.setTextSize(1);
    tft.setCursor(28, 264);
    tft.setTextColor(ILI9341_BLUE); tft.print(F("BLUE +"));
    tft.setTextColor(ILI9341_WHITE); tft.print(F(" / "));
    tft.setTextColor(ILI9341_YELLOW); tft.print(F("YELLOW -"));
    tft.setTextColor(ILI9341_WHITE); tft.print(F(" : SELECT"));
    tft.setTextSize(2);
    tft.setCursor(18, 282);
    tft.setTextColor(mint); tft.print(F("GREEN"));
    tft.setTextColor(ILI9341_WHITE); tft.print(F(" TO PLAY"));
}

void showMenu() {
    allowStart = false;
    showingResults = false;
    drawCoverRows(52);
    lastMenuSelection = -1;
    refreshSongMenu();
    armGreen();
}
void showResults(bool completed, float accuracy) {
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
    tft.setCursor(completed ? 42 : 48, 113);
    tft.print(completed ? F("GAME COMPLETE") : F("GAME STOPPED"));
    tft.drawFastHLine(18, 139, 204, cyan);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(18, 154); tft.print(F("SCORE"));
    tft.setCursor(18, 181); tft.print(F("ACCURACY"));
    tft.setCursor(18, 208); tft.print(F("MAX COMBO"));
    tft.setCursor(150, 154); tft.print(score);
    tft.setCursor(150, 181); tft.print(accuracy, 1); tft.print('%');
    tft.setTextColor(gold);
    tft.setCursor(150, 208); tft.print(maxCombo);
    tft.drawFastHLine(18, 238, 204, cyan);
    tft.setCursor(54, 255);
    tft.setTextColor(ILI9341_WHITE); tft.print(F("PRESS "));
    tft.setTextColor(mint); tft.print(F("GREEN"));
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(18, 280); tft.print(F("TO RETURN TO MENU"));
    armGreen();
}
