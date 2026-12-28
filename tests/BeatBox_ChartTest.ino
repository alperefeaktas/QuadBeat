#include <DFRobotDFPlayerMini.h>

DFRobotDFPlayerMini player;

const byte busyPin = 22;
const unsigned long ledDuration = 80;

struct Note {
    unsigned long timestamp;
    byte lane;
};

const Note chart[] = {
    {8895, 1},
    {9645, 2},
    {10395, 3},
    {11145, 4},
    {11895, 3},
    {12645, 2},
    {13405, 1},
    {14895, 2},
    {15645, 3},
    {16405, 4},
    {17155, 3},
    {17905, 2},
    {18645, 1},
    {19405, 2},
    {20895, 3},
    {21645, 4},
    {22405, 3},
    {23145, 2},
    {23905, 1},
    {24645, 2},
    {25405, 3},
    {26895, 4},
    {27645, 3},
    {28405, 2},
    {29145, 1},
    {29905, 2},
    {30645, 3},
    {31405, 4},
    {32905, 3},
    {33645, 2},
    {34395, 1},
    {35145, 2},
    {35895, 3},
    {36645, 4},
    {37405, 3},
    {38905, 2},
    {39645, 1},
    {40405, 2},
    {41155, 3},
    {41905, 4},
    {42645, 3},
    {43405, 2},
    {44905, 1},
    {45645, 2},
    {46395, 3},
    {47145, 4},
    {47905, 3},
    {48645, 2},
    {49405, 1},
    {50905, 2},
    {51645, 3},
    {52405, 4},
    {53155, 3},
    {53905, 2},
    {54645, 1},
    {55405, 2},
    {56895, 3},
    {57645, 4},
    {58405, 3},
    {59145, 2},
    {59905, 1},
    {60645, 2},
    {61405, 3},
    {62905, 4},
    {63645, 3},
    {64405, 2},
    {65155, 1},
    {65905, 2},
    {66645, 3},
    {67405, 4},
    {68905, 3},
    {69645, 2},
    {70395, 1},
    {71145, 2},
    {71905, 3},
    {72645, 4},
    {73405, 3},
    {74905, 2},
    {75645, 1},
    {76405, 2},
    {77155, 3},
    {77905, 4},
    {78645, 3},
    {79405, 2},
    {80895, 1},
    {81645, 2},
    {82405, 3},
    {83155, 4},
    {83905, 3},
    {84645, 2},
    {85405, 1},
    {86895, 2},
    {87645, 3},
    {88405, 4},
    {89155, 3},
    {89905, 2},
    {90645, 1},
    {91405, 2},
    {92905, 3},
};

const int noteCount = sizeof(chart) / sizeof(chart[0]);

int nextNote = 0;

unsigned long songStartTime = 0;
unsigned long commandTime = 0;
unsigned long ledStart = 0;

bool starting = false;
bool playing = false;
bool ledActive = false;

void setup() {
    Serial.begin(9600);
    Serial2.begin(9600);

    pinMode(busyPin, INPUT);
    pinMode(LED_BUILTIN, OUTPUT);

    digitalWrite(LED_BUILTIN, LOW);

    delay(2000);

    if (!player.begin(Serial2)) {
        Serial.println("DFPlayer hatasi!");
        while (true);
    }

    player.volume(15);

    Serial.println("SYNC TEST HAZIR");
    Serial.println("s = Baslat");
    Serial.println("x = Durdur");
}

void loop() {

    // Serial commands
    if (Serial.available()) {
        char command = Serial.read();

        if (command == 's' && !playing && !starting &&
            digitalRead(busyPin) == HIGH) {

            nextNote = 0;
            starting = true;
            commandTime = millis();

            player.play(1);
        }

        if (command == 'x') {
            player.stop();

            playing = false;
            starting = false;
            ledActive = false;

            digitalWrite(LED_BUILTIN, LOW);

            Serial.println("Oyun durduruldu.");
        }
    }

    // Detect playback start
    if (starting && digitalRead(busyPin) == LOW) {
        songStartTime = millis();
        starting = false;
        playing = true;

        Serial.println("OYUN BASLADI!");
    }

    if (starting && millis() - commandTime >= 3000) {
        starting = false;
        Serial.println("Baslatma hatasi!");
    }

    // Detect playback end
    if (playing && digitalRead(busyPin) == HIGH) {
        playing = false;
        Serial.println("Muzik bitti.");
    }

    // Note scheduler
    if (playing) {
        unsigned long elapsed = millis() - songStartTime;
unsigned long songTime = elapsed;

const unsigned long anchor = 8895;
const float clockScale = 1.012;

if (elapsed > anchor) {
    songTime = anchor +
        (unsigned long)((elapsed - anchor) * clockScale);
}

        while (nextNote < noteCount &&
               songTime >= chart[nextNote].timestamp) {

            digitalWrite(LED_BUILTIN, HIGH);

            ledStart = millis();
            ledActive = true;

            Serial.print("HIT! Kanal: ");
            Serial.print(chart[nextNote].lane);
            Serial.print(" | Zaman: ");
            Serial.println(songTime);

            nextNote++;
        }
    }

    // Non-blocking LED pulse
    if (ledActive && millis() - ledStart >= ledDuration) {
        digitalWrite(LED_BUILTIN, LOW);
        ledActive = false;
    }
}