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

```bash
cmake -B build -DAJ_BUILD_PLUGIN=OFF      # core + tests only, no JUCE needed
cmake --build build
ctest --test-dir build --output-on-failure
```

## Options

| Option | Default | |
|---|---|---|
| `AJ_BUILD_PLUGIN` | ON | JUCE plugin targets |
| `AJ_BUILD_TESTS` | ON | core unit tests |
| `AJ_JUCE_DIR` | empty | local JUCE checkout instead of download |

## Continuous integration

`.github/workflows/build.yml` builds and tests on macOS (AU/VST3/Standalone universal), Windows
and Linux, and uploads the artefacts.
