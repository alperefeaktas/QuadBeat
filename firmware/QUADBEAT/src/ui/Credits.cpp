#include "Credits.h"
#include "../core/Hardware.h"
#include "../core/Config.h"
#include "../core/Version.h"
#include "../game/GameEngine.h"
#include <avr/pgmspace.h>

// Portrait ILI9341 hardware scrolling: 304 moving rows, 16 fixed footer rows.
// At each step only one 240-pixel scanline is sent, rather than a full redraw.
namespace {
constexpr uint16_t WIDTH = 240;
constexpr uint16_t SCROLL_HEIGHT = 304;
constexpr uint8_t LINE_HEIGHT = 24;
constexpr uint16_t STEP_MS = 35;
constexpr uint16_t CREDITS_TRACK = 6; // user-provided /MP3/0006.mp3
constexpr unsigned long AUDIO_START_TIMEOUT_MS = 5000;
constexpr unsigned long AUDIO_END_DEBOUNCE_MS = 150;
constexpr unsigned long SILENT_FINAL_HOLD_MS = 2500;
constexpr uint16_t INK = ILI9341_WHITE;
constexpr uint16_t SOFT = 0xC638;
constexpr uint16_t ACCENT = 0x5EDF;
constexpr uint16_t GOLD = 0xFEA0;
constexpr uint16_t BG_CREDITS = ILI9341_BLACK;

struct CreditLine {
    char text[44];
    uint8_t size;
    uint16_t color;
};

// User-supplied closing text, adapted from Julian Gough's CC0 End Poem, followed by QUADBEAT credits.
// Fixed-width records stay in flash, not SRAM.
const CreditLine lines[] PROGMEM = {
    {"Once upon a time,", 2, SOFT},
    {"there was a player.", 2, SOFT},
    {"", 1, INK},
    {"The player is you.", 2, ACCENT},
    {"", 1, INK},
    {"Sometimes, the", 2, SOFT},
    {"player dreamed it", 2, SOFT},
    {"was lost in", 2, SOFT},
    {"a story.", 2, SOFT},
    {"", 1, INK},
    {"Sometimes, the", 2, SOFT},
    {"player watched", 2, SOFT},
    {"words on a screen.", 2, SOFT},
    {"", 1, INK},
    {"You are the player.", 2, ACCENT},
    {"The story.", 2, SOFT},
    {"The program.", 2, SOFT},
    {"The human.", 2, SOFT},
    {"Made from nothing", 2, SOFT},
    {"but milk and love.", 2, SOFT},
    {"", 1, INK},
    {"You, you, you", 2, ACCENT},
    {"are alive.", 2, ACCENT},
    {"", 1, INK},
    {"And sometimes, the", 2, SOFT},
    {"player believed the", 2, SOFT},
    {"universe had spoken", 2, SOFT},
    {"to it through the", 2, SOFT},
    {"soft glow of a tiny", 2, SOFT},
    {"240x320 SPI screen,", 2, SOFT},
    {"where lines of code", 2, SOFT},
    {"became light.", 2, ACCENT},
    {"", 1, INK},
    {"And the universe", 2, SOFT},
    {"said, \"I love you.\"", 2, ACCENT},
    {"", 1, INK},
    {"And the universe", 2, SOFT},
    {"said, \"You are the", 2, SOFT},
    {"universe tasting", 2, SOFT},
    {"itself, talking to", 2, SOFT},
    {"itself, reading its", 2, SOFT},
    {"own code.\"", 2, ACCENT},
    {"", 1, INK},
    {"And the game was", 2, SOFT},
    {"over, and the", 2, SOFT},
    {"player woke up", 2, SOFT},
    {"from the dream.", 2, SOFT},
    {"", 1, INK},
    {"And the player", 2, SOFT},
    {"began a new dream.", 2, SOFT},
    {"", 1, INK},
    {"And the player", 2, SOFT},
    {"dreamed again,", 2, SOFT},
    {"dreamed better.", 2, ACCENT},
    {"", 1, INK},
    {"And the player", 2, SOFT},
    {"was the universe.", 2, SOFT},
    {"And the player", 2, SOFT},
    {"was love.", 2, ACCENT},
    {"", 1, INK},
    {"You are the player.", 2, ACCENT},
    {"", 1, INK},
    {"Wake up.", 2, GOLD},
    {"", 1, INK},
    {"Adapted from End Poem", 1, ACCENT},
    {"Julian Gough - CC0 1.0", 1, SOFT},
    {"", 1, INK},
    {"DEVELOPED BY", 1, ACCENT},
    {"Alper Efe AKTAŞ", 2, INK},
    {"Berrak Tozak", 2, INK},
    {"", 1, INK},
    {"QUADBEAT", 3, GOLD},
    {"", 1, INK},
    {"C++ / C Programming", 1, ACCENT},
    {"Berrak Tozak", 2, INK},
    {"MATLAB", 1, ACCENT},
    {"Alper Efe AKTAŞ", 2, INK},
    {"Electronics Assembly", 1, ACCENT},
    {"Alper Efe AKTAŞ", 2, INK},
    {"Electronics & UI Optimization", 1, ACCENT},
    {"Alper Efe AKTAŞ", 2, INK},
    {"Berrak Tozak", 2, INK},
    {"", 1, INK},
    {"MUSIC", 2, GOLD},
    {"", 1, INK},
    {"Twinkle Twinkle", 2, INK},
    {"Little Star", 2, INK},
    {"Traditional French melody", 1, SOFT},
    {"Lyrics: Jane Taylor", 1, SOFT},
    {"", 1, INK},
    {"The Amazing Digital", 2, INK},
    {"Circus - Main Theme", 2, INK},
    {"Composer: Gooseworx", 1, SOFT},
    {"Piano: Toms Mucenieks", 1, SOFT},
    {"", 1, INK},
    {"Rat Dance", 2, INK},
    {"Chess (Type Beat)", 2, INK},
    {"Producer: joyful", 1, SOFT},
    {"Artist: Karen Hinosyan", 1, SOFT},
    {"Piano: Toms Mucenieks", 1, SOFT},
    {"", 1, INK},
    {"Super Mario Bros.", 2, INK},
    {"Ground Theme", 2, INK},
    {"Composer: Koji Kondo", 1, SOFT},
    {"Piano: Toms Mucenieks", 1, SOFT},
    {"", 1, INK},
    {"", 1, INK},
    {"CREDITS MUSIC", 1, ACCENT},
    {"Home", 2, INK},
    {"Toby Fox", 2, INK},
    {"UNDERTALE Soundtrack", 1, SOFT},
    {"", 1, INK},
    {"", 1, INK},
    {"QUADBEAT", 3, GOLD},
    {"An Arduino Mega 2560", 1, SOFT},
    {"Powered Rhythm Game", 1, SOFT},
    {"EE321 Project", 2, INK},
    {"Özyeğin University", 2, INK},
    {QUADBEAT_VERSION_LABEL, 1, ACCENT},
    {"", 1, INK},
    {"Thank you", 2, GOLD},
    {"for experiencing", 2, INK},
    {"QUADBEAT.", 2, ACCENT},
};
constexpr uint16_t LINE_COUNT = sizeof(lines) / sizeof(lines[0]);
constexpr uint16_t END_PIXELS = LINE_COUNT * LINE_HEIGHT + 128;

GFXcanvas1* canvas = nullptr;  // allocated only while credits are open
uint16_t scrollY = 0;
uint16_t streamY = 0;
uint16_t cachedLine = 0xFFFF;
uint16_t cachedColor = INK;
unsigned long lastStep = 0;
bool active = false;
bool musicRequested = false;
bool musicStarted = false;
bool idleObserved = false;
bool visualFinished = false;
unsigned long musicCommandAt = 0;
unsigned long idleSince = 0;
unsigned long visualFinishedAt = 0;

uint16_t nextCodepoint(const char*& p) {
    uint8_t a = uint8_t(*p++);
    if ((a & 0xE0) == 0xC0 && *p) {
        uint8_t b = uint8_t(*p++);
        return ((a & 0x1F) << 6) | (b & 0x3F);
    }
    return a;
}

// Classic Adafruit bitmap font lacks several Turkish letters.
// Draw the base glyph plus small pixel accents to retain the spelling.
void glyph(uint16_t cp, int16_t x, uint8_t y, uint8_t size) {
    char base = char(cp);
    uint8_t accent = 0;
    switch (cp) {
        case 0x015E: base = 'S'; accent = 1; break; // Ş
        case 0x015F: base = 's'; accent = 1; break; // ş
        case 0x00C7: base = 'C'; accent = 1; break; // Ç
        case 0x00E7: base = 'c'; accent = 1; break; // ç
        case 0x00D6: base = 'O'; accent = 2; break; // Ö
        case 0x00F6: base = 'o'; accent = 2; break; // ö
        case 0x00DC: base = 'U'; accent = 2; break; // Ü
        case 0x00FC: base = 'u'; accent = 2; break; // ü
        case 0x011E: base = 'G'; accent = 3; break; // Ğ
        case 0x011F: base = 'g'; accent = 3; break; // ğ
        case 0x0130: base = 'I'; accent = 4; break; // İ
        case 0x0131: base = 'i'; accent = 5; break; // ı
    }
    canvas->drawChar(x, y, uint8_t(base), 1, 0, size);
    if (accent == 1) {
        canvas->fillRect(x + 2 * size, y + 7 * size, size, size, 1);
        canvas->fillRect(x + size, y + 8 * size, size, size, 1);
    } else if (accent == 2) {
        canvas->fillRect(x + size, y - size, size, size, 1);
        canvas->fillRect(x + 3 * size, y - size, size, size, 1);
    } else if (accent == 3) {
        canvas->fillRect(x + size, y - 2 * size, size, size, 1);
        canvas->fillRect(x + 2 * size, y - size, size, size, 1);
        canvas->fillRect(x + 3 * size, y - 2 * size, size, size, 1);
    } else if (accent == 4) {
        canvas->fillRect(x + 2 * size, y - size, size, size, 1);
    } else if (accent == 5) {
        canvas->fillRect(x, y, 5 * size, size, 0);
    }
}

void prepareLine(uint16_t index) {
    cachedLine = index;
    canvas->fillScreen(0);
    if (index >= LINE_COUNT) return;
    CreditLine line;
    memcpy_P(&line, &lines[index], sizeof(line));
    cachedColor = line.color;
    uint8_t count = 0;
    const char* p = line.text;
    while (*p) { nextCodepoint(p); count++; }
    // Keep a small side margin, including long song titles.
    uint8_t size = line.size;
    while (size > 1 && count * 6 * size > WIDTH - 8) size--;
    const int16_t x = (WIDTH - count * 6 * size) / 2;
    const uint8_t y = size == 3 ? 0 : (size == 2 ? 4 : 8);
    p = line.text;
    for (uint8_t i = 0; *p; ++i) glyph(nextCodepoint(p), x + i * 6 * size, y, size);
}

void emitScanline(uint16_t physicalY, uint16_t sourceY) {
    const uint16_t index = sourceY / LINE_HEIGHT;
    const uint8_t row = sourceY % LINE_HEIGHT;
    if (cachedLine != index) prepareLine(index);

    uint16_t pixels[WIDTH];
    const uint8_t* bits = canvas->getBuffer() + row * (WIDTH / 8);
    for (uint16_t x = 0; x < WIDTH; ++x)
        pixels[x] = (bits[x >> 3] & (0x80 >> (x & 7))) ? cachedColor : BG_CREDITS;
    tft.startWrite();
    tft.setAddrWindow(0, physicalY, WIDTH, 1);
    tft.writePixels(pixels, WIDTH);
    tft.endWrite();
}
} // namespace

void showCredits(bool soundEnabled) {
    allowStart = false;
    showingResults = false;
    scrollY = streamY = 0;
    musicStarted = idleObserved = visualFinished = false;
    cachedLine = 0xFFFF;
    tft.setScrollMargins(0, 16);
    tft.scrollTo(0);
    tft.fillScreen(BG_CREDITS);
    tft.setTextWrap(false);
    tft.setTextSize(1);
    tft.setTextColor(SOFT);
    tft.setCursor(72, 308);
    tft.print(F("ANY BUTTON: MENU"));

    canvas = new GFXcanvas1(WIDTH, LINE_HEIGHT);
    active = canvas && canvas->getBuffer();
    if (!active) {
        // If memory is unavailable, still permit all five buttons to exit.
        tft.setCursor(66, 145);
        tft.print(F("THANK YOU FOR PLAYING"));
    }
    musicRequested = soundEnabled;
    if (musicRequested) {
        // Remove stale finish messages from preceding games before starting credits.
        for (byte i = 0; i < 8 && player.available(); ++i) {
            player.readType();
            player.read();
        }
        musicCommandAt = millis();
        player.playMp3Folder(CREDITS_TRACK);
    }
    lastStep = millis();
    armMenuButtons();
}

bool updateCredits() {
    const unsigned long now = millis();

    // BUSY is active LOW. Do not mistake the initial HIGH state for song end.
    if (musicRequested) {
        const bool busy = digitalRead(busyPin) == LOW;
        if (busy) {
            musicStarted = true;
            idleObserved = false;
        } else if (musicStarted) {
            if (!idleObserved) { idleObserved = true; idleSince = now; }
            if (now - idleSince >= AUDIO_END_DEBOUNCE_MS) return true;
        } else if (now - musicCommandAt >= AUDIO_START_TIMEOUT_MS) {
            // Missing/invalid MP3: finish the visual roll instead of waiting forever.
            player.stop();
            musicRequested = false;
        }

        // On devices that expose the DFPlayer completion packet, this catches
        // the end even if the module immediately advances to another track.
        if (musicRequested && player.available()) {
            const uint8_t type = player.readType();
            player.read();
            if (musicStarted && now - musicCommandAt >= 500 &&
                type == DFPlayerPlayFinished) return true;
        }
    }

    if (!active || streamY >= END_PIXELS) {
        if (!visualFinished) {
            visualFinished = true;
            visualFinishedAt = now;
        }
        // When music exists, keep the final screen visible until the song ends.
        // Muted/volume-zero or missing-audio sessions have a short final hold.
        return !musicRequested && now - visualFinishedAt >= SILENT_FINAL_HOLD_MS;
    }

    if (now - lastStep < STEP_MS) return false;
    lastStep = now;
    // The top row is recycled at the bottom as the hardware scrolls forward.
    emitScanline(scrollY, streamY++);
    scrollY = (scrollY + 1) % SCROLL_HEIGHT;
    tft.scrollTo(scrollY);
    return false;
}
void closeCredits() {
    if (musicRequested) player.stop();
    musicRequested = false;
    active = false;
    delete canvas;
    canvas = nullptr;
    // Restore the original address mapping BEFORE drawing the main menu.
    tft.setScrollMargins(0, 0);
    tft.scrollTo(0);
}







