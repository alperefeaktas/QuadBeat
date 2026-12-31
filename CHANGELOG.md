# QuadBeat — Release Notes

Follow the development of QuadBeat from its first recording prototype to its playable rhythm game. Each entry documents a development milestone. Version numbers were assigned retrospectively; local builds are not GitHub release tags. The early v1.0.x versions are subsystem tests.

## v1.4.0 — Multi-Song & Performance Update

*2026-12-31 · Hardware-tested development milestone; final regression pending*

### Added

- Four selectable tracks: tutorial, Digital Circus, Rat Dance, and Super Mario.
- Three-second countdown with falling-note pre-roll and song titles in gameplay.
- Per-track clock scale and anchor; independently adjustable synchronization.
- Runtime rendering and input-polling performance diagnostics over Serial Monitor.

### Changed

- Blue selects the next song, yellow the previous; physical lane order is green, red, blue, yellow.
- DFPlayer now addresses numbered files in `/MP3/` rather than relying on FAT copy order.
- Default test volume is 20/30; score, combo and accuracy rules are unchanged.
- MATLAB onset spacing is configurable (50 ms in this iteration), with close-onset statistics and separate output folders. Manual duplicate corrections preserve other chart events.

### Technical Changes

- Song catalog and 561 notes stored in PROGMEM; largest chart uses a 34-byte judgment bitmap.
- TFT SPI increased to 2 MHz; dirty-row writes are batched, HUD changes are drawn selectively, and debug game logs are nonblocking.
- Menu navigation redraws only the changed selection rows.
- Chart counts: 99 / 93 / 101 / 268. Clock scales: 1.012 / 1.008 / 1.004 / 1.012.
- Owner reported Super Mario's end timing within approximately 20 ms by observation after correction; formal timing measurements and full regression remain pending.

### Removed

- Tetris and Giorno's Theme from the active song catalog; local research/rollback copies retained.
- FAT-order playback dependence and provisional difficulty labels.
- Confirmed duplicate event in Super Mario and suspected close-onset duplicates in Digital Circus and Rat Dance.

### Known Issues / Next Steps

- Confirm Digital Circus and Rat Dance calibration, dense-section frame rate and electrical reliability.
- Combo multiplier, tutorial shortening, settings, persistent high scores and additional gameplay modes remain planned.

---

## v1.3.2 — Modular Architecture

*2026-12-31 · Published source — user-confirmed working on Arduino*

### Changes

- Split the firmware into the game engine, menu system, gameplay renderer, hardware/configuration, and song charts.
- Added a dedicated song-chart directory; the 99-note Easy chart is unchanged.
- The main sketch now contains only the setup and loop entry points.

### Technical Changes

- Arduino compiles the C++ modules under the sketch's `src/` directory.
- Updated MATLAB's phrase-aware chart generator and song-specific PROGMEM header export.
- Preserved game timing, scoring, input mapping, menu controls and default volume (15).
- Verified the 99 CSV timestamps and lanes against the firmware chart; hardware operation confirmed by the project owner.

### Removed

- Monolithic firmware layout and root-level chart header (relocated, not deleted).

---

## v1.3.1 — Modular Charts

*2026-12-30 · Local build — hardware verification pending*

The chart is now a separate module, making future songs easier to add.

### New Features

- Separate song-specific chart header; 99 notes retained.

### Changes

- Chart data moved out of the main sketch.

### Technical Changes

- MATLAB exports PROGMEM-compatible headers with a unique song identifier; the game clock and scoring are unchanged.

### Removed

- Inline chart definition in the main sketch (moved, not deleted).


---

## v1.3.0 — Rhythm Intelligence

*2026-12-30 · Local build — play-tested*

Repeated musical phrases now trigger matching lane patterns.

### New Features

- Spectral-fingerprint phrase recognition in MATLAB; consistent lane assignment for repeats.

### Changes

- Constrained lane patterns replace the random Easy chart.

### Technical Changes

- 99 note timestamps retained; lane balancing and penalties for extreme jumps or triple repetitions.

### Removed

- Arduino-side pseudo-random lane generation.


---

## v1.2.0 — Main Menu Update

*2026-12-29 · Local build*

A new cover, menu and results flow make the game playable without using the Serial Monitor as the primary control.

### New Features

- QuadBeat cover; green-button start and return; dedicated results screen.

### Changes

- Gameplay lanes appear only during play; score, combo and maximum combo HUD columns reorganized.

### Technical Changes

- Non-blocking serial command handling; stop command supported.

### Removed

- Requirement to start from the Serial Monitor.


---

## v1.1.0 — First Playable

*2026-12-29 · Repository milestone*

The independent hardware and gameplay systems come together in one playable prototype.

### New Features

- Integrated four-lane TFT display, DFPlayer audio, buttons, hit detection, scoring and HUD.

### Changes

- Timestamp-driven falling notes replace artificial renderer motion; constrained Easy lane generation.

### Technical Changes

- Incremental lane rendering and calibrated game clock (1.012 scale after the anchor).

### Removed

- Serial Monitor dependency for visual note previews.

[Related commit](https://github.com/alperefeaktas/QuadBeat/commit/bc1c9fc5f3bf70578236dc1805c0fdd80eda5acd).


---

## v1.0.4 — TFT Rendering

*2026-12-29 · Repository subsystem test*

Graphical gameplay is tested independently before integration.

### New Features

- Four-lane TFT and moving-note renderer tests.

### Changes

- Standalone validation of screen layout and lane motion.

### Technical Changes

- Test of the SPI display rendering path.

[Related commit](https://github.com/alperefeaktas/QuadBeat/commit/7d09a9eae8f05929148084a2cc290e2a95d6e8d5).


---

## v1.0.3 — Score Engine

*2026-12-29 · Repository subsystem test*

Player performance can now be measured across a song.

### New Features

- Score, combo, maximum combo, weighted accuracy and end-of-game statistics.

### Changes

- Judgment events update score and results.

### Technical Changes

- Serial reporting of live status and final statistics.

[Related commit](https://github.com/alperefeaktas/QuadBeat/commit/5115d8c73649225a71f2c1e3552a54f36f2ffd26).


---

## v1.0.2 — Hit Detection

*2026-12-29 · Repository subsystem test*

The four buttons now interact with chart timing.

### New Features

- Perfect, Good, Miss, Wrong Lane and Too Early feedback.

### Changes

- Chart playback becomes an interactive timing test.

### Technical Changes

- Debouncing; timing windows and signed timing error feedback.

[Related commit](https://github.com/alperefeaktas/QuadBeat/commit/5115d8c73649225a71f2c1e3552a54f36f2ffd26).


---

## v1.0.1 — Chart Playback

*2026-12-29 · Repository subsystem test*

Audio analysis can automatically produce a chart for synchronized playback.

### New Features

- MATLAB onset detection and automated chart generation; synchronized chart playback test.

### Changes

- Automated timestamp extraction supplements manual recording.

### Technical Changes

- DFPlayer BUSY signal anchors playback timing; chart clock calibration.

[Related commit](https://github.com/alperefeaktas/QuadBeat/commit/da30f57a8595494673d05f4617aa0fd41549411b).


---

## v1.0.0 — Record Mode

*2026-12-29 · Local subsystem prototype*

The initial recording prototype captures button presses in sync with music.

### New Features

- Four-lane manual chart recording with 500-note capacity; playback start and stop.

### Technical Changes

- Debounced input, BUSY-based song clock and timestamp/lane CSV-style serial output.


---

## Versioning and validation

- Minor versions mark major feature milestones; patch versions mark incremental improvements or refactoring.
- The latest development build is v1.6.15; v1.4.0 was a hardware-tested milestone. v1.3.1 was not independently hardware-tested.
- Historical local builds are documented for transparency. Milestone source is maintained in the repository; version headings are not GitHub release tags.
- Bug fixes will receive a dedicated section when verified; no historic fixes are invented.

