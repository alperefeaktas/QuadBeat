#include "Chart.h"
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
constexpr int MAX_NOTES = larger(larger(COUNT_1, COUNT_2), larger(COUNT_3, COUNT_4));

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

byte selectedSong = 0;
int noteCount = COUNT_1;

void selectSong(byte index) {
    if (index >= SONG_COUNT) return;
    selectedSong = index;
    memcpy_P(&active, songs + index, sizeof(active));
    noteCount = active.count;
    clearJudgments();
}

Note readNote(int index) {
    Note note;
    memcpy_P(&note, active.chart + index, sizeof(Note));
    return note;
}

void clearJudgments() { memset(judgedBits, 0, sizeof(judgedBits)); }
bool isJudged(int index) { return (judgedBits[index >> 3] & (1 << (index & 7))) != 0; }
void markJudged(int index) { judgedBits[index >> 3] |= (1 << (index & 7)); }

uint16_t songTrack() { return active.track; }
const __FlashStringHelper* songTitle() {
    return reinterpret_cast<const __FlashStringHelper*>(active.title);
}
const __FlashStringHelper* songTitle(byte index) {
    if (index >= SONG_COUNT) return F("");
    Song item;
    memcpy_P(&item, songs + index, sizeof(item));
    return reinterpret_cast<const __FlashStringHelper*>(item.title);
}
uint16_t songClockScale() { return active.clockScale; }
unsigned long songClockAnchor() { return active.clockAnchor; }
