# QuadBeat — Arduino-Based 4-Lane Rhythm Game

QuadBeat is an EE321 embedded systems project combining Arduino Mega firmware, real-time music synchronization, a four-lane TFT rhythm game and MATLAB-based automatic note-chart generation.

**Current version: v1.7.1 — Level Creator, grades and hit feedback** · Development build; hardware regression pending.

## Features

- Four debounced lane inputs plus a dedicated action button and falling notes on a 240×320 SPI TFT.
- DFPlayer Mini playback, BUSY-based song clock, and per-track calibration.
- Four-song carousel, three-second countdown, score, combo multiplier, hit rate, accuracy and results.
- Normal and Hardcore modes, per-song and per-mode top-three leaderboards, optional six-letter names, persisted settings and credits roll.
- Perfect, Good and Miss judgments with lightweight colored lane feedback; nonblocking performance diagnostics.
- Levels menu: two EEPROM-backed user chart slots, on-device recording, playback and deletion; numbered SD sources.
- Accuracy-based M/S/A/B/C/D/F grades and beveled badges for results and past leaderboard entries.
- Optional menu music from reserved MP3/1000.mp3, delayed on boot, independently configurable.
- MATLAB spectral-flux onset detection, phrase-aware lane assignment, and PROGMEM chart storage.

## Song catalog

| SD file | Track | Notes | Clock scale |
| --- | --- | ---: | ---: |
| `MP3/0001.mp3` | Twinkle Twinkle Little Star (tutorial) | 99 | 1.012 |
| `MP3/0002.mp3` | The Amazing Digital Circus | 93 | 1.008 |
| `MP3/0003.mp3` | Rat Dance | 101 | 1.004 |
| `MP3/0004.mp3` | Super Mario | 288 | 1.012 |

These gameplay charts correspond to the owner's specific test recordings, not arbitrary recordings of each composition. Audio is not distributed. Optional tracks include Giorno's Theme (0005.mp3) and Home (0006.mp3, also used for credits). Add your own menu track as `MP3/1000.mp3`. Keep this reserved file installed even when menu music is OFF; Record Mode subtracts it from the total audio count. Keep other playable numbers sequential (0001..0255). Use audio you have the right to use; generate new charts for different recordings. New-track timing corrections are provisional until measured on hardware.

## Repository structure

| Directory | Purpose |
| --- | --- |
| [firmware/QUADBEAT/](firmware/QUADBEAT/) | Current Arduino sketch |
| [src/game/](firmware/QUADBEAT/src/game/) | Timing, hit detection and scoring |
| [src/ui/](firmware/QUADBEAT/src/ui/) | Menus and TFT rendering |
| [src/core/](firmware/QUADBEAT/src/core/) | Hardware and configuration |
| [src/charts/](firmware/QUADBEAT/src/charts/) | Song catalog and PROGMEM headers |
| [matlab/](matlab/) | Audio analysis and chart generation |
| [charts/](charts/) | Active gameplay chart CSVs |
| [hardware/](hardware/) | Prototype pin assignments |
| [tests/](tests/) | Validation and regression checklist |

## Getting started

1. Open `firmware/QUADBEAT/QUADBEAT.ino` in Arduino IDE with the whole `src/` directory intact.
2. Select Arduino Mega 2560; install Adafruit GFX, Adafruit ILI9341 and DFRobotDFPlayerMini.
3. Prepare a FAT32 microSD card with the matching authorized recordings in the `MP3` folder, numbered as listed above.
4. Follow [hardware/README.md](hardware/README.md) for pin assignments and verify voltage interfacing before upload.
5. Press any button on the splash screen. In the main menu, Red/Blue navigate and Green selects. In Play, Red/Blue select a field, Green/Yellow browse songs or toggle the mode; Green starts when START GAME is selected. ACTION returns. In Settings, Red/Blue navigate and Green/Yellow adjust; ACTION saves and returns. In Leaderboard, Red/Blue select a song and Green toggles the mode. In name entry, Green/Yellow move between slots, Red/Blue change the character, ACTION saves. Blank names become ANONYM. Serial Monitor (9600 baud) accepts start and stop.

In Levels, Red/Blue navigate, Green selects, Yellow deletes only custom charts after confirmation, and ACTION returns. NEW LEVEL opens the SD source list; Green records and ACTION ends recording. Green saves the chart explicitly; ACTION discards. Default volume is 20/30; volume, mute and MENU MUSIC persist in EEPROM. See the [MATLAB workflow](matlab/README.md) for generating charts.

## Roadmap

- [x] Input, playback, timing and recording prototype
- [x] MATLAB chart generation and phrase matching
- [x] Hit detection, scoring, TFT game, menus and modular architecture
- [x] Multi-song selection, countdown and song-specific calibration infrastructure
- [ ] Complete synchronization and performance regression
- [x] Combo multiplier
- [x] Settings, volume controls and mute
- [x] Hardcore mode
- [x] High scores, leaderboard and EEPROM settings
- [x] Credits roll and optional credits audio
- [x] Simultaneous notes (Mario chords), user-created levels and persistent grade display
- [x] Optional menu music and lane judgment feedback
- [ ] Enclosure, power reliability and full hardware regression

See [CHANGELOG.md](CHANGELOG.md) for release history.

MIT — see [LICENSE](LICENSE). Third-party recordings are not included or licensed by this project.

