#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

const byte TFT_CS = 49;
const byte TFT_DC = 48;
const byte TFT_RST = 47;

Adafruit_ILI9341 tft(-1, TFT_DC, -1);

// Display settings
const int LANE_COUNT = 4;
const int LANE_WIDTH = 60;

const int TOP_Y = 45;
const int HIT_Y = 280;

const int NOTE_WIDTH = 46;
const int NOTE_HEIGHT = 14;

const unsigned long TRAVEL_TIME = 2200;
const unsigned long FRAME_INTERVAL = 33;

const uint16_t BACKGROUND = 0x1082;

const uint16_t laneColors[4] = {
    ILI9341_GREEN,
    ILI9341_RED,
    ILI9341_YELLOW,
    ILI9341_BLUE
};

int previousY[4] = {-1, -1, -1, -1};

unsigned long startTime;
unsigned long lastFrame = 0;


// Open-drain control
void pullLow(byte pin) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
}

void releasePin(byte pin) {
    digitalWrite(pin, LOW);
    pinMode(pin, INPUT);
}


// Draw static game interface
void drawGameScreen() {

    tft.fillScreen(BACKGROUND);

    tft.setTextColor(ILI9341_WHITE);
    tft.setTextSize(2);
    tft.setCursor(65, 12);
    tft.print("QUADBEAT");

    for (byte i = 0; i < LANE_COUNT; i++) {

        int x = i * LANE_WIDTH;

        tft.drawRect(
            x, 35, LANE_WIDTH, 265,
            ILI9341_DARKGREY
        );

        // Hit zone
        tft.drawRect(
            x + 7, HIT_Y,
            NOTE_WIDTH, NOTE_HEIGHT,
            laneColors[i]
        );

        // Lane number
        tft.setTextColor(laneColors[i]);
        tft.setCursor(x + 24, 303);
        tft.print(i + 1);
    }

    tft.drawFastHLine(
        0, HIT_Y, 240, ILI9341_WHITE
    );
}


// Update moving note
void updateNote(byte lane, int y) {

    int x = lane * LANE_WIDTH + 7;
    int oldY = previousY[lane];

    if (oldY == y) return;

    if (oldY >= 0) {

        int movement = y - oldY;

        // Update only changed pixels
        if (movement > 0 && movement < NOTE_HEIGHT) {

            tft.fillRect(
                x, oldY,
                NOTE_WIDTH, movement,
                BACKGROUND
            );

            tft.fillRect(
                x, oldY + NOTE_HEIGHT,
                NOTE_WIDTH, movement,
                laneColors[lane]
            );

        } else {

            tft.fillRect(
                x, oldY,
                NOTE_WIDTH, NOTE_HEIGHT,
                BACKGROUND
            );

            tft.fillRect(
                x, y,
                NOTE_WIDTH, NOTE_HEIGHT,
                laneColors[lane]
            );
        }

    } else {

        tft.fillRect(
            x, y,
            NOTE_WIDTH, NOTE_HEIGHT,
            laneColors[lane]
        );
    }

    previousY[lane] = y;
}


void setup() {

    Serial.begin(9600);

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

    drawGameScreen();

    startTime = millis();

    Serial.println("QUADBEAT RENDER TEST");
}


void loop() {

    unsigned long now = millis();

    if (now - lastFrame < FRAME_INTERVAL) {
        return;
    }

    lastFrame = now;

    unsigned long elapsed = now - startTime;

    for (byte i = 0; i < LANE_COUNT; i++) {

        unsigned long offset = i * 450UL;

        if (elapsed < offset) continue;

        unsigned long phase =
            (elapsed - offset) % TRAVEL_TIME;

        int travelDistance =
            HIT_Y - NOTE_HEIGHT - TOP_Y;

        int y = TOP_Y +
            (phase * travelDistance) / TRAVEL_TIME;

        updateNote(i, y);
    }
}