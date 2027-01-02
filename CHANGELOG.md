# QuadBeat — Release Notes

Follow the development of QuadBeat from its first recording prototype to its playable rhythm game. Each entry documents a development milestone. Version numbers were assigned retrospectively; local builds are not GitHub release tags. The early v1.0.x versions are subsystem tests.

## v1.7.1 - Lightweight hit feedback (local test)

- Green/yellow/red inset outline for PERFECT/GOOD/MISS or wrong lane, 120 ms; permanent lane border remains intact.
- Queue on judgment, render only state changes after the moving-note transaction, with 92 pixels per outline. Same-color repeats extend timer, no full redraw or blocking animation.
- Existing PERF timing includes the added drawing. Actual FPS impact and hardware visibility remain unverified; model and regressions passed. No scoring, chart or storage changes.

## v1.7.0 - Grade system and Level Creator update (local test)

- Introduce accuracy-based grades M (100%), S (95+), A (90+), B (75+), C (60+), D (30+), F (below 30%). Grade thresholds use existing recorded hundredths.
- Beveled color-coded badges on completed result screens and every occupied leaderboard row, including historical scores. Incomplete/failed rounds show a neutral dash; empty records show no grade.
- Existing leaderboard records, ranking, score rules, charts, settings and EEPROM layouts are preserved; no migration/write needed to display old grades.
- Includes 1.6.x local improvements: level creation, persistent custom charts, numbered SD source selection, menu music, Mario chords, rendering repair and audio handoff. Current firmware/credits version 1.7.0. Independent model/regression tests passed; hardware/AVR verification and publishing pending.

## v1.6.25 - Game/menu audio handoff fixes (local test)

- Explicitly stop DFPlayer on game result and clear unexpected audio when entering the menu, instead of waiting indefinitely for BUSY HIGH. Confirm idle before changing audio ownership.
- Apply stable BUSY confirmation and end debounce to all rounds, preserve the first LOW clock anchor, and guard ACTION release with stronger debounce for all games. Recognize finished packet after all notes are judged.
- Serial diagnostics distinguish play request, confirmed audio, ACTION/serial stop, early audio loss, BUSY idle and completion packets. Exact physical cause not yet confirmed.
- Independent audio transition and prior regression models passed; hardware and AVR testing pending.

## v1.6.24 - Menu music and 3-second startup delay (local test)

- Play user-provided MP3/1000.mp3 in the title screen/navigation menus, with a 3-second delay after the initial title screen is drawn. Loop by replaying the numbered file on completion, with BUSY and timeout handling.
- Settings adds MENU MUSIC ON/OFF, Green/Yellow toggle, persisted independently of global SOUND and VOLUME. Credits, game and recording take exclusive audio ownership after a bounded idle handoff.
- Exclude the one reserved menu file from Record Mode's reported SD count. Keep 1000.mp3 installed even if disabled. Other playable files remain sequential.
- Settings schema 2 reads legacy schema 1, maintains 10-byte slot size and EEPROM addresses. Older firmware does not interpret newly written schema 2 settings; no leaderboard or chart changes.
- Independent settings, delay, audio ownership and regression models passed; actual Arduino/DFPlayer verification pending.

## v1.6.23 - Mario two-lane chords (local test)

- Add 20 simultaneous second-lane notes at isolated existing Mario timestamps (at least 500 ms from previous and next note). Original 268 notes unchanged; chart now has 288 individual note judgments.
- Opposite-hand lane pairs 1+3 and 2+4. Existing hit engine judges each lane independently; a missed chord lane is a MISS and fails Hardcore. Timing tolerance unchanged.
- Existing score records retained; Mario scores across the chart change are not directly comparable. Other charts and EEPROM layout unchanged. Independent chord/judgment model passed; hardware and AVR verification pending.

## v1.6.22 - Incremental gameplay display repair (local test)

- Resend four rows per lane update regardless of cached state to recover from occasional dropped SPI drawing commands. All gameplay note pixels are covered every 59 lane renders without a full-screen refresh.
- Existing dirty rendering, bounded bursts, button polling, 2 MHz SPI configuration, charts and EEPROM remain unchanged.
- Independent model tests cover lost draws/erases and 1,000 changing frames. Actual display performance and hardware diagnosis remain unverified.

## v1.6.21 - Automatic numbered SD source list (local test)

- NEW LEVEL queries the SD audio count, supports sequential tracks 0001..0255, and paginates the numbered list (seven rows per page). No firmware edit needed for later sequential tracks. Track 0005 becomes recordable without restoring its base chart.
- DFPlayer exposes total audio count, not actual filenames; contiguous numbering in MP3/ is required. Failed queries retain last good count (initial fallback six); confirmed missing file errors hide the source until count changes or reboot.
- Existing saved source IDs, EEPROM layout, built-in charts, Play titles and leaderboards preserved. Credits version updated.
- Independent storage/startup/cutoff/menu checks passed; AVR compile and hardware verification pending.

## v1.6.20 - Saved manual recording ending (local test)

- Manual stop (ACTION/Serial) and capped recordings save an explicit end timestamp at 20 ms resolution. Stop audio at that timestamp on playback, resolve final judgment, then display normal completion. Natural recordings still run to the audio end.
- Schema 2 retains the same 512-byte slot and 251-note capacity. Existing schema-1 charts remain readable; legacy playback ends 200 ms after the last note because exact original cutoff was not stored. Past scores/settings and built-in charts unchanged. New schema-2 recordings require v1.6.20+.
- Independent schema/cutoff/guard checks passed (test_custom_cutoff.py). Actual DFPlayer/Arduino playback verification pending.

## v1.6.19 - Custom playback stability (local test)

- Apply record-mode BUSY confirmation to custom gameplay, retaining the first LOW timestamp. Ignore short HIGH pulses; report missing or prematurely stopped audio. Stronger ACTION debounce and release guard for custom rounds.
- Serial diagnostics expose custom track, notes, first/last timestamps, DFPlayer replies and stop reasons. No EEPROM changes, custom chart deletion or built-in timing changes.
- Independent storage/startup/playback guard checks passed. Physical playback and AVR build verification pending.

## v1.6.18 - Record startup and SD source fixes (local test)

- Confirm DFPlayer BUSY LOW for 120 ms, preserve initial LOW clock anchor, wait up to six seconds for playback; ignore short HIGH pulses and require 750 ms of idle to finish. Report audio stopping before first note as an error. Record ACTION has stable release/longer debounce.
- SD track 0006 is selectable for recording alongside 0007 and 0008; credits use of 0006 unchanged. Existing persisted source IDs unchanged, no EEPROM erase or chart changes.
- Serial output includes DFPlayer replies and record stop reasons. Missing/incompatible files still require physical SD verification.
- Independent startup and storage tests passed; physical testing, AVR compile and publishing pending.

## v1.6.17 - Levels and Record Mode (local test)

- Levels shows four immutable built-in charts, existing custom charts and NEW LEVEL at the bottom. Select with Red/Blue and Green; custom-only delete requires Yellow then explicit confirmation.
- Record against one of four existing songs or user-supplied MP3/0007.mp3 and MP3/0008.mp3. Original first note is fixed for built-ins; new audio has a fixed green note at 3000 ms after BUSY. Recording screen shows first-note countdown and tap count.
- Two checksummed 512-byte custom level slots at EEPROM 0..1023, up to 251 notes each (first + 250 taps). Remaining bytes, prior scores, settings, all existing charts and pin assignments preserved. 20 ms quantization, max 327.66 s after first.
- Explicit save/discard, deletion confirmation, missing-audio and full-space messages, playback in Normal/Hardcore; custom records excluded from built-in leaderboards.
- Independent Python model/guard checks passed (see test_custom_levels.py). AVR compiler blocked by Windows DLL relocation; physical testing and publishing pending.

## v1.6.16 - Name-entry navigation (local test)

- Green moves to the previous name slot; Yellow moves to the next. Updated the TFT control labels and shared version header.
- Other controls and existing EEPROM records unchanged; hardware test pending.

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

