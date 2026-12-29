#include <DFRobotDFPlayerMini.h>

DFRobotDFPlayerMini player;

// Hardware settings
const byte buttonPins[4] = {3, 2, 18, 19};
const byte busyPin = 22;

// Gameplay settings
const int PERFECT_WINDOW = 50;
const int GOOD_WINDOW = 150;
const int DEBOUNCE = 10;
const int PREVIEW_TIME = 500;

// Synchronization calibration
const unsigned long anchor = 8895;
const float clockScale = 1.012;

struct Note {
    unsigned long timestamp;
    byte lane;
};

const Note chart[] = {
    {8895, 1}, {9645, 2}, {10395, 3},
    {11145, 4}, {11895, 3}, {12645, 2},
    {13405, 1}, {14895, 2}, {15645, 3},
    {16405, 4}, {17155, 3}, {17905, 2},
    {18645, 1}, {19405, 2}, {20895, 3},
    {21645, 4}, {22405, 3}, {23145, 2},
    {23905, 1}, {24645, 2}, {25405, 3},
    {26895, 4}, {27645, 3}, {28405, 2},
    {29145, 1}, {29905, 2}, {30645, 3},
    {31405, 4}, {32905, 3}, {33645, 2},
    {34395, 1}, {35145, 2}, {35895, 3},
    {36645, 4}, {37405, 3}, {38905, 2},
    {39645, 1}, {40405, 2}, {41155, 3},
    {41905, 4}, {42645, 3}, {43405, 2},
    {44905, 1}, {45645, 2}, {46395, 3},
    {47145, 4}, {47905, 3}, {48645, 2},
    {49405, 1}, {50905, 2}, {51645, 3},
    {52405, 4}, {53155, 3}, {53905, 2},
    {54645, 1}, {55405, 2}, {56895, 3},
    {57645, 4}, {58405, 3}, {59145, 2},
    {59905, 1}, {60645, 2}, {61405, 3},
    {62905, 4}, {63645, 3}, {64405, 2},
    {65155, 1}, {65905, 2}, {66645, 3},
    {67405, 4}, {68905, 3}, {69645, 2},
    {70395, 1}, {71145, 2}, {71905, 3},
    {72645, 4}, {73405, 3}, {74905, 2},
    {75645, 1}, {76405, 2}, {77155, 3},
    {77905, 4}, {78645, 3}, {79405, 2},
    {80895, 1}, {81645, 2}, {82405, 3},
    {83155, 4}, {83905, 3}, {84645, 2},
    {85405, 1}, {86895, 2}, {87645, 3},
    {88405, 4}, {89155, 3}, {89905, 2},
    {90645, 1}, {91405, 2}, {92905, 3}
};

const int noteCount = sizeof(chart) / sizeof(chart[0]);

// Button states
bool lastReading[4] = {HIGH, HIGH, HIGH, HIGH};
bool stableState[4] = {HIGH, HIGH, HIGH, HIGH};

unsigned long lastChange[4] = {0};

// Game state
unsigned long songStartTime = 0;
unsigned long commandTime = 0;

int nextNote = 0;
int nextPreview = 0;

bool starting = false;
bool playing = false;

// Score variables
unsigned long score = 0;

int combo = 0;
int maxCombo = 0;

int perfectCount = 0;
int goodCount = 0;
int missCount = 0;
int wrongLaneCount = 0;


// Calculate accuracy
float getAccuracy() {

    int judgedNotes = perfectCount + goodCount + missCount;

    if (judgedNotes == 0) return 0.0;

    return 100.0 * score / (100.0 * judgedNotes);
}


// Reset game statistics
void resetScore() {

    score = 0;
    combo = 0;
    maxCombo = 0;

    perfectCount = 0;
    goodCount = 0;
    missCount = 0;
    wrongLaneCount = 0;
}


// Print current score
void printStatus() {

    Serial.print(" | Score: ");
    Serial.print(score);

    Serial.print(" | Combo: ");
    Serial.print(combo);

    Serial.print(" | Accuracy: ");
    Serial.print(getAccuracy(), 1);

    Serial.println("%");
}


// Print final results
void printResults(bool completed) {

    Serial.println();
    Serial.println("==============================");
    Serial.println("    QUADBEAT - GAME RESULTS");
    Serial.println("==============================");

    Serial.print("Status: ");
    Serial.println(completed ? "COMPLETED" : "INCOMPLETE");

    Serial.print("Total notes: ");
    Serial.println(noteCount);

    Serial.print("Judged notes: ");
    Serial.println(perfectCount + goodCount + missCount);

    Serial.print("Perfect: ");
    Serial.println(perfectCount);

    Serial.print("Good: ");
    Serial.println(goodCount);

    Serial.print("Miss: ");
    Serial.println(missCount);

    Serial.print("Wrong Lane: ");
    Serial.println(wrongLaneCount);

    Serial.print("Max Combo: ");
    Serial.println(maxCombo);

    Serial.print("Final Score: ");
    Serial.println(score);

    Serial.print("Accuracy: ");
    Serial.print(getAccuracy(), 2);
    Serial.println("%");

    Serial.println("==============================");
}


// Calibrated game clock
unsigned long getSongTime(unsigned long time) {

    unsigned long elapsed = time - songStartTime;

    if (elapsed > anchor) {

        return anchor +
            (unsigned long)((elapsed - anchor) * clockScale);
    }

    return elapsed;
}


// Evaluate player input
void checkHit(byte lane, unsigned long pressTime) {

    if (nextNote >= noteCount) return;

    long error = (long)pressTime -
                 (long)chart[nextNote].timestamp;

    if (error < -GOOD_WINDOW) {
        Serial.println("TOO EARLY");
        return;
    }

    if (error > GOOD_WINDOW) {
        Serial.println("TOO LATE");
        return;
    }

    if (lane != chart[nextNote].lane) {

        wrongLaneCount++;
        combo = 0;

        Serial.print("WRONG LANE | Expected: ");
        Serial.print(chart[nextNote].lane);

        Serial.print(" | Pressed: ");
        Serial.println(lane);

        return;
    }


    // Score calculation
    if (abs(error) <= PERFECT_WINDOW) {

        perfectCount++;
        score += 100;

        Serial.print("PERFECT");

    } else {

        goodCount++;
        score += 50;

        Serial.print("GOOD");
    }

    combo++;

    if (combo > maxCombo) {
        maxCombo = combo;
    }

    Serial.print(" | Lane: ");
    Serial.print(lane);

    Serial.print(" | Error: ");
    Serial.print(error);
    Serial.print(" ms");

    printStatus();

    nextNote++;
}


// Initialize hardware
void setup() {

    Serial.begin(9600);
    Serial2.begin(9600);

    pinMode(busyPin, INPUT);

    for (byte i = 0; i < 4; i++) {

        pinMode(buttonPins[i], INPUT_PULLUP);

        lastReading[i] = digitalRead(buttonPins[i]);
        stableState[i] = lastReading[i];
    }

    delay(2000);

    if (!player.begin(Serial2)) {

        Serial.println("DFPlayer hatasi!");

        while (true);
    }

    player.volume(15);

    Serial.println("QUADBEAT - SCORE ENGINE HAZIR");
    Serial.println("s = Baslat");
    Serial.println("x = Durdur");
}


// Main game loop
void loop() {

    // Serial commands
    if (Serial.available()) {

        char command = Serial.read();

        if (command == 's' && !playing && !starting &&
            digitalRead(busyPin) == HIGH) {

            resetScore();

            nextNote = 0;
            nextPreview = 0;

            starting = true;
            commandTime = millis();

            player.play(1);
        }

        if (command == 'x' && (playing || starting)) {

            playing = false;
            starting = false;

            player.stop();

            Serial.println("Oyun durduruldu.");

            printResults(nextNote == noteCount);
        }
    }


    unsigned long now = millis();
    bool busy = digitalRead(busyPin) == LOW;


    // Synchronization
    if (starting && busy) {

        songStartTime = now;

        starting = false;
        playing = true;

        Serial.println("OYUN BASLADI!");
    }

    if (starting && now - commandTime >= 3000) {

        starting = false;

        Serial.println("Baslatma hatasi!");
    }


    // Button debouncing
    for (byte i = 0; i < 4; i++) {

        bool reading = digitalRead(buttonPins[i]);

        if (reading != lastReading[i]) {

            lastChange[i] = now;
            lastReading[i] = reading;
        }

        if (now - lastChange[i] >= DEBOUNCE &&
            reading != stableState[i]) {

            stableState[i] = reading;

            if (stableState[i] == LOW && playing &&
                now - lastChange[i] <= now - songStartTime) {

                checkHit(i + 1, getSongTime(lastChange[i]));
            }
        }
    }


    if (playing) {

        unsigned long songTime = getSongTime(now);


        // Preview upcoming notes
        while (nextPreview < noteCount &&
               songTime + PREVIEW_TIME >=
               chart[nextPreview].timestamp) {

            if (nextPreview >= nextNote) {

                Serial.print("NEXT NOTE: Lane ");
                Serial.println(chart[nextPreview].lane);
            }

            nextPreview++;
        }


        // Miss detection
        while (nextNote < noteCount &&
               songTime > chart[nextNote].timestamp +
               GOOD_WINDOW + DEBOUNCE + 2) {

            missCount++;
            combo = 0;

            Serial.print("MISS | Lane: ");
            Serial.print(chart[nextNote].lane);

            printStatus();

            nextNote++;
        }


        // End of game
        if (!busy) {

            playing = false;

            Serial.println("OYUN BITTI!");

            printResults(nextNote == noteCount);
        }
    }
}