#include "Chart.h"
#include "CustomLevels.h"
#include "songs/song_0001_chart.h"
#include "songs/song_0002_chart.h"
#include "songs/song_0003_chart.h"
#include "songs/song_0004_chart.h"
#include <avr/pgmspace.h>

constexpr int COUNT_1 = sizeof(song_0001_chart) / sizeof(Note);
constexpr int COUNT_2 = sizeof(song_0002_chart) / sizeof(Note);
constexpr int COUNT_3 = sizeof(song_0003_chart) / sizeof(Note);
constexpr int COUNT_4 = sizeof(song_0004_chart) / sizeof(Note);
constexpr int larger(int a, int b) { return a > b ? a : b; }
constexpr int MAX_NOTES = larger(larger(larger(COUNT_1, COUNT_2), larger(COUNT_3, COUNT_4)), CUSTOM_MAX_TAPS + 1);

struct Song {
    const Note* chart;
    const char* title;
    int count;
    uint16_t track;
    uint16_t clockScale;
    unsigned long clockAnchor;
};

static const char title1[] PROGMEM = "TWINKLE TWINKLE";
static const char title2[] PROGMEM = "DIGITAL CIRCUS";
static const char title3[] PROGMEM = "RAT DANCE";
static const char title4[] PROGMEM = "SUPER MARIO";
static const char titleSD[] PROGMEM = "SD TRACK";

// One catalog binds the MP3 file number, chart, display title and timing.
// Per-song clock scales and first-note anchors.
static const Song songs[] PROGMEM = {
    {song_0001_chart, title1, COUNT_1, 1, 1012, 8895UL},
    {song_0002_chart, title2, COUNT_2, 2, 1008, 1155UL},
    {song_0003_chart, title3, COUNT_3, 3, 1004, 1105UL},
    {song_0004_chart, title4, COUNT_4, 4, 1012, 1105UL},
};
static_assert(sizeof(songs) / sizeof(songs[0]) == SONG_COUNT, "Song count mismatch");
static Song active = {song_0001_chart, title1, COUNT_1, 1, 1012, 8895UL};
static byte judgedBits[(MAX_NOTES + 7) / 8] = {};
static bool activeCustom = false;

static Song sourceSong(byte source) {
    Song item;
    if (source < SONG_COUNT) {
        memcpy_P(&item, songs + source, sizeof(item));
        return item;
    }
    // IDs 4 and 5 were persisted in v1.6.17; preserve their filenames.
    if (source == 4) return {nullptr, titleSD, 0, 7, 1000, CUSTOM_FIRST_MS};
    if (source == 5) return {nullptr, titleSD, 0, 8, 1000, CUSTOM_FIRST_MS};
    if (source == 6) return {nullptr, titleSD, 0, 6, 1000, CUSTOM_FIRST_MS};
    if (source == 7) return {nullptr, titleSD, 0, 5, 1000, CUSTOM_FIRST_MS};
    return {nullptr, titleSD, 0, uint16_t(source + 1), 1000, CUSTOM_FIRST_MS};
}

byte levelSourceAtRow(byte row) {
    // Display SD tracks numerically without renumbering existing EEPROM sources.
    if (row < SONG_COUNT) return row;
    if (row == 4) return 7;
    if (row == 5) return 6;
    if (row == 6) return 4;
    if (row == 7) return 5;
    return row;
}
// RAM buffer is shared by callers; consume immediately (no heap allocation).
static char displayTitle[21];
static const char* formatTitle(const Song& item) {
    snprintf(displayTitle, sizeof(displayTitle), "%04u.mp3", (unsigned int)item.track);
    return displayTitle;
}
const char* levelSourceTitle(byte source) { return formatTitle(sourceSong(source)); }
uint16_t levelSourceTrack(byte source) { return sourceSong(source).track; }
Note levelSourceFirst(byte source) {
    if (source >= SONG_COUNT) return {CUSTOM_FIRST_MS, 1};
    Song item = sourceSong(source);
    Note note;
    memcpy_P(&note, item.chart, sizeof(note));
    return note;
}
unsigned long levelSourceTime(byte source, unsigned long elapsed) {
    Song item = sourceSong(source);
    if (elapsed <= item.clockAnchor) return elapsed;
    return elapsed + ((elapsed - item.clockAnchor) * (item.clockScale - 1000UL)) / 1000UL;
}
bool isCustomChart() { return activeCustom; }
bool selectCustomSong(byte slot) {
    if (!loadCustomLevel(slot)) return false;
    active = sourceSong(customSource());
    activeCustom = true;
    noteCount = customNoteCount();
    clearJudgments();
    return true;
}

byte selectedSong = 0;
int noteCount = COUNT_1;

void selectSong(byte index) {
    if (index >= SONG_COUNT) return;
    activeCustom = false;
    selectedSong = index;
    memcpy_P(&active, songs + index, sizeof(active));
    noteCount = active.count;
    clearJudgments();
}

Note readNote(int index) {
    if (activeCustom) return customNoteAt(index);
    Note note;
    memcpy_P(&note, active.chart + index, sizeof(Note));
    return note;
}

void clearJudgments() { memset(judgedBits, 0, sizeof(judgedBits)); }
bool isJudged(int index) { return (judgedBits[index >> 3] & (1 << (index & 7))) != 0; }
void markJudged(int index) { judgedBits[index >> 3] |= (1 << (index & 7)); }

uint16_t songTrack() { return active.track; }
const char* songTitle() {
    if (activeCustom) return formatTitle(active);
    strcpy_P(displayTitle, active.title);
    return displayTitle;
}
const __FlashStringHelper* songTitle(byte index) {
    if (index >= SONG_COUNT) return F("");
    Song item;
    memcpy_P(&item, songs + index, sizeof(item));
    return reinterpret_cast<const __FlashStringHelper*>(item.title);
}
uint16_t songClockScale() { return active.clockScale; }
unsigned long songClockAnchor() { return active.clockAnchor; }
