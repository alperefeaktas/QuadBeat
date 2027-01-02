#include "GameEngine.h"
#include "ScoreRules.h"
#include "Leaderboard.h"
#include "../core/Config.h"
#include "../core/Version.h"
#include "../core/SettingsStore.h"
#include "../core/Hardware.h"
#include "../charts/Chart.h"
#include "../charts/CustomLevels.h"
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
enum class MenuPage : byte { Splash, Main, Songs, Settings, Credits, Results, Leaderboard, NameEntry, Levels, LevelSources, LevelRecording, LevelReview, LevelDelete, LevelMessage, LevelPlay };
static MenuPage menuPage = MenuPage::Splash;
static byte mainSelection = 0, songSelection = 0, settingsSelection = 0;
static int8_t menuInput = -1;
static constexpr byte NEW_LEVEL_ID = SONG_COUNT + CUSTOM_LEVEL_SLOTS;
static byte levelRows[NEW_LEVEL_ID + 1] = {};
static byte levelRowCount = 0, levelSelection = 0, levelPlaySelection = 0;
static byte levelSource = 0, levelSourceSelection = 0, levelSlot = 0;
static byte levelSourceRows[CUSTOM_AUDIO_SOURCES] = {};
static byte levelSourceCount = 0;
static byte missingSourceMask[(CUSTOM_AUDIO_SOURCES + 7) / 8] = {};
static bool sourceMissing(byte source) {
    return missingSourceMask[source / 8] & (1U << (source % 8));
}
static void markSourceMissing(byte source) {
    missingSourceMask[source / 8] |= (1U << (source % 8));
}
// Fallback for the user's currently installed 0001..0006 files if the count
// command is unsupported on this clone. Counts assume contiguous MP3 names.
static int sdTrackCount = 6;
enum class RecordPhase : byte { Idle, Waiting, Live };
static RecordPhase recordPhase = RecordPhase::Idle;
static unsigned long recordCommandAt = 0, recordAudioAt = 0, recordUIAt = 0, recordEndAt = 0;
static bool recordStopRequested = false, recordEndPending = false, recordCapped = false;
static bool recordStartPending = false, recordActionArmed = false, recordFileError = false;
static unsigned long recordStartAt = 0;
static constexpr unsigned long RECORD_START_STABLE_MS = 120;
static constexpr unsigned long RECORD_START_TIMEOUT_MS = 6000;
static constexpr unsigned long RECORD_END_STABLE_MS = 750;
static constexpr unsigned long RECORD_ACTION_ARM_MS = 300;
// Custom playback uses the same audio stability rules as Record Mode.
static bool customPlayStartPending = false, customPlayActionArmed = false;
static unsigned long customPlayStartAt = 0, customPlayArmAt = 0;
static unsigned long customPlayEndAt = 0;
static bool customAudioCut = false;

static byte menuVolume = 20;
static bool menuMuted = false;
static bool menuMusicEnabled = true;
static constexpr uint16_t MENU_MUSIC_TRACK = 1000; // /MP3/1000.mp3, reserved on this SD
enum class MenuMusicPhase : byte { Idle, Clearing, Waiting, Playing, Retry };
static MenuMusicPhase menuMusicPhase = MenuMusicPhase::Idle;
static unsigned long menuMusicAt = 0, menuMusicHighAt = 0;
static bool menuMusicHigh = false;
static bool menuMusicBootDelay = true;
static unsigned long menuSplashShownAt = 0;
static constexpr unsigned long MENU_MUSIC_BOOT_DELAY_MS = 3000UL;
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
// Equal-timestamp chord notes are independent lane judgments. A single button
// can mark only one note; the unpressed lane remains pending and can MISS.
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
            queueHitFeedback(lane, HitFeedback::Miss);
        }
        if (hardcoreMode) failHardcore(otherLane ? F("WRONG LANE") : F("EMPTY PRESS"));
        return;
    }

    markJudged(best);
    const bool perfectHit = abs(bestError) <= PERFECT_WINDOW;
    queueHitFeedback(lane, perfectHit ? HitFeedback::Perfect : HitFeedback::Good);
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
    // All rounds and recordings use the same release guard and stronger debounce.
    const bool activeRound = starting || playing;
    const unsigned long actionDebounce = (recordPhase != RecordPhase::Idle || activeRound) ? 60UL : DEBOUNCE;
    if (activeRound && !customPlayActionArmed && value == HIGH && actionStable == HIGH &&
        now - actionLastChange >= 100UL && now - customPlayArmAt >= RECORD_ACTION_ARM_MS)
        customPlayActionArmed = true;
    if (recordPhase != RecordPhase::Idle && !recordActionArmed &&
        value == HIGH && actionStable == HIGH && now - actionLastChange >= 100UL &&
        now - recordCommandAt >= RECORD_ACTION_ARM_MS) recordActionArmed = true;
    if (value != actionStable && now - actionLastChange >= actionDebounce) {
        actionStable = value;
        if (value == LOW) {
            if (recordPhase != RecordPhase::Idle) {
                if (recordActionArmed) recordStopRequested = true;
            } else if (playing || starting) {
                if (customPlayActionArmed) {
                    Serial.println(F("PLAY STOP: ACTION"));
                    stopRequested = true;
                }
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

                if (recordPhase == RecordPhase::Live) {
                    if (digitalRead(busyPin) == LOW && now - lastChange[i] <= now - recordAudioAt)
                        appendCustomTap(levelSourceTime(levelSource, lastChange[i] - recordAudioAt), i + 1);
                } else if (playing &&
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
            queueHitFeedback(note.lane, HitFeedback::Miss);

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

// One DFPlayer output: menu music owns audio only while navigating menus.
static bool menuMusicPage() {
    switch (menuPage) {
        case MenuPage::Splash: case MenuPage::Main: case MenuPage::Songs: case MenuPage::Settings:
        case MenuPage::Leaderboard: case MenuPage::Levels: case MenuPage::LevelSources:
        case MenuPage::LevelPlay: case MenuPage::LevelReview: case MenuPage::LevelDelete:
        case MenuPage::LevelMessage: return true;
        default: return false;
    }
}
static bool stopMenuMusic() {
    const bool active = menuMusicPhase == MenuMusicPhase::Waiting ||
                        menuMusicPhase == MenuMusicPhase::Playing ||
                        menuMusicPhase == MenuMusicPhase::Clearing;
    menuMusicPhase = MenuMusicPhase::Idle;
    menuMusicHigh = false;
    if (active) player.stop();
    return active;
}
// BUSY can lag a stop command. Confirm stable idle before another audio
// owner starts so a lingering menu track cannot be mistaken for game audio.
static bool stopMenuForPlayback() {
    const bool stopped = stopMenuMusic();
    if (!stopped && digitalRead(busyPin) == HIGH) return true;
    if (!stopped) player.stop(); // residual gameplay/auto-advanced track
    const unsigned long began = millis();
    unsigned long highAt = began;
    bool high = false;
    while (millis() - began < 1500UL) {
        const unsigned long now = millis();
        if (digitalRead(busyPin) == HIGH) {
            if (!high) { high = true; highAt = now; }
            if (now - highAt >= 120UL) return true;
        } else high = false;
        delay(1);
    }
    Serial.println(F("MENU AUDIO HANDOFF TIMEOUT"));
    return false;
}
static void requestMenuMusic() {
    for (byte i = 0; i < 8 && player.available(); ++i) {
        player.readType(); player.read();
    }
    menuMusicPhase = MenuMusicPhase::Waiting;
    menuMusicHigh = false;
    menuMusicAt = millis();
    player.playMp3Folder(MENU_MUSIC_TRACK);
}
static void tickMenuMusic() {
    if (!menuMusicEnabled || menuMuted || !menuVolume || !menuMusicPage() ||
        playing || starting || recordPhase != RecordPhase::Idle) {
        stopMenuMusic();
        return;
    }
    const unsigned long now = millis();
    if (menuMusicBootDelay) {
        if (now - menuSplashShownAt < MENU_MUSIC_BOOT_DELAY_MS) return;
        menuMusicBootDelay = false;
    }
    const bool busy = digitalRead(busyPin) == LOW;
    if (menuMusicPhase == MenuMusicPhase::Idle) {
        if (!busy) requestMenuMusic();
        else {
            // A previous owner/auto-advanced track must not block menu audio.
            player.stop();
            menuMusicPhase = MenuMusicPhase::Clearing;
            menuMusicAt = millis();
            menuMusicHigh = false;
            Serial.println(F("MENU MUSIC: CLEARING UNEXPECTED AUDIO"));
        }
        return;
    }
    if (menuMusicPhase == MenuMusicPhase::Clearing) {
        if (!busy) {
            if (!menuMusicHigh) { menuMusicHigh = true; menuMusicHighAt = now; }
            if (now - menuMusicHighAt >= 120UL) { requestMenuMusic(); return; }
        } else menuMusicHigh = false;
        if (now - menuMusicAt >= 1500UL) {
            // One bounded stop retry; do not issue STOP every loop.
            player.stop();
            menuMusicAt = millis();
            menuMusicHigh = false;
            Serial.println(F("MENU MUSIC: WAITING FOR AUDIO IDLE"));
        }
        return;
    }
    if (menuMusicPhase == MenuMusicPhase::Retry) {
        if (!busy && now - menuMusicAt >= 10000UL) requestMenuMusic();
        return;
    }
    bool finished = false, missing = false;
    if (player.available()) {
        const uint8_t type = player.readType();
        const uint16_t detail = player.read();
        finished = type == DFPlayerPlayFinished;
        missing = type == DFPlayerError && (detail == FileIndexOut || detail == FileMismatch);
    }
    if (missing || (menuMusicPhase == MenuMusicPhase::Waiting && !busy &&
                    now - menuMusicAt >= 6000UL)) {
        player.stop();
        menuMusicPhase = MenuMusicPhase::Retry;
        menuMusicAt = millis();
        Serial.println(F("MENU MUSIC UNAVAILABLE - MP3/1000.mp3"));
        return;
    }
    if (menuMusicPhase == MenuMusicPhase::Waiting) {
        if (busy) { menuMusicPhase = MenuMusicPhase::Playing; menuMusicAt = now; }
        return;
    }
    if (finished && now - menuMusicAt >= 500UL) {
        requestMenuMusic();
    } else if (!busy) {
        if (!menuMusicHigh) { menuMusicHigh = true; menuMusicHighAt = now; }
        if (now - menuMusicHighAt >= 250UL) requestMenuMusic();
    } else menuMusicHigh = false;
}

static void openSplash() {
    menuPage = MenuPage::Splash;
    mainSelection = 0;
    showSplash();
}

static void openMainMenu() {
    if (isCustomChart()) selectSong(selectedSong);
    menuPage = MenuPage::Main;
    showMenu(mainSelection);
}

static void openSongMenu() {
    if (isCustomChart()) selectSong(selectedSong);
    menuPage = MenuPage::Songs;
    songSelection = 0;
    showSongMenu(songSelection);
}

static void openLevels(bool reset = false) {
    if (isCustomChart()) selectSong(selectedSong);
    levelRowCount = 0;
    for (byte i = 0; i < SONG_COUNT; ++i) levelRows[levelRowCount++] = i;
    for (byte slot = 0; slot < CUSTOM_LEVEL_SLOTS; ++slot) {
        CustomLevelInfo info;
        if (customLevelInfo(slot, info)) levelRows[levelRowCount++] = SONG_COUNT + slot;
    }
    levelRows[levelRowCount++] = NEW_LEVEL_ID;
    if (reset) levelSelection = 0;
    if (levelSelection >= levelRowCount) levelSelection = levelRowCount - 1;
    menuPage = MenuPage::Levels;
    showLevelList(levelSelection, levelRows, levelRowCount);
}
static void openLevelMessage(const __FlashStringHelper* message) {
    menuPage = MenuPage::LevelMessage;
    showLevelMessage(message);
}
static void refreshAvailableLevelSources() {
    // Avoid stale playback/stop replies being interpreted as the count reply.
    for (byte i = 0; i < 8 && player.available(); ++i) {
        player.readType();
        player.read();
    }
    const int reported = player.readFileCounts();
    if (reported >= 0) {
        // The user's installed 1000.mp3 is one reserved menu track, not a
        // sequential playable 0001..0255 source (even when menu music is OFF).
        const int playableCount = reported > 0 ? reported - 1 : 0;
        if (playableCount != sdTrackCount) memset(missingSourceMask, 0, sizeof(missingSourceMask));
        sdTrackCount = playableCount;
    }
    Serial.print(F("SD FILE COUNT: ")); Serial.println(reported);
    levelSourceCount = 0;
    for (byte row = 0; row < CUSTOM_AUDIO_SOURCES; ++row) {
        const byte source = levelSourceAtRow(row);
        // Only offer installed numbered audio; base charts are unaffected.
        // Never remap persisted source IDs.
        if (levelSourceTrack(source) <= sdTrackCount && !sourceMissing(source))
            levelSourceRows[levelSourceCount++] = source;
    }
}
static void openLevelSources() {
    CustomLevelInfo info;
    for (byte slot = 0; slot < CUSTOM_LEVEL_SLOTS; ++slot) {
        if (!customLevelInfo(slot, info)) {
            levelSlot = slot;
            refreshAvailableLevelSources();
            if (!levelSourceCount) {
                openLevelMessage(F("NO SD TRACKS FOUND"));
                return;
            }
            levelSourceSelection = 0;
            levelSource = levelSourceRows[0];
            menuPage = MenuPage::LevelSources;
            showLevelSources(levelSourceSelection, levelSourceRows, levelSourceCount);
            return;
        }
    }
    openLevelMessage(F("LEVELS FULL - DELETE A CUSTOM"));
}
static void startLevelRecording() {
    if (menuMuted || !menuVolume) {
        openLevelMessage(F("CHECK SOUND / VOLUME"));
        return;
    }
    if (!stopMenuForPlayback()) {
        openLevelMessage(F("AUDIO BUSY - TRY AGAIN"));
        return;
    }
    beginCustomRecording(levelSource, levelSourceFirst(levelSource));
    recordCapped = false;
    recordStopRequested = false;
    recordEndPending = false;
    recordStartPending = false;
    recordActionArmed = false;
    recordFileError = false;
    stopRequested = false;
    startRequested = false;
    menuPage = MenuPage::LevelRecording;
    showLevelRecording(levelSource, customFirstNote().lane);
    allowStart = false;
    // Discard stale replies (e.g. completion of the prior track) before playback.
    for (byte i = 0; i < 8 && player.available(); ++i) {
        player.readType();
        player.read();
    }
    recordPhase = RecordPhase::Waiting;
    recordCommandAt = millis();
    Serial.print(F("RECORD REQUEST: MP3/"));
    Serial.print(levelSourceTrack(levelSource));
    Serial.print(F(" first_ms="));
    Serial.println(customFirstNote().timestamp);
    player.playMp3Folder(levelSourceTrack(levelSource));
}
static void finishLevelRecording(bool capped) {
    recordPhase = RecordPhase::Idle;
    recordStopRequested = false;
    stopRequested = false;
    startRequested = false;
    recordCapped = capped;
    player.stop();
    Serial.print(F("RECORD REVIEW notes="));
    Serial.println(customNoteCount());
    menuPage = MenuPage::LevelReview;
    showLevelReview(customNoteCount(), recordCapped, false);
}
static void leaveFailedRecording(const __FlashStringHelper* message) {
    recordPhase = RecordPhase::Idle;
    recordStopRequested = stopRequested = startRequested = false;
    recordStartPending = recordEndPending = false;
    player.stop();
    Serial.print(F("RECORD ERROR: "));
    Serial.println(message);
    openLevelMessage(message);
}

static void tickLevelRecording() {
    const unsigned long now = millis();
    const bool busy = digitalRead(busyPin) == LOW;
    if (recordStopRequested || stopRequested) {
        Serial.println(recordStopRequested ? F("RECORD STOP: ACTION") : F("RECORD STOP: SERIAL"));
        if (recordPhase == RecordPhase::Live && customNoteCount() > 1) {
            setCustomRecordingEnd(levelSourceTime(levelSource, now - recordAudioAt));
            finishLevelRecording(false);
        }
        else {
            recordPhase = RecordPhase::Idle;
            recordStopRequested = stopRequested = false;
            player.stop();
            openLevels();
        }
        return;
    }
    if (recordPhase == RecordPhase::Waiting) {
        if (player.available()) {
            const uint8_t type = player.readType();
            const uint16_t detail = player.read();
            Serial.print(F("DFPLAYER REPLY type=")); Serial.print(type);
            Serial.print(F(" detail=")); Serial.println(detail);
            if (type == DFPlayerError && (detail == FileIndexOut || detail == FileMismatch))
                recordFileError = true;
        }
        // DFPlayer may briefly assert BUSY while opening a file. Require a
        // sustained LOW before arming recording, but retain the first LOW time
        // as the playback clock origin so confirmation adds no timing offset.
        if (busy) {
            if (!recordStartPending) { recordStartPending = true; recordStartAt = now; }
            if (now - recordStartAt >= RECORD_START_STABLE_MS) {
                recordAudioAt = recordStartAt;
                recordPhase = RecordPhase::Live;
                recordUIAt = now;
                recordEndPending = false;
                Serial.println(F("RECORD AUDIO CONFIRMED"));
                refreshLevelRecording(levelSourceTime(levelSource, now - recordAudioAt),
                                      customFirstNote().timestamp, customNoteCount());
                return;
            }
        } else recordStartPending = false;
        if (now - recordCommandAt >= RECORD_START_TIMEOUT_MS) {
            // A confirmed missing filename stays hidden until the SD count
            // changes or the Arduino restarts. No EEPROM changes.
            if (recordFileError)
                markSourceMissing(levelSource);
            leaveFailedRecording(recordFileError ? F("CHECK MP3 FILE NUMBER") : F("MP3 NOT FOUND / AUDIO ERROR"));
        }
        return;
    }
    const unsigned long time = levelSourceTime(levelSource, now - recordAudioAt);
    const unsigned long first = customFirstNote().timestamp;
    if (customRecordingFull() || (time > first && time - first >= 16383UL * CUSTOM_TICK_MS)) {
        Serial.println(F("RECORD STOP: LIMIT"));
        setCustomRecordingEnd(time);
        finishLevelRecording(true);
        return;
    }
    // A HIGH pulse is not a song ending. Accept only a sustained idle state.
    if (!busy) {
        if (!recordEndPending) { recordEndPending = true; recordEndAt = now; }
        if (now - recordEndAt >= RECORD_END_STABLE_MS) {
            const unsigned long lastAudioTime = levelSourceTime(levelSource, recordEndAt - recordAudioAt);
            if (lastAudioTime < first) {
                leaveFailedRecording(F("AUDIO STOPPED TOO EARLY"));
            } else {
                Serial.println(F("RECORD STOP: AUDIO ENDED"));
                finishLevelRecording(false);
            }
            return;
        }
    } else recordEndPending = false;
    if (now - recordUIAt >= 50UL) {
        recordUIAt = now;
        refreshLevelRecording(time, first, customNoteCount());
    }
}
static void openSettingsMenu() {
    menuPage = MenuPage::Settings;
    showSettings(menuVolume, menuMuted, menuMusicEnabled, settingsSelection);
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
    if (!saveSettings({menuVolume, menuMuted, menuMusicEnabled})) Serial.println(F("SETTINGS SAVE FAILED"));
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
                mainSelection = (mainSelection + (input == 2 ? 1 : 4)) % 5;
                refreshMainMenu(mainSelection, previous);
            } else if (input == 0) {
                if (mainSelection == 0) openSongMenu();
                else if (mainSelection == 1) openLevels(true);
                else if (mainSelection == 2) openLeaderboardMenu(selectedSong, hardcoreMode);
                else if (mainSelection == 3) { settingsSelection = 0; openSettingsMenu(); }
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
        case MenuPage::Levels:
            if (input == 4) openMainMenu();
            else if (input == 1 || input == 2) {
                const byte previous = levelSelection;
                levelSelection = (levelSelection + (input == 2 ? 1 : levelRowCount - 1)) % levelRowCount;
                refreshLevelList(levelSelection, previous, levelRows);
            } else if (input == 0) {
                const byte id = levelRows[levelSelection];
                if (id == NEW_LEVEL_ID) openLevelSources();
                else {
                    if (id < SONG_COUNT) selectSong(id);
                    else if (!selectCustomSong(id - SONG_COUNT)) {
                        openLevelMessage(F("CUSTOM LEVEL UNAVAILABLE"));
                        break;
                    }
                    levelPlaySelection = 0;
                    menuPage = MenuPage::LevelPlay;
                    showLevelPlay(levelPlaySelection);
                }
            } else if (input == 3) {
                const byte id = levelRows[levelSelection];
                if (id >= SONG_COUNT && id < NEW_LEVEL_ID) {
                    levelSlot = id - SONG_COUNT;
                    menuPage = MenuPage::LevelDelete;
                    showLevelDelete(levelSlot);
                }
            }
            break;
        case MenuPage::LevelSources:
            if (input == 4) openLevels();
            else if (input == 1 || input == 2) {
                const byte previous = levelSourceSelection;
                levelSourceSelection = (levelSourceSelection + (input == 2 ? 1 : levelSourceCount - 1)) % levelSourceCount;
                levelSource = levelSourceRows[levelSourceSelection];
                refreshLevelSources(levelSourceSelection, previous, levelSourceRows, levelSourceCount);
            } else if (input == 0) startLevelRecording();
            break;
        case MenuPage::LevelRecording:
            break;
        case MenuPage::LevelReview:
            if (input == 4) openLevels();
            else if (input == 0 && customNoteCount() > 1) {
                if (saveCustomLevel(levelSlot)) openLevels();
                else showLevelReview(customNoteCount(), recordCapped, true);
            }
            break;
        case MenuPage::LevelDelete:
            if (input == 4) openLevels();
            else if (input == 0) {
                if (deleteCustomLevel(levelSlot)) openLevels();
                else openLevelMessage(F("LEVEL DELETE FAILED"));
            }
            break;
        case MenuPage::LevelMessage:
            if (input == 4) openLevels();
            break;
        case MenuPage::LevelPlay:
            if (input == 4) openLevels();
            else if (input == 1 || input == 2) {
                levelPlaySelection = 1 - levelPlaySelection;
                showLevelPlay(levelPlaySelection);
            } else if (input == 0 || input == 3) {
                if (levelPlaySelection == 0) {
                    hardcoreMode = !hardcoreMode;
                    showLevelPlay(levelPlaySelection);
                } else if (input == 0) startRequested = true;
            }
            break;
        case MenuPage::Settings:
            if (input == 4) {
                if (!saveSettings({menuVolume, menuMuted, menuMusicEnabled})) Serial.println(F("SETTINGS SAVE FAILED"));
                openMainMenu();
            } else if (input == 1 || input == 2) {
                byte previous = settingsSelection;
                settingsSelection = (settingsSelection + (input == 2 ? 1 : 3)) % 4;
                refreshSettingsVolume(menuVolume, menuMuted, menuMusicEnabled, settingsSelection, previous);
            } else if (input == 0 || input == 3) {
                if (settingsSelection == 0) {
                    const byte previous = menuVolume;
                    if (input == 0 && menuVolume > 0) menuVolume--;
                    if (input == 3 && menuVolume < 30) menuVolume++;
                    if (menuVolume != previous && !menuMuted) player.volume(menuVolume);
                } else if (settingsSelection == 1) {
                    menuMuted = !menuMuted;
                    player.volume(menuMuted ? 0 : menuVolume);
                } else if (settingsSelection == 2) {
                    menuMusicEnabled = !menuMusicEnabled;
                    if (!menuMusicEnabled) stopMenuMusic();
                } else if (input == 0) {
                    const bool audioReady = stopMenuForPlayback();
                    menuPage = MenuPage::Credits;
                    showCredits(audioReady && !menuMuted && menuVolume > 0);
                    break;
                }
                refreshSettingsVolume(menuVolume, menuMuted, menuMusicEnabled, settingsSelection, settingsSelection);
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
                // Yellow advances the cursor; green moves to the previous letter.
                nameIndex = (nameIndex + (input == 3 ? 1 : NAME_LENGTH - 1)) % NAME_LENGTH;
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
    player.stop(); // release DFPlayer even if firmware already auto-advanced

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
    Serial.print(F("Grade: ")); Serial.println(resultCompleted ? accuracyGrade(accuracyHundredths(accuracy)) : '-');
    resultAccuracy = accuracy;
    resultHitRate = rate;
    recordPending = false;
    pendingRank = NO_RANK;
    if (resultCompleted && score > 0 && !isCustomChart()) {
        pendingEntry = {};
        pendingEntry.score = score;
        pendingEntry.accuracy100 = accuracyHundredths(accuracy);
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
    menuMusicEnabled = saved.menuMusic;
    player.volume(menuMuted ? 0 : menuVolume);
    openSplash();
    // Start the delay after the title screen has actually finished drawing.
    menuSplashShownAt = millis();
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
            Serial.println(F("PLAY STOP: SERIAL"));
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
    finishGame(false);
    return true;
}

// Main game loop
void updateGame() {

    readSerialCommands();
    if (recordPhase != RecordPhase::Idle) {
        startRequested = false;
        pollButtons();
        pollActionButton();
        tickLevelRecording();
        return;
    }
    pollActionButton();
    if (handleStopRequest()) return;

    pollButtons();
    if (handleStopRequest()) return;

    if (menuInput >= 0) {
        const byte input = menuInput;
        menuInput = -1;
        handleMenuInput(input);
    }
    if (recordPhase != RecordPhase::Idle) return;
    if (menuPage == MenuPage::Credits) {
        if (updateCredits()) leaveCredits();
        return;
    }
    tickRecordNotice();

    if (startRequested) {
        startRequested = false;

        if (allowStart && !playing && !starting &&
            (menuPage == MenuPage::Main || menuPage == MenuPage::Songs || menuPage == MenuPage::LevelPlay) &&
            stopMenuForPlayback()) {

            // Set the starting state before rendering the new screen.
            allowStart = false;
            showingResults = false;
            starting = true;
            customPlayStartPending = false;
            customPlayActionArmed = false;
            customAudioCut = false;
            customPlayEndAt = isCustomChart() ? customPlaybackEnd() : 0;
            customPlayArmAt = millis();
            if (isCustomChart()) {
                Serial.print(F("CUSTOM PLAY: track=")); Serial.print(songTrack());
                Serial.print(F(" notes=")); Serial.print(noteCount);
                Serial.print(F(" first_ms=")); Serial.print(readNote(0).timestamp);
                Serial.print(F(" last_ms=")); Serial.println(readNote(noteCount - 1).timestamp);
                Serial.print(F("CUSTOM PLAY END MS=")); Serial.println(customPlayEndAt);
            }
            resetGame();

            preRoll = true;
            drawCountdown(3);
            lastCountdown = 3;
            preRollStart = millis();
            for (byte i = 0; i < 4; i++) lastFrame[i] = preRollStart;
            renderLaneIndex = 0;
        }
    }

    if (!playing && !starting) {
        tickMenuMusic();
        return;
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
        // Stale menu/STOP completion packets cannot belong to the next game.
        for (byte i = 0; i < 8 && player.available(); ++i) {
            player.readType(); player.read();
        }
        commandTime = millis();
        Serial.print(F("PLAY REQUEST: MP3/")); Serial.println(songTrack());
        // Address /MP3/NNNN.mp3 by track number, not FAT copy order.
        player.playMp3Folder(songTrack());
        now = millis();
    }

    bool busy = digitalRead(busyPin) == LOW;

    // Base and custom rounds require a stable BUSY LOW, anchored to the
    // first LOW rather than delaying the rhythm clock by the confirmation time.
    if (starting && !preRoll) {
        bool confirmed = false;
        if (player.available()) {
            const uint8_t type = player.readType();
            const uint16_t detail = player.read();
            Serial.print(F("PLAY DFPLAYER type=")); Serial.print(type);
            Serial.print(F(" detail=")); Serial.println(detail);
        }
        if (busy) {
            if (!customPlayStartPending) { customPlayStartPending = true; customPlayStartAt = now; }
            confirmed = now - customPlayStartAt >= RECORD_START_STABLE_MS;
        } else customPlayStartPending = false;
        if (confirmed) {
            songStartTime = customPlayStartAt;
            starting = false;
            playing = true;
            endPending = false;
            resetPerfWindow(now);
            lastHudUpdate = now;
            for (byte i = 0; i < 4; i++) lastFrame[i] = now;
            Serial.println(F("PLAY AUDIO CONFIRMED"));
        } else if (now - commandTime >= RECORD_START_TIMEOUT_MS) {
            starting = false;
            preRoll = false;
            player.stop();
            if (isCustomChart()) openLevelMessage(F("MP3 NOT FOUND / AUDIO ERROR"));
            else openMainMenu();
            Serial.println(F("PLAY ERROR: AUDIO START TIMEOUT"));
        }
    }
    pollButtons();
    if (handleStopRequest()) return;

    if (!playing) return;

    now = millis();

    checkMisses(songTimeAt(now));
    if (handleStopRequest()) return;

    // Manual/capped chart endings are successful round completions, not
    // aborted games. Stop the audio at the saved time and allow any final
    // note's judgment window to resolve before showing results.
    if (isCustomChart() && customPlayEndAt && songTimeAt(now) >= customPlayEndAt) {
        if (!customAudioCut) {
            customAudioCut = true;
            player.stop();
            Serial.println(F("CUSTOM PLAY STOP: RECORDED END"));
        }
        if (firstPending >= noteCount) {
            finishGame(true);
            return;
        }
    }

    // A finish packet after all judgments also catches modules that auto-advance
    // without holding BUSY HIGH long enough; stale early packets are ignored.
    if (player.available()) {
        const uint8_t type = player.readType();
        const uint16_t detail = player.read();
        if (type == DFPlayerPlayFinished && firstPending >= noteCount && !customAudioCut) {
            Serial.print(F("PLAY STOP: FINISHED PACKET ")); Serial.println(detail);
            finishGame(true);
            return;
        }
    }
    // Read BUSY again after button/judgment work; do not use a stale sample.
    busy = digitalRead(busyPin) == LOW;
    // End-of-song detection
    if (!busy && !customAudioCut) {

        if (!endPending) {

            endPending = true;
            endSince = now;
        }

        // Short HIGH pulses are ignored for all gameplay.
        const unsigned long endWait = RECORD_END_STABLE_MS;
        if (now - endSince >= endWait) {
            const unsigned long audioEnd = songTimeAt(endSince);
            Serial.print(F("PLAY STOP: BUSY idle, elapsed=")); Serial.println(audioEnd);
            if (audioEnd < readNote(0).timestamp) {
                Serial.println(F("PLAY ERROR: AUDIO STOPPED TOO EARLY"));
                if (isCustomChart()) {
                    playing = false;
                    starting = false;
                    preRoll = false;
                    endPending = false;
                    player.stop();
                    openLevelMessage(F("AUDIO STOPPED TOO EARLY"));
                } else finishGame(false);
                return;
            }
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











