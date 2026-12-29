#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <DFRobotDFPlayerMini.h>
#include <avr/pgmspace.h>

DFRobotDFPlayerMini player;

// Hardware settings
const byte buttonPins[4] = {3, 2, 18, 19};
const byte busyPin = 22;

const byte TFT_CS = 49;
const byte TFT_DC = 48;
const byte TFT_RST = 47;

Adafruit_ILI9341 tft(-1, TFT_DC, -1);

// Gameplay settings
const int PERFECT_WINDOW = 50;
const int GOOD_WINDOW = 150;
const int DEBOUNCE = 10;

const unsigned long ANCHOR = 8895;
const unsigned long TRAVEL_TIME = 2200;
const unsigned long FRAME_INTERVAL = 33;

// Display settings
const int TOP_Y = 45;
const int HIT_Y = 280;
const int NOTE_H = 14;
const int NOTE_W = 46;
const int ROWS = HIT_Y - TOP_Y;

const uint16_t BG = 0x1082;

const uint16_t colors[4] = {
    ILI9341_GREEN,
    ILI9341_RED,
    ILI9341_YELLOW,
    ILI9341_BLUE
};

struct Note {
    unsigned long timestamp;
    byte lane;
};

// MATLAB detected onsets
const unsigned long onsets[] PROGMEM = {
    8895, 9645, 10395, 11145, 11895, 12645,
    13405, 14895, 15645, 16405, 17155, 17905,
    18645, 19405, 20895, 21645, 22405, 23145,
    23905, 24645, 25405, 26895, 27645, 28405,
    29145, 29905, 30645, 31405, 32905, 33645,
    34395, 35145, 35895, 36645, 37405, 38905,
    39645, 40405, 41155, 41905, 42645, 43405,
    44905, 45645, 46395, 47145, 47905, 48645,
    49405, 50905, 51645, 52405, 53155, 53905,
    54645, 55405, 56895, 57645, 58405, 59145,
    59905, 60645, 61405, 62905, 63645, 64405,
    65155, 65905, 66645, 67405, 68905, 69645,
    70395, 71145, 71905, 72645, 73405, 74905,
    75645, 76405, 77155, 77905, 78645, 79405,
    80895, 81645, 82405, 83155, 83905, 84645,
    85405, 86895, 87645, 88405, 89155, 89905,
    90645, 91405, 92905
};

const int noteCount = sizeof(onsets) / sizeof(onsets[0]);

Note chart[noteCount];
bool judged[noteCount];

int firstPending = 0;

// Render engine
bool previous[4][ROWS] = {};
unsigned long lastFrame[4] = {};
byte renderLaneIndex = 0;

// Button states
bool reading[4];
bool stable[4];

unsigned long lastChange[4] = {};

// Game state
bool starting = false;
bool playing = false;
bool endPending = false;

unsigned long songStartTime = 0;
unsigned long commandTime = 0;
unsigned long endSince = 0;

// Score engine
unsigned long score = 0;

int perfect = 0;
int good = 0;
int miss = 0;
int combo = 0;
int maxCombo = 0;
int wrong = 0;

unsigned long shownScore = 0;
int shownCombo = 0;
int shownMaxCombo = 0;


// Algorithmic lane generation
uint32_t rng = 3212560UL;

uint32_t nextRandom() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;

    return rng;
}

void buildEasyChart() {
    byte last = 0;
    byte beforeLast = 0;

    for (int i = 0; i < noteCount; i++) {

        byte options[4];
        byte count = 0;

        for (byte lane = 1; lane <= 4; lane++) {

            // Prevent three consecutive notes in one lane
            if (i >= 2 && lane == last &&
                lane == beforeLast) {
                continue;
            }

            // Prevent large jumps on Easy
            if (i > 0 &&
                abs((int)lane - (int)last) > 2) {
                continue;
            }

            options[count++] = lane;
        }

        byte lane = options[nextRandom() % count];

        chart[i].timestamp = pgm_read_dword(&onsets[i]);
        chart[i].lane = lane;

        beforeLast = last;
        last = lane;
    }
}


// TFT open-drain control
void pullLow(byte pin) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
}

void releasePin(byte pin) {
    digitalWrite(pin, LOW);
    pinMode(pin, INPUT);
}


// Calibrated game clock
unsigned long songTimeAt(unsigned long now) {

    unsigned long elapsed = now - songStartTime;

    if (elapsed <= ANCHOR) {
        return elapsed;
    }

    unsigned long delta = elapsed - ANCHOR;

    // Clock scale = 1.012
    return elapsed + delta * 12UL / 1000UL;
}


void advancePending() {

    while (firstPending < noteCount &&
           judged[firstPending]) {

        firstPending++;
    }
}


// Hit detection
void checkHit(byte lane, unsigned long time) {

    int best = -1;
    long bestError = GOOD_WINDOW + 1;

    bool otherLane = false;

    for (int i = firstPending; i < noteCount; i++) {

        long error = (long)time -
                     (long)chart[i].timestamp;

        if (error < -GOOD_WINDOW) break;

        if (judged[i] || error > GOOD_WINDOW) {
            continue;
        }

        if (chart[i].lane != lane) {
            otherLane = true;
            continue;
        }

        if (best < 0 || abs(error) < abs(bestError)) {

            best = i;
            bestError = error;
        }
    }

    if (best < 0) {

        if (otherLane) {
            wrong++;
            combo = 0;
        }

        return;
    }

    judged[best] = true;

    if (abs(bestError) <= PERFECT_WINDOW) {

        perfect++;
        score += 100;

        Serial.print(F("PERFECT "));

    } else {

        good++;
        score += 50;

        Serial.print(F("GOOD "));
    }

    combo++;

    if (combo > maxCombo) {
        maxCombo = combo;
    }

    Serial.print(lane);
    Serial.print(F(" | "));
    Serial.print(bestError);
    Serial.println(F(" ms"));

    advancePending();
}


// Button debouncing
void pollButtons() {

    unsigned long now = millis();

    for (byte i = 0; i < 4; i++) {

        bool value = digitalRead(buttonPins[i]);

        if (value != reading[i]) {

            reading[i] = value;
            lastChange[i] = now;
        }

        if (value != stable[i] &&
            now - lastChange[i] >= DEBOUNCE) {

            stable[i] = value;

            if (value == LOW && playing &&
                now - lastChange[i] <= now - songStartTime) {

                checkHit(i + 1, songTimeAt(lastChange[i]));
            }
        }
    }
}


// Miss detection
void checkMisses(unsigned long time) {

    for (int i = firstPending; i < noteCount; i++) {

        if (time <= chart[i].timestamp +
                    GOOD_WINDOW + DEBOUNCE + 8) {

            break;
        }

        if (!judged[i]) {

            judged[i] = true;

            miss++;
            combo = 0;

            Serial.print(F("MISS "));
            Serial.println(chart[i].lane);
        }
    }

    advancePending();
}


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


// Reset game
void resetGame() {

    memset(judged, 0, sizeof(judged));

    firstPending = 0;

    score = 0;
    perfect = 0;
    good = 0;
    miss = 0;
    combo = 0;
    maxCombo = 0;
    wrong = 0;

    endPending = false;

    drawScreen();
}


// Game results
void finishGame() {

    playing = false;
    starting = false;

    int count = perfect + good + miss;

    float accuracy = count ?
        (100.0 * score) / (100.0 * count) : 0;

    Serial.println(F("GAME RESULTS"));

    Serial.print(F("Notes judged: "));
    Serial.print(count);
    Serial.print('/');
    Serial.println(noteCount);

    Serial.print(F("Perfect: "));
    Serial.println(perfect);

    Serial.print(F("Good: "));
    Serial.println(good);

    Serial.print(F("Miss: "));
    Serial.println(miss);

    Serial.print(F("Wrong lane: "));
    Serial.println(wrong);

    Serial.print(F("Max combo: "));
    Serial.println(maxCombo);

    Serial.print(F("Score: "));
    Serial.println(score);

    Serial.print(F("Accuracy: "));
    Serial.println(accuracy, 2);

    drawScreen();

    tft.setTextColor(ILI9341_WHITE);
    tft.setTextSize(2);

    tft.setCursor(36, 120);

    tft.print(
        count == noteCount ?
        F("GAME COMPLETE") :
        F("GAME STOPPED")
    );

    tft.setCursor(36, 145);

    tft.print(F("Accuracy "));
    tft.print(accuracy, 1);
    tft.print('%');
}


// Hardware initialization
void setup() {

    Serial.begin(9600);
    Serial2.begin(9600);

    pinMode(busyPin, INPUT);

    for (byte i = 0; i < 4; i++) {

        pinMode(buttonPins[i], INPUT_PULLUP);

        reading[i] = stable[i] =
            digitalRead(buttonPins[i]);
    }

    // TFT initialization
    releasePin(TFT_CS);
    releasePin(TFT_RST);

    SPI.begin();

    delay(100);

    pullLow(TFT_RST);

    delay(20);

    releasePin(TFT_RST);

    delay(150);

    pullLow(TFT_CS);

    tft.begin(1000000);
    tft.setRotation(0);

    buildEasyChart();
    drawScreen();

    tft.setTextSize(2);
    tft.setCursor(30, 140);
    tft.print(F("SEND s TO PLAY"));

    // DFPlayer initialization
    delay(2000);

    if (!player.begin(Serial2)) {

        Serial.println(F("DFPlayer hatasi!"));

        while (true) {}
    }

    player.volume(15);

    Serial.println(F("QUADBEAT INTEGRATION READY"));
    Serial.println(F("s = Baslat"));
    Serial.println(F("x = Durdur"));
}


// Main game loop
void loop() {

    if (Serial.available()) {

        char command = Serial.read();

        if (command == 's' &&
            !playing &&
            !starting &&
            digitalRead(busyPin) == HIGH) {

            resetGame();

            commandTime = millis();
            starting = true;

            player.play(1);
        }

        if (command == 'x' &&
            (playing || starting)) {

            player.stop();

            finishGame();
        }
    }

    unsigned long now = millis();

    bool busy = digitalRead(busyPin) == LOW;

    // Start game clock when music starts
    if (starting && busy) {

        songStartTime = now;

        starting = false;
        playing = true;

        for (byte i = 0; i < 4; i++) {
            lastFrame[i] = now;
        }

        Serial.println(F("OYUN BASLADI"));
    }

    if (starting && now - commandTime >= 3000) {

        starting = false;

        Serial.println(F("Baslatma hatasi!"));
    }

    pollButtons();

    if (!playing) return;

    now = millis();

    checkMisses(songTimeAt(now));

    // End-of-song detection
    if (!busy) {

        if (!endPending) {

            endPending = true;
            endSince = now;
        }

        if (now - endSince >= 100) {

            finishGame();
            return;
        }

    } else {

        endPending = false;
    }

    // Render one lane per loop
    byte lane = renderLaneIndex;

    if (now - lastFrame[lane] >= FRAME_INTERVAL) {

        lastFrame[lane] = now;

        renderLane(lane, songTimeAt(now));
    }

    renderLaneIndex = (renderLaneIndex + 1) % 4;

    updateHUD();
}
