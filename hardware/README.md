# Hardware

## Current prototype

- Arduino Mega 2560
- Four lane push buttons and one action button
- DFPlayer Mini, FAT32 microSD card and 2 W / 8-ohm speaker
- 2.8-inch 240×320 SPI TFT (ILI9341-compatible)
- Breadboard, jumper wires and level/voltage interfacing for the TFT

## Firmware pin assignments

| Signal | Arduino Mega pin |
| --- | --- |
| Lane 1 / green | D3 |
| Lane 2 / red | D2 |
| Lane 3 / blue | D18 |
| Lane 4 / yellow | D19 |
| ACTION | D4 |
| DFPlayer BUSY | D22 |
| DFPlayer serial | Serial2 (TX2 D16, RX2 D17) |
| TFT CS | D49 |
| TFT DC | D48 |
| TFT RESET | D47 |
| TFT SPI MOSI / SCK | D51 / D52 |

Buttons use internal pull-ups and connect to ground when pressed. The TFT is initialized with hardware SPI; CS and RESET are controlled with open-drain-style GPIO behavior in the prototype. Check the exact display module's supply and logic-voltage specifications; do not connect 5 V logic directly to unprotected 3.3 V inputs. Retain the verified prototype voltage-level interface and common ground. This is a pin map, not a complete wiring schematic.

The permanent enclosure, power distribution design and full wiring schematic are still pending.

