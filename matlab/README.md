# MATLAB

`onset_detection.m` analyzes audio using spectral flux, detects repeated phrases, and generates constrained four-lane note patterns. Similar phrases share lane patterns; the algorithm discourages excessive jumps and consecutive repetitions.

## Workflow

1. Open the script in MATLAB (developed with R2025a).
2. Run it and select your authorized MP3, WAV or FLAC file, or set the `QUADBEAT_AUDIO` environment variable.
3. Set the MATLAB Current Folder to the repository's `charts/` directory, or set `QUADBEAT_OUTPUT_DIR`.
4. Review the waveform, detected onsets, repeated-phrase diagnostics and exported CSV. Manually review false detections.
5. For the current track, copy the resulting `song_0001_chart.h` into `firmware/QUADBEAT/src/charts/songs/`, rebuild and validate the synchronization on hardware.

The filename determines the generated C++ identifier. New songs will require registration in the chart loader in a future multi-song update. Audio recordings are not included.
