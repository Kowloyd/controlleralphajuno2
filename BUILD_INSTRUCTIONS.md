# BUILD_INSTRUCTIONS.md

Requirements: CMake 3.22+, a C++17 compiler, Git. JUCE 8.0.4 is downloaded automatically
(FetchContent) unless you pass `-DAJ_JUCE_DIR=/path/to/JUCE`.

## macOS (Xcode) — AU, VST3, Standalone, Universal (Apple Silicon + Intel)

```bash
cmake -B build -G Xcode
cmake --build build --config Release
# or single-arch: cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES=arm64
```
Artefacts: `build/AlphaJunoEditor_artefacts/Release/{AU,VST3,Standalone}`.
Validate the AU: `auval -v aumu Aj2e Ajed`.
For distribution sign and notarize the bundles (Developer ID).

## Windows (Visual Studio 2022) — VST3, Standalone, x64

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

## Linux x64 — VST3, Standalone

```bash
sudo apt install build-essential cmake git libasound2-dev libfreetype-dev libfontconfig1-dev \
     libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

## Tests

Two test programs run with `ctest`:

| Target | Needs | Covers |
|---|---|---|
| `AlphaJunoCoreTests` | nothing (no JUCE) | protocol, TONE data, handshake, presets, factory bank, randomizer, undo, A/B, arpeggiator |
| `AlphaJunoPluginTests` | JUCE + a display | MIDI port enumeration, instantiation, automation mapping, state, undo, processBlock, bypass, GUI resizing 50-150 %, high-DPI |

```bash
ctest --test-dir build -C Release --output-on-failure           # macOS / Windows
xvfb-run -a ctest --test-dir build --output-on-failure          # headless Linux

cmake -B build-core -DAJ_BUILD_PLUGIN=OFF   # core tests only, no JUCE download
cmake --build build-core && ctest --test-dir build-core
```

## Options

| Option | Default | |
|---|---|---|
| `AJ_BUILD_PLUGIN` | ON | JUCE plugin targets |
| `AJ_BUILD_TESTS` | ON | core unit tests |
| `AJ_JUCE_DIR` | empty | local JUCE checkout instead of download |

## Continuous integration

`.github/workflows/build.yml` builds and tests on macOS (AU/VST3/Standalone universal, `auval`),
Windows and Linux, and uploads the artefacts. It runs **only when started by hand**: GitHub ->
Actions -> *build* -> *Run workflow*.
