#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <DFRobotDFPlayerMini.h>

extern DFRobotDFPlayerMini player;
extern Adafruit_ILI9341 tft;

void pullLow(byte pin);
void releasePin(byte pin);