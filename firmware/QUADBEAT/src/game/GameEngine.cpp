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
bool preRoll = false;
unsigned long preRollStart = 0;
byte lastCountdown = 0;
int8_t songNavigation = 0;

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

// Performance measurements are kept separate from scoring and game time.
static uint16_t frameCounts[4] = {};
static unsigned long perfStart = 0;
static unsigned long laneRenderTotalUs = 0;
static unsigned long laneRenderMaxUs = 0;
static unsigned long lastPollAt = 0;
static unsigned long pollMaxGapMs = 0;
static unsigned long lastHudUpdate = 0;
static unsigned long droppedGameLogs = 0;

static void resetPerfWindow(unsigned long now) {
    memset(frameCounts, 0, sizeof(frameCounts));
    perfStart = now;
    laneRenderTotalUs = 0;
    laneRenderMaxUs = 0;
    pollMaxGapMs = 0;
    lastPollAt = now;
}

static void recordLaneRender(byte lane, unsigned long durationUs) {
    frameCounts[lane]++;
    laneRenderTotalUs += durationUs;
    if (durationUs > laneRenderMaxUs) laneRenderMaxUs = durationUs;
}

static void reportPerformance(unsigned long now) {
    unsigned long elapsed = now - perfStart;
    if (elapsed < PERF_INTERVAL || Serial.availableForWrite() < 60) return;
    uint16_t minFrames = frameCounts[0];
    unsigned long total = 0;
    for (byte i = 0; i < 4; i++) {
        minFrames = min(minFrames, frameCounts[i]);
        total += frameCounts[i];
    }
    unsigned long fps = (1000UL * minFrames) / elapsed;
    unsigned long avg = total ? laneRenderTotalUs / total : 0;
    char buf[64];
    int length = snprintf(buf, sizeof(buf),
        "PERF fps=%lu avg=%luus max=%luus poll=%lums\n",
        fps, avg, laneRenderMaxUs, pollMaxGapMs);
    if (length > 0 && length < (int)sizeof(buf) &&
        Serial.availableForWrite() >= length) {
        Serial.write((const uint8_t*)buf, length);
        resetPerfWindow(now);
    }
}

static void emitGameLog(const char* text, int length, size_t capacity) {
    // Debug output must never delay a hit, render burst, or button poll.
    if (length > 0 && length < (int)capacity &&
        Serial.availableForWrite() >= length) {
        Serial.write((const uint8_t*)text, length);
    } else {
        droppedGameLogs++;
    }
}

// Calibrated game clock
unsigned long songTimeAt(unsigned long now) {

    unsigned long elapsed = now - songStartTime;

    const unsigned long anchor = songClockAnchor();
    if (elapsed <= anchor) return elapsed;
    unsigned long delta = elapsed - anchor;
    // Per-song correction. Tetris is uncalibrated (1.000) for its first test.
    return elapsed + (delta * (songClockScale() - 1000UL)) / 1000UL;
}


void advancePending() {

    while (firstPending < noteCount &&
           isJudged(firstPending)) {

        firstPending++;
    }
}


// Hit detection
void checkHit(byte lane, unsigned long time) {

    int best = -1;
    long bestError = GOOD_WINDOW + 1;

    bool otherLane = false;

    for (int i = firstPending; i < noteCount; i++) {

        Note note = readNote(i);
        long error = (long)time - (long)note.timestamp;

        if (error < -GOOD_WINDOW) break;

        if (isJudged(i) || error > GOOD_WINDOW) {
            continue;
        }

        if (note.lane != lane) {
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

    markJudged(best);
    const bool perfectHit = abs(bestError) <= PERFECT_WINDOW;
    if (perfectHit) {
        perfect++;
        score += 100;
    } else {
        good++;
        score += 50;
    }
    combo++;
    if (combo > maxCombo) maxCombo = combo;

    char msg[32];
    int length = snprintf(msg, sizeof(msg), "%s %u | %ld ms\n",
        perfectHit ? "PERFECT" : "GOOD", (unsigned int)lane, bestError);
    emitGameLog(msg, length, sizeof(msg));
    advancePending();
}


// Button debouncing
void pollButtons() {

    unsigned long now = millis();
    if (playing) {
        unsigned long gap = now - lastPollAt;
        if (gap > pollMaxGapMs) pollMaxGapMs = gap;
        lastPollAt = now;
    }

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
                } else if (allowStart && !showingResults && !playing && !starting) {
                    if (i == 2) songNavigation = 1;
                    if (i == 3) songNavigation = -1;
                }
            }
        }
    }
}


// Miss detection
void checkMisses(unsigned long time) {

    for (int i = firstPending; i < noteCount; i++) {

        Note note = readNote(i);
        if (time <= note.timestamp +
                    GOOD_WINDOW + DEBOUNCE + 8) {

            break;
        }

        if (!isJudged(i)) {

            markJudged(i);

            miss++;
            combo = 0;

            char msg[16];
            int length = snprintf(msg, sizeof(msg), "MISS %u\n", (unsigned int)note.lane);
            emitGameLog(msg, length, sizeof(msg));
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

    clearJudgments();

    firstPending = 0;

    score = 0;
    perfect = 0;
    good = 0;
    miss = 0;
    combo = 0;
    maxCombo = 0;
    wrong = 0;
    droppedGameLogs = 0;

    endPending = false;

    drawScreen();
}


// Game results
void finishGame() {

    playing = false;
    starting = false;
    preRoll = false;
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
    Serial.print(F("Skipped debug logs: "));
    Serial.println(droppedGameLogs);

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

    tft.begin(TFT_SPI_HZ);
    tft.setRotation(0);

    selectSong(0);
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

    player.volume(20);
    showMenu();

    Serial.println(F("QUADBEAT PERFORMANCE TEST"));
    Serial.print(F("SPI Hz: "));
    Serial.println(TFT_SPI_HZ);
    Serial.println(F("GREEN = Baslat, BLUE = Sonraki, YELLOW = Onceki"));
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
            preRoll = false;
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

    if (songNavigation != 0) {
        int8_t direction = songNavigation;
        songNavigation = 0;
        if (allowStart && !showingResults && !starting && !playing) {
            selectSong((selectedSong + SONG_COUNT + direction) % SONG_COUNT);
            refreshSongMenu();
            armGreen();
        }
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

            preRoll = true;
            drawCountdown(3);
            lastCountdown = 3;
            preRollStart = millis();
            for (byte i = 0; i < 4; i++) lastFrame[i] = preRollStart;
            renderLaneIndex = 0;
        }
    }

    unsigned long now = millis();

    // Render falling notes before sending the play command, so even the
    // first 175 ms note has a visible approach. Hits are disabled until BUSY.
    if (starting && preRoll) {
        unsigned long elapsed = now - preRollStart;
        if (elapsed < READY_TIME) {
            byte seconds = (READY_TIME - elapsed + 999UL) / 1000UL;
            if (seconds != lastCountdown) {
                lastCountdown = seconds;
                drawCountdown(seconds);
            }
            byte lane = renderLaneIndex;
            if (now - lastFrame[lane] >= FRAME_INTERVAL) {
                lastFrame[lane] = now;
                renderLane(lane, (long)elapsed - (long)READY_TIME);
            }
            renderLaneIndex = (renderLaneIndex + 1) % 4;
            return;
        }
        preRoll = false;
        drawSongTitle();
        commandTime = millis();
        // Address /MP3/NNNN.mp3 by track number, not FAT copy order.
        player.playMp3Folder(songTrack());
        now = millis();
    }

    bool busy = digitalRead(busyPin) == LOW;

    // Start game clock when music starts
    if (starting && !preRoll && busy) {

        songStartTime = now;

        starting = false;
        playing = true;
        resetPerfWindow(now);
        lastHudUpdate = now;

        for (byte i = 0; i < 4; i++) {
            lastFrame[i] = now;
        }

        Serial.println(F("OYUN BASLADI"));
    }

    if (starting && !preRoll && now - commandTime >= 3000) {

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

    // Render one lane per loop using a fresh clock after the miss checks.
    now = millis();
    byte lane = renderLaneIndex;

    if (now - lastFrame[lane] >= FRAME_INTERVAL) {

        lastFrame[lane] = now;

        unsigned long renderStart = micros();
        renderLane(lane, (long)songTimeAt(now));
        recordLaneRender(lane, micros() - renderStart);
    }

    renderLaneIndex = (renderLaneIndex + 1) % 4;

    now = millis();
    if (now - lastHudUpdate >= HUD_INTERVAL) {
        lastHudUpdate = now;
        updateHUD();
    }
    reportPerformance(millis());
}
