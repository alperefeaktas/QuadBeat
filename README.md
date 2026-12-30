# QuadBeat — Arduino-Based 4-Lane Rhythm Game

QuadBeat is an EE321 embedded systems project combining Arduino Mega firmware, real-time music synchronization, a four-lane TFT rhythm game and MATLAB-based automatic note-chart generation.

**Current version: v1.3.2 — Modular Architecture** · Playable prototype confirmed on hardware.

## Features

- Four physical input lanes with debouncing
- DFPlayer Mini playback and BUSY-based, calibrated song clock
- Falling notes on a 240×320 TFT display
- Perfect, Good and Miss judgments; score, combo, maximum combo and accuracy
- Main menu, green-button start and return, and results screen
- MATLAB spectral-flux onset detection and repeated-phrase-aware lane assignment
- Separate song chart headers stored in flash (PROGMEM)

## Repository structure

| Directory | Purpose |
| --- | --- |
| [firmware/QUADBEAT/](firmware/QUADBEAT/) | Current Arduino sketch |
| [src/game/](firmware/QUADBEAT/src/game/) | Timing, hit detection, scoring and gameplay state |
| [src/ui/](firmware/QUADBEAT/src/ui/) | Menus, cover art and TFT rendering |
| [src/core/](firmware/QUADBEAT/src/core/) | Hardware objects and configuration |
| [src/charts/](firmware/QUADBEAT/src/charts/) | Chart loading, note type and song headers |
| [matlab/](matlab/) | Audio analysis and chart generation |
| [charts/](charts/) | Exported chart CSV data |
| [hardware/](hardware/) | Prototype hardware documentation |
| [tests/](tests/) | Historical subsystem sketches and validation notes |

## Getting started

1. Open `firmware/QUADBEAT/QUADBEAT.ino` in Arduino IDE; keep its entire `src/` directory alongside it.
2. Select Arduino Mega 2560 and install the Adafruit GFX, Adafruit ILI9341 and DFRobotDFPlayerMini libraries.
3. Prepare a FAT32 microSD card with the matching, authorized test audio `0001.mp3`. Audio is not included; the existing chart corresponds to the project's specific recording, not an arbitrary recording of the song.
4. Follow the prototype pin assignments and safe voltage interfacing in [hardware/README.md](hardware/README.md), then compile and upload.
5. Press the green button to play. Press green again after results to return to the menu. Serial Monitor at 9600 baud accepts `start` and `stop`.

For another recording, use the [MATLAB workflow](matlab/README.md) to generate a matching chart and validate synchronization. The current game loads a single song.

## Roadmap

- [x] Button input and audio playback
- [x] Timing engine and manual recording prototype
- [x] Automated MATLAB chart generation and repeated-phrase matching
- [x] Hit detection, scoring and TFT gameplay
- [x] Main menu and results screen
- [x] Modular firmware architecture
- [ ] Multi-song selection (four songs: Easy, Medium, Hard, Impossible)
- [ ] Simultaneous notes for Impossible difficulty
- [ ] Settings menu, volume controls and mute
- [ ] Hardcore / survival mode
- [ ] Persistent high scores and settings with EEPROM
- [ ] Final enclosure, power distribution and reliability testing

## Version history

See [CHANGELOG.md](CHANGELOG.md) for additions, changes, technical updates and removals by version.

## License

MIT — see [LICENSE](LICENSE). Audio recordings are not distributed with the project.
