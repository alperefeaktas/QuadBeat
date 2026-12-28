# QuadBeat — Arduino-Based 4-Lane Rhythm Game

QuadBeat is an embedded rhythm game prototype for the EE321 project, built around an Arduino Mega and four input lanes. The goal is to synchronize player inputs with audio playback and automate beatmap generation using MATLAB.

## Project status

Work in progress. Button input, audio playback, timing and chart recording have been prototyped. Automated beatmap generation and display integration are planned.

## Repository structure

| Directory | Purpose |
| --- | --- |
| `firmware/` | Arduino sketches, input handling and game engine |
| `matlab/` | Audio analysis and beatmap generation tools |
| `hardware/` | Wiring diagrams, pin mappings and components |
| `tests/` | Test procedures, latency measurements and validation |

## Hardware

- Arduino Mega
- DFPlayer Mini and microSD card
- Four lane buttons and start/stop controls
- Speaker
- TFT display (planned)

## Development roadmap

- [x] Prototype audio playback and button input
- [x] Prototype timing and chart recording
- [ ] Develop MATLAB beatmap generation
- [ ] Validate timing and integrate scoring
- [ ] Integrate display and finalize gameplay

## License

MIT — see `LICENSE`.
