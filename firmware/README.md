# Firmware

Current build: **v1.3.2 — Modular Architecture**.

Open [QUADBEAT/QUADBEAT.ino](QUADBEAT/QUADBEAT.ino) in Arduino IDE. The matching sketch folder and its recursive `src/` directory must stay together.

| Module | Responsibility |
| --- | --- |
| `src/game/GameEngine.cpp` | Clock, input debouncing, hit/miss detection, score, game state |
| `src/ui/Menus.cpp` | Main menu and results |
| `src/ui/GameRenderer.cpp` | Falling notes, lanes and HUD |
| `src/ui/CoverArt.h` | Menu cover data |
| `src/core/Config.h` | Pins, hit windows, renderer parameters |
| `src/core/Hardware.cpp` | TFT and DFPlayer objects |
| `src/charts/Chart.cpp` | Load song data from PROGMEM |
| `src/charts/songs/` | Song-specific headers |

The current build uses four selectable charts and test volume 20. The catalog stores per-track clock scales and anchors.
