#include "GameEngine.h"
#include "../core/Config.h"
#include "../core/Hardware.h"
#include "../charts/Chart.h"
#include "../ui/GameRenderer.h"
#include "../ui/Menus.h"

int firstPending = 0;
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
bool allowStart = false;
bool showingResults = false;
bool returnRequested = false;
bool startRequested = false;
bool stopRequested = false;

// Non-blocking Serial Monitor command buffer
char serialCommand[12] = {};
byte serialLength = 0;
bool serialOverflow = false;
unsigned long serialLastByte = 0;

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

            if (value == LOW) {

                if (playing &&
                    now - lastChange[i] <= now - songStartTime) {

                    checkHit(i + 1, songTimeAt(lastChange[i]));

                } else if (i == 0 && allowStart &&
                           !playing && !starting) {

                    // Green button starts the game only while idle.
                    if (showingResults) returnRequested = true;
                    else startRequested = true;
                }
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

void armGreen() {
    // Require release if green was held while the page was drawn.
    reading[0] = stable[0] = digitalRead(buttonPins[0]);
    lastChange[0] = millis();
    startRequested = false;
    allowStart = true;
}

// Reset game
void resetGame() {

    memset(judged, 0, noteCount * sizeof(judged[0]));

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
    allowStart = false;
    startRequested = false;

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

    showResults(count == noteCount, accuracy);
}


// Hardware initialization
void beginGame() {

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
    tft.fillScreen(BG);

    // DFPlayer initialization
    delay(2000);

    if (!player.begin(Serial2)) {

        tft.setTextSize(2);
        tft.setTextColor(ILI9341_WHITE);
        tft.setCursor(30, 148);
        tft.print(F("DFPLAYER ERROR"));
        Serial.println(F("DFPlayer hatasi!"));

        while (true) {}
    }

    player.volume(15);
    showMenu();

    Serial.println(F("QUADBEAT INTEGRATION READY"));
    Serial.println(F("GREEN = Baslat"));
    Serial.println(F("start = Baslat, stop = Durdur"));
}


// Serial Monitor: full commands and legacy s/x, including No line ending.
void finishSerialCommand() {
    if (!serialOverflow) {
        if (strcmp(serialCommand, "stop") == 0 ||
            strcmp(serialCommand, "x") == 0) {
            stopRequested = true;
        } else if (strcmp(serialCommand, "start") == 0 ||
                   strcmp(serialCommand, "s") == 0) {
            startRequested = true;
        }
    }

    serialLength = 0;
    serialCommand[0] = '\0';
    serialOverflow = false;
}

void readSerialCommands() {
    while (Serial.available()) {
        char c = Serial.read();
        serialLastByte = millis();

        if (c == '\r' || c == '\n') {
            finishSerialCommand();
            continue;
        }

        if (serialOverflow) continue;
        if (c >= 'A' && c <= 'Z') c += ('a' - 'A');

        if (serialLength >= sizeof(serialCommand) - 1) {
            serialOverflow = true;
            continue;
        }

        serialCommand[serialLength++] = c;
        serialCommand[serialLength] = '\0';
    }

    // End a command after a short gap if no line ending was sent.
    if ((serialLength > 0 || serialOverflow) &&
        millis() - serialLastByte >= 60) {
        finishSerialCommand();
    }
}

// Main game loop
void updateGame() {

    readSerialCommands();

    if (stopRequested) {
        stopRequested = false;
        startRequested = false;

        if (playing || starting) {
            playing = false;
            starting = false;
            allowStart = false;
            player.stop();
            finishGame();
            return;
        }
    }

    pollButtons();

    if (returnRequested) {
        returnRequested = false;
        showMenu();
        return;
    }

    if (startRequested) {
        startRequested = false;

        if (allowStart && !playing && !starting &&
            digitalRead(busyPin) == HIGH) {

            // Set the starting state before rendering the new screen.
            allowStart = false;
            showingResults = false;
            starting = true;
            resetGame();

            commandTime = millis();
            player.play(1);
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
        player.stop();
        showMenu();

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
