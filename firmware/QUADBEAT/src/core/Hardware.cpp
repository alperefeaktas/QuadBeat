#include "Hardware.h"
#include "Config.h"

DFRobotDFPlayerMini player;
Adafruit_ILI9341 tft(-1, TFT_DC, -1);

// TFT open-drain control
void pullLow(byte pin) {
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
}

void releasePin(byte pin) {
    digitalWrite(pin, LOW);
    pinMode(pin, INPUT);
}
