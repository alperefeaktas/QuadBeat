#include "GameEngine.h"
#include "ScoreRules.h"
#include "Leaderboard.h"
#include "../core/Config.h"
#include "../core/Version.h"
#include "../core/SettingsStore.h"
#include "../core/Hardware.h"
#include "../charts/Chart.h"
#include "../ui/GameRenderer.h"
#include "../ui/Menus.h"
#include "../ui/Credits.h"

int firstPending = 0;
unsigned long lastFrame[4] = {};
byte renderLaneIndex = 0;

// Button states
bool reading[4];
bool stable[4];

unsigned long lastChange[4] = {};

static bool actionReading = HIGH;
static bool actionStable = HIGH;
static unsigned long actionLastChange = 0;

// Game state
bool starting = false;
bool playing = false;
bool endPending = false;
bool allowStart = false;
bool showingResults = false;
enum class MenuPage : byte { Splash, Main, Songs, Settings, Credits, Results, Leaderboard, NameEntry };
static MenuPage menuPage = MenuPage::Splash;
static byte mainSelection = 0, songSelection = 0, settingsSelection = 0;
static int8_t menuInput = -1;

static byte menuVolume = 20;
static bool menuMuted = false;
static byte boardSong = 0;
static bool boardHardcore = false;
static bool recordPending = false;
static byte pendingRank = NO_RANK;
static byte recordPulseStep = 0;
static unsigned long recordPulseAt = 0;
static byte pendingSong = 0;
static bool pendingHardcore = false;
static RankEntry pendingEntry = {};
static RankTable leaderboardTable = {};
static byte nameIndex = 0;
static bool resultCompleted = false;
static bool resultHardcoreFailed = false;
static float resultAccuracy = 0;
static float resultHitRate = 0;
bool startRequested = false;
bool stopRequested = false;
bool hardcoreMode = false; // Normal is the default.
static bool hardcoreFailed = false;
static void failHardcore(const __FlashStringHelper* reason) {
    if (!hardcoreMode || hardcoreFailed) return;
    hardcoreFailed = true;
    stopRequested = true;
    Serial.print(F("HARDCORE FAILED: "));
    Serial.println(reason);
}
bool preRoll = false;
unsigned long preRollStart = 0;
byte lastCountdown = 0;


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
        if (hardcoreMode) failHardcore(otherLane ? F("WRONG LANE") : F("EMPTY PRESS"));
        return;
    }

    markJudged(best);
    const bool perfectHit = abs(bestError) <= PERFECT_WINDOW;
    if (perfectHit) perfect++;
    else good++;
    combo++;
    score += hitPoints(perfectHit, combo);
    if (combo > maxCombo) maxCombo = combo;

    char msg[32];
    int length = snprintf(msg, sizeof(msg), "%s %u | %ld ms\n",
        perfectHit ? "PERFECT" : "GOOD", (unsigned int)lane, bestError);
    emitGameLog(msg, length, sizeof(msg));
    advancePending();
}


static void pollActionButton() {
    const unsigned long now = millis();
    const bool value = digitalRead(actionPin);
    if (value != actionReading) {
        actionReading = value;
        actionLastChange = now;
    }
    if (value != actionStable && now - actionLastChange >= DEBOUNCE) {
        actionStable = value;
        if (value == LOW) {
            if (playing || starting) {
                stopRequested = true;
            } else if (allowStart) {
                menuInput = 4;
            }
        }
    }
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
                    if (hardcoreFailed) return;

                } else if (allowStart && !playing && !starting && menuInput < 0) {
                    menuInput = i;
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
            if (hardcoreMode) {
                failHardcore(F("MISS"));
                break;
            }
        }
    }

    advancePending();
}

void armMenuButtons() {
    // Require a fresh press after a page transition, including ACTION.
    const unsigned long now = millis();
    for (byte i = 0; i < 4; i++) {
        reading[i] = stable[i] = digitalRead(buttonPins[i]);
        lastChange[i] = now;
    }
    actionReading = actionStable = digitalRead(actionPin);
    actionLastChange = now;
    menuInput = -1;
    startRequested = false;
    allowStart = true;
}

static void openSplash() {
    menuPage = MenuPage::Splash;
    mainSelection = 0;
    showSplash();
}

static void openMainMenu() {
    menuPage = MenuPage::Main;
    showMenu(mainSelection);
}

static void openSongMenu() {
    menuPage = MenuPage::Songs;
    songSelection = 0;
    showSongMenu(songSelection);
}

static void openSettingsMenu() {
    menuPage = MenuPage::Settings;
    showSettings(menuVolume, menuMuted, settingsSelection);
}

static void openLeaderboardMenu(byte song, bool hardcore, int8_t savedRank = -1, bool saveError = false) {
    boardSong = song;
    boardHardcore = hardcore;
    menuPage = MenuPage::Leaderboard;
    readLeaderboard(boardSong, boardHardcore, leaderboardTable);
    showLeaderboard(boardSong, boardHardcore, leaderboardTable, savedRank, saveError);
}

static void redrawLeaderboard() {
    readLeaderboard(boardSong, boardHardcore, leaderboardTable);
    refreshLeaderboard(boardSong, boardHardcore, leaderboardTable, -1, false);
}

static void showStoredResult() {
    menuPage = MenuPage::Results;
    showResults(resultCompleted, resultAccuracy, resultHitRate, resultHardcoreFailed,
                recordPending ? pendingRank : NO_RANK);
    recordPulseStep = 0;
    recordPulseAt = millis();
}

static void tickRecordNotice() {
    if (menuPage != MenuPage::Results || !recordPending || pendingRank != 0 || recordPulseStep >= 6) return;
    const unsigned long now = millis();
    if (now - recordPulseAt < 200) return;
    recordPulseAt = now;
    recordPulseStep++;
    drawRecordNotice(pendingRank, (recordPulseStep & 1) == 0);
}

static void openNameEntry() {
    menuPage = MenuPage::NameEntry;
    memset(pendingEntry.name, ' ', NAME_LENGTH); pendingEntry.name[NAME_LENGTH] = 0;
    nameIndex = 0;
    showNameEntry(pendingEntry.name, nameIndex, pendingRank);
}

static void leaveCredits() {
    closeCredits();
    if (!saveSettings({menuVolume, menuMuted})) Serial.println(F("SETTINGS SAVE FAILED"));
    openMainMenu();
}

static void handleMenuInput(byte input) {
    if (!allowStart || playing || starting) return;
    switch (menuPage) {
        case MenuPage::Splash:
            openMainMenu();
            break;
        case MenuPage::Main:
            if (input == 1 || input == 2) {
                byte previous = mainSelection;
                mainSelection = (mainSelection + (input == 2 ? 1 : 3)) % 4;
                refreshMainMenu(mainSelection, previous);
            } else if (input == 0) {
                if (mainSelection == 0) openSongMenu();
                else if (mainSelection == 1) openLeaderboardMenu(selectedSong, hardcoreMode);
                else if (mainSelection == 2) { settingsSelection = 0; openSettingsMenu(); }
                else openSplash(); // QUIT returns to the title screen.
            }
            break;
        case MenuPage::Songs:
            if (input == 4) openMainMenu();
            else if (input == 1 || input == 2) {
                byte previous = songSelection;
                songSelection = (songSelection + (input == 2 ? 1 : 2)) % 3;
                refreshSongMenu(songSelection, previous);
            } else if (input == 0 || input == 3) {
                if (songSelection == 0) {
                    selectSong((selectedSong + SONG_COUNT + (input == 3 ? 1 : -1)) % SONG_COUNT);
                    refreshSongMenu(songSelection, songSelection);
                } else if (songSelection == 1) {
                    hardcoreMode = !hardcoreMode;
                    refreshSongMenu(songSelection, songSelection);
                } else if (input == 0) startRequested = true;
            }
            break;
        case MenuPage::Settings:
            if (input == 4) {
                if (!saveSettings({menuVolume, menuMuted})) Serial.println(F("SETTINGS SAVE FAILED"));
                openMainMenu();
            } else if (input == 1 || input == 2) {
                byte previous = settingsSelection;
                settingsSelection = (settingsSelection + (input == 2 ? 1 : 2)) % 3;
                refreshSettingsVolume(menuVolume, menuMuted, settingsSelection, previous);
            } else if (input == 0 || input == 3) {
                if (settingsSelection == 0) {
                    const byte previous = menuVolume;
                    if (input == 0 && menuVolume > 0) menuVolume--;
                    if (input == 3 && menuVolume < 30) menuVolume++;
                    if (menuVolume != previous && !menuMuted) player.volume(menuVolume);
                } else if (settingsSelection == 1) {
                    menuMuted = !menuMuted;
                    player.volume(menuMuted ? 0 : menuVolume);
                } else if (input == 0) {
                    menuPage = MenuPage::Credits;
                    showCredits(!menuMuted && menuVolume > 0);
                    break;
                }
                refreshSettingsVolume(menuVolume, menuMuted, settingsSelection, settingsSelection);
            }
            break;
        case MenuPage::Credits:
            leaveCredits();
            break;
        case MenuPage::Results:
            if (input == 4 && recordPending) openNameEntry();
            else {
                recordPending = false;
                openMainMenu();
            }
            break;
        case MenuPage::Leaderboard:
            if (input == 4) openMainMenu();
            else if (input == 0) {
                boardHardcore = !boardHardcore;
                redrawLeaderboard();
            } else if (input == 1 || input == 2) {
                const int8_t delta = input == 2 ? 1 : -1;
                boardSong = (boardSong + SONG_COUNT + delta) % SONG_COUNT;
                redrawLeaderboard();
            }
            break;
        case MenuPage::NameEntry:
            if (input == 0 || input == 3) {
                // Green advances the cursor; yellow moves to the previous letter.
                nameIndex = (nameIndex + (input == 0 ? 1 : NAME_LENGTH - 1)) % NAME_LENGTH;
                refreshNameEntry(pendingEntry.name, nameIndex);
            } else if (input == 1 || input == 2) {
                // Blank, A-Z, 0-9; red backward and blue forward.
                char& letter = pendingEntry.name[nameIndex];
                uint8_t index = letter == ' ' ? 0 : (letter >= 'A' && letter <= 'Z' ? 1 + letter - 'A' : 27 + letter - '0');
                index = (index + (input == 2 ? 1 : 36)) % 37;
                letter = index == 0 ? ' ' : (index <= 26 ? 'A' + index - 1 : '0' + index - 27);
                refreshNameEntry(pendingEntry.name, nameIndex);
            } else if (input == 4) {
                RankEntry candidate = pendingEntry;
                memset(candidate.name, 0, sizeof(candidate.name));
                uint8_t length = 0;
                for (byte i = 0; i < NAME_LENGTH; ++i) {
                    if (pendingEntry.name[i] != ' ') candidate.name[length++] = pendingEntry.name[i];
                }
                if (length == 0) memcpy(candidate.name, "ANONYM", NAME_LENGTH);
                byte savedRank;
                if (saveLeaderboardEntry(pendingSong, pendingHardcore, candidate, savedRank)) {
                    recordPending = false;
                    openMainMenu();
                } else {
                    // Keep the typed name and pending result so the player may retry.
                    showNameEntrySaveError();
                }
            }
            break;
    }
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
    hardcoreFailed = false;
    recordPending = false;

    endPending = false;

    drawScreen();
}


// Game results
void finishGame(bool completedNaturally) {

    playing = false;
    starting = false;
    preRoll = false;
    allowStart = false;
    startRequested = false;

    int count = perfect + good + miss;

    float accuracy = hitAccuracy(perfect, good, miss);
    const float rate = hitRate(perfect, good, miss);

    Serial.println(F("GAME RESULTS"));
    Serial.print(F("Mode: "));
    Serial.println(hardcoreMode ? F("HARDCORE") : F("NORMAL"));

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
    Serial.print(F("Hit Rate: "));
    Serial.println(rate, 2);
    Serial.print(F("Skipped debug logs: "));
    Serial.println(droppedGameLogs);

    resultCompleted = completedNaturally && !hardcoreFailed && count == noteCount;
    resultHardcoreFailed = hardcoreFailed;
    resultAccuracy = accuracy;
    resultHitRate = rate;
    recordPending = false;
    pendingRank = NO_RANK;
    if (resultCompleted && score > 0) {
        pendingEntry = {};
        pendingEntry.score = score;
        pendingEntry.accuracy100 = static_cast<uint16_t>(accuracy * 100.0f + 0.5f);
        pendingEntry.maxCombo = maxCombo;
        pendingSong = selectedSong;
        pendingHardcore = hardcoreMode;
        readLeaderboard(pendingSong, pendingHardcore, leaderboardTable);
        pendingRank = rankPosition(leaderboardTable, pendingEntry);
        recordPending = pendingRank != NO_RANK;
    }
    showStoredResult();
}


// Hardware initialization
void beginGame() {

    Serial.begin(9600);
    Serial2.begin(9600);

    pinMode(busyPin, INPUT);
    pinMode(actionPin, INPUT_PULLUP);
    actionReading = actionStable = digitalRead(actionPin);
    actionLastChange = millis();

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

    const SavedSettings saved = loadSettings();
    menuVolume = saved.volume;
    menuMuted = saved.muted;
    player.volume(menuMuted ? 0 : menuVolume);
    openSplash();
    Serial.println(F("QUADBEAT v" QUADBEAT_VERSION));
    Serial.print(F("SPI Hz: "));
    Serial.println(TFT_SPI_HZ);
    Serial.println(F("MAIN: RED=Prev, BLUE=Next, GREEN=Select"));
    Serial.println(F("PLAY: RED/BLUE=Field, GREEN/YELLOW=Value, GREEN=Start"));
    Serial.println(F("ACTION (D4)=Back/Stop"));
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

static bool handleStopRequest() {
    if (!stopRequested) return false;
    stopRequested = false;
    startRequested = false;
    if (!playing && !starting) return false;
    playing = false;
    starting = false;
    preRoll = false;
    allowStart = false;
    player.stop();
    finishGame(false);
    return true;
}

// Main game loop
void updateGame() {

    readSerialCommands();
    pollActionButton();
    if (handleStopRequest()) return;

    pollButtons();
    if (handleStopRequest()) return;

    if (menuInput >= 0) {
        const byte input = menuInput;
        menuInput = -1;
        handleMenuInput(input);
    }
    if (menuPage == MenuPage::Credits) {
        if (updateCredits()) leaveCredits();
        return;
    }
    tickRecordNotice();

    if (startRequested) {
        startRequested = false;

        if (allowStart && !playing && !starting &&
            (menuPage == MenuPage::Main || menuPage == MenuPage::Songs) &&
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
        openMainMenu();

        Serial.println(F("Baslatma hatasi!"));
    }

    pollButtons();
    if (handleStopRequest()) return;

    if (!playing) return;

    now = millis();

    checkMisses(songTimeAt(now));
    if (handleStopRequest()) return;

    // End-of-song detection
    if (!busy) {

        if (!endPending) {

            endPending = true;
            endSince = now;
        }

        if (now - endSince >= 100) {

            finishGame(true);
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











