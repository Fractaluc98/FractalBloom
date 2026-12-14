# FractalBloom

Reaction-diffusion additive synth by **Fractaluc** (VST3 for Windows and macOS, AU for macOS).

A Gray–Scott reaction-diffusion field lives on the harmonic axis: cell *i* of the field sets the level of partial *i*.
Notes (or incoming audio) plant seeds, the chemistry grows, wanders and decays, so the sound keeps evolving while you hold a note.
A slow **memory layer** remembers where the field was alive and where the input wrote into it, and bends future growth towards those places.

Since v0.2 the default **Morphogen** engine is built on the open *Spectral Morphogenesis* reference core by
Vasily Psykovsky (MIT License, see `THIRD_PARTY_NOTICES.md`): 47 harmonic indices, a stretched 5-octave voice map
(SPREAD), per-partial release (RING), regime table (Waves, Spots, Coral, Amorphous, Frozen, Life), per-sample field
scheduler (SPEED = 2–24 updates/ms), transient deposition (ONSET) and harmonic-selective input detectors.
FractalBloom adds MIDI play with 8 voices, the memory layer, drift, LFOs, macros, tempo pulse, presets and its own UI.
The v0.1 engine is still available as **Harmonic**.

## Signal flow

```
MIDI / audio input ──WRITE──► memory layer ◄──MEMORY── chemistry
        │                          │ bias
        ▼                          ▼
  Gray–Scott field over harmonic index (MORPH, GROWTH, SPEED, DIFFUSION, DRIFT, GRAVITY, SEED)
        ▼
  additive partial bank per voice (TILT, BOND, BUZZ, PARTIALS, UNISON, WIDTH, NOISE, ADSR)
        ▼
  DRIVE ► PLATE (REVERB, SIZE) ► MAIN
```

## Simple view

**LIFE**, **BRIGHT**, **SPACE**, **CHAOS** – four macros that move several detail controls at once (centre = neutral).
**Engine** – Morphogen (default) or Harmonic. **Pulse** – re-excites the field on 1/16 … 2 bars, in time with the host.
**DICE** – random sound within musical limits. **DETAILS** – shows every control.
Presets: 70 factory presets, plus *Save Preset…* / *User* (stored in `Documents/Fractaluc/FractalBloom/Presets`).

## Controls

| Section | Control | What it does |
|---|---|---|
| Pad | **Morph** (X) | walks the reaction through its regimes: Pulse, Waves, Spots, Coral, Maze |
| Pad | **Growth** (Y) | fragile, sparse spots (bottom) up to a dense, saturated field (top) |
| Field | Speed | how fast the chemistry evolves |
| Field | Diffusion | width of the grown patterns |
| Field | Drift | slow wandering of the patterns along the spectrum |
| Field | Gravity | the pattern slowly sinks towards low partials |
| Field | Seed | how strongly every note plants a seed |
| Field | Freeze | stops the chemistry, the current spectrum stays |
| Field | Fade | (Morphogen) decay rate of the reaction |
| Field | Onset | (Morphogen) how quickly notes and input hits are delivered into the field |
| Tone | Spread | (Morphogen) curve of the 5-octave voice map |
| Tone | Ring | (Morphogen) release of each partial, 8 ms … 1.5 s |
| Memory | Write | how strongly the audio input writes into field and memory |
| Memory | Memory | how strongly the chemistry writes itself into the memory |
| Memory | Mode | **MIDI**: play notes. **Audio**: a voice on *Root* opens whenever audio comes in |
| Memory | Root | pitch of the audio-mode voice and reference for the input analysis |
| Tone | Tilt | dark ↔ bright spectral slope |
| Tone | Bond | bell-like, inharmonic (left) ↔ locked to integer harmonics (right) |
| Tone | Buzz | per-partial self-FM: pure sine → reed → buzz |
| Tone | Partials | 8 … 128 partials |
| Voice | ADSR, Unison, Detune, Width, Noise | the usual |
| FX | Drive, Reverb, Size | soft saturation and a plate reverb |

**Modulation:** drag *LFO 1* or *LFO 2* (the coloured pill) onto any knob or onto the pad.
Alt + drag on a knob changes the depth of the last LFO dropped on it, right-click shows the modulation menu.

**Knobs:** drag up/down, Shift = fine, double-click or Ctrl/Cmd-click = default, mouse wheel works everywhere.

**Audio input:** the plugin has an optional stereo input (side-chain). Route audio into it and turn up *Write*.
In *Audio* mode the plugin plays by itself whenever audio comes in.

## Build

Requires CMake ≥ 3.22 and a C++17 compiler. JUCE 8.0.4 is downloaded automatically.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

GitHub Actions builds macOS (universal, VST3 + AU) and Windows (VST3) on every push, validates the VST3 with
pluginval (strictness 5) and uploads the zipped plugins as build artifacts.
