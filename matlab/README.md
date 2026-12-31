# MATLAB

`onset_detection.m` uses spectral flux, repeated-phrase matching and four-lane optimization. The default minimum onset gap is 50 ms, configurable via `minGapSeconds` (0 disables the filter). Closely spaced peaks may still be duplicate detections.

1. Open MATLAB (developed with R2025a) and change to the `matlab/` directory.
2. Run `onset_detection` and select an authorized audio file, or set `QUADBEAT_AUDIO` to its path.
3. Default output is `Charts/V1.4.0_Gap50ms` relative to the project root; override with `QUADBEAT_OUTPUT_DIR` if desired.
4. Inspect onset plots and statistics, validate actual rhythm, and review repeated phrases.
5. For an updated track, export with its numbered filename and review/copy the header into `firmware/QUADBEAT/src/charts/songs/`. Register added songs in `Chart.cpp` and update `SONG_COUNT` if needed.
6. Rebuild and calibrate against the physical playback clock. Do not assume the time scale transfers across recordings.

No audio recordings are distributed.
