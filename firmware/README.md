# Firmware

Current build: **v1.7.1 - Level Creator, grades and hit feedback**.

Open [QUADBEAT/QUADBEAT.ino](QUADBEAT/QUADBEAT.ino) in Arduino IDE. The matching sketch folder and its recursive `src/` directory must stay together.

| Module | Responsibility |
| --- | --- |
| `src/game/GameEngine.cpp` | Clock, input debouncing, hit/miss detection, score, game state |
| `src/ui/Menus.cpp` | Splash, main menu, song/mode selection, settings, results and name entry |
| `src/ui/Credits.cpp` | Scrolling credits and optional soundtrack |
| `src/game/Leaderboard.cpp` | Persistent song/mode leaderboard and name migration |
| `src/game/ScoreRules.h` | Score multiplier, accuracy, hit rate and letter grades |
| `src/core/SettingsStore.cpp` | EEPROM settings persistence |
| `src/core/Version.h` | Single source of version for serial banner and credits |
| `src/ui/GameRenderer.cpp` | Falling notes, lanes, HUD and lightweight hit feedback |
| `src/ui/CoverArt.h` | Menu cover data |
| `src/core/Config.h` | Pins, hit windows, renderer parameters |
| `src/core/Hardware.cpp` | TFT and DFPlayer objects |
| `src/charts/Chart.cpp` | Load song data from PROGMEM |
| `src/charts/songs/` | Song-specific headers |

The current build uses four selectable charts and default volume 20/30 with persisted settings. The catalog stores per-track clock scales and anchors.


Two custom chart slots are stored separately from scores and settings; CustomLevels.cpp implements record/save/delete/playback. Menu music uses MP3/1000.mp3; SD source listing assumes other numbered tracks are contiguous.
