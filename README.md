# Shimmers

A resonator you can strike, pluck and excite with your own sound: modal bars, sympathetic and inharmonic strings, an FM voice, and a hidden string synth, built on the open-source Rings DSP by Emilie Gillet.

**Play it in the browser:** https://raymalonemac.github.io/shimmers/

Two versions share the same DSP (`core/`):

| | Web app | Plugin |
|---|---|---|
| Where | Any browser, incl. iPhone / iPad Safari | AUM, Loopy Pro, GarageBand (AUv3), Mac and Windows DAWs (AU / VST3) |
| Play | On-screen keys, computer keys, MIDI in (Chrome / Edge), mic | MIDI from the host, audio in (music-effect build) |
| Source | `index.html` (built from `web/`) | `plugin/` (JUCE 8, CMake) |

## The panel

- **FREQUENCY / STRUCTURE / BRIGHTNESS / DAMPING / POSITION**: as on the module. Drag up/down, double-click to reset.
- **Small knobs (−/+)**: how much the built-in LFO moves the parameter above (the FREQUENCY one is vibrato). The CV jacks glow with the LFO.
- **Left button / icons**: polyphony 1, 2 or 4.
- **Right button / icons**: resonator model. Bonus models (FM voice, quantized sympathetic strings, string + reverb) blink; tap an icon twice to reach them. **String synth**: web side panel, or hold the right button in the plugin.
- **Jacks**: STRUM strikes, V/OCT goes back to the FREQUENCY knob pitch, IN turns on the mic / audio input, ODD and EVEN pick stereo or mono out.

Computer keys: `A`–`K` play notes, `Z` / `X` change octave, `Space` strums.

## Building

**Web app:** `WASI_SDK=/path/to/wasi-sdk sh web/build_wasm.sh` (only after changing `core/`), then `python3 web/build.py` writes `index.html`.

**Mac plugin:**
```
cmake -S plugin -B build -G Xcode
cmake --build build --config Release
```
Every push to `main` that touches the plugin builds it with GitHub Actions and publishes a release with installers:

- **macOS** (Apple Silicon + Intel, AU / VST3 / Standalone): https://github.com/raymalonemac/shimmers/releases/latest/download/Shimmers-macOS.pkg
- **Windows** (x64, VST3 / Standalone): https://github.com/raymalonemac/shimmers/releases/latest/download/Shimmers-Windows-Setup.exe

The installers are not signed or notarized. On a Mac, if it is blocked: System Settings → Privacy & Security → Open Anyway. On Windows: More info → Run anyway.

**iPhone / iPad AUv3 (for AUM):**
```
cmake -S plugin -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
      -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DSHIMMERS_TEAM_ID=YOUR_TEAM_ID
open build-ios/Shimmers.xcodeproj
```
In Xcode: pick the `Shimmers_Standalone` scheme and your iPhone, then Run. The AUv3 is embedded in the app and shows up in AUM under Audio Unit Instruments. Your team ID is under Xcode → Settings → Accounts. With a free Apple ID the install expires after 7 days (just Run again); a paid developer account lasts a year and allows TestFlight.

To use audio from another app as the exciter, configure with `-DSHIMMERS_MUSIC_EFFECT=ON`: Shimmers then loads in AUM's effect slots and takes both audio and MIDI.

## Licence

DSP: MIT (Emilie Gillet). Panel art: CC BY-SA 3.0 (Emilie Gillet), adapted. Rest: MIT. See [LICENSE.md](LICENSE.md). Not affiliated with Mutable Instruments.
