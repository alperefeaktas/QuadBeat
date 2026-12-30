#include "Chart.h"
#include "songs/song_0001_chart.h"
#include <avr/pgmspace.h>

const int noteCount = sizeof(song_0001_chart) / sizeof(song_0001_chart[0]);

Note chart[noteCount];
bool judged[noteCount];

// Load the fixed MATLAB chart instead of generating random lanes.
void buildEasyChart() {
    for (int i = 0; i < noteCount; i++) {
        chart[i].timestamp = pgm_read_dword(&song_0001_chart[i].timestamp);
        chart[i].lane = pgm_read_byte(&song_0001_chart[i].lane);
    }
}
