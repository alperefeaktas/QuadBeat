# Tests

Historical subsystem sketches are retained here. Open each test separately in a folder matching its sketch filename; do not compile all the separate `.ino` files as a single sketch.

## v1.3.2 validation

- The project owner confirmed the modular build works on the physical Arduino/TFT prototype.
- The 99-note CSV and firmware chart were compared and match exactly.
- Existing settings, timing and gameplay logic were retained in the refactor.
- Full electrical reliability, long-song drift and future multi-song regression tests remain pending.

## Regression checklist

- [ ] Check all four lane buttons, including rapid presses.
- [ ] Verify playback from the green button and `stop` via Serial Monitor.
- [ ] Verify Perfect, Good, Miss, score, combo and maximum combo.
- [ ] Check the results screen and return to menu.
- [ ] Measure early and late song synchronization.
- [ ] Confirm stable power and no intermittent connections.

These are recommended repeatable tests, not claims that every individual test was measured.

## v1.4.0 validation

- All active CSVs match firmware headers; no adjacent events under 100 ms remain after selected manual edits.
- Owner tested multi-song gameplay and observed approximately 20 ms residual Super Mario timing difference. Digital Circus and Rat Dance calibration still require confirmation.
- Performance counters available; capture dense-section FPS and max polling gap. Full timing and electrical regression pending.

## v1.6.15 regression checklist

- [ ] Compile the current sketch for Arduino Mega 2560 and upload.
- [ ] Verify all five buttons and every menu direction/action.
- [ ] Verify Normal and Hardcore results, combo multiplier, accuracy and hit rate.
- [ ] Save scores for each song and mode; test empty, short and six-letter names.
- [ ] Reboot and verify scores, settings and migration from earlier EEPROM records.
- [ ] Verify credits exit on button press, song completion and unavailable audio.

Name-entry and EEPROM migration logic simulations passed; full build validation could not complete in the local toolchain, and physical hardware testing remains pending.
