# TEST_REPORT.md

> **Two stages.** Sections 1-3 describe version 1.0 (first commit). Section 5 lists the completion
> work, first written without compiling at the owner's request, then compiled and tested on
> 2026-12-23 (section 6).

Date: 2026-12-19. Environment: Linux x64, GCC 13.3, CMake 3.28, JUCE 8.0.4.

## 1. Automated unit tests (`Tests/CoreTests.cpp`, `ctest`)

**Protocol simulation tests** — they check encoding/decoding against the byte layouts of the
JU-2 MIDI Implementation, not against a physical instrument.

Result: **30 test cases, 212,339 checks, 0 failures**, also clean under AddressSanitizer and
UndefinedBehaviorSanitizer.

| Test | Covers |
|---|---|
| toneDataRoundTrip | 2000 random patches -> 32-byte TONE data -> patch, reserved bits zero |
| toneDataBitPositions | chorus b00, DCO range b17/b18, chorus rate c-bits, byte 7 cutoff, byte 0 nibbles |
| toneNameCharset | 64-code character set, sanitising |
| fourBitScaling | 0-15 <-> 0-127 conversion, clamping |
| iprBytes | exact bytes `F0 41 36 00 23 20 01 10 64 F7`, multi-pair decode |
| aprRoundTrip | APR with/without name, lengths 44/54, decode |
| bulkDump | 16 BLD messages, program numbers, nibble order (LSN first), 266-byte length |
| datChecksum | DAT checksum, corruption detected |
| handshakeReceive / handshakeSend | full WSF/DAT/EOF/ACK and RQF/WSF/DAT/EOF sequences, 64 tones |
| handshakeTimeoutAndReject | timeout -> RJC, RQF without bank -> RJC |
| channelMessages | program change, CC 65, CC 123, pitch bend |
| syxImportExport | mixed APR + BLD file with stray real-time byte |
| presetJsonAndLibrary | JSON round trip, 500/1000 slots, factory protection, duplicate, rename, search, favourites, recent, save/load, folder scan |
| randomizerRanges | 3000 randomisations in range, targets respected, locks respected |
| undoRedo, abCompare, jsonParser | history coalescing, A/B snapshot/restore, JSON parser/writer |
| arpUpTimingAndOrder | note order and exact 6000-sample spacing (1/16 @ 120 BPM, 48 kHz) |
| arpNoStuckNotesOnStop | balanced note on/off after transport stop |
| arpUpDownSequence, arpOctavesAndLatch, arpChordAndCustom | modes, octaves, latch replace, chord, custom pattern with rest |
| arpSwingAndRatchet | 75 % swing = +50 % of a step, ratchet x3 |
| arpLoopJumpFlushes | host loop jump |
| arpPassThroughWhenDisabled, arpInternalClock | pass-through, internal clock spacing |
| factoryPatterns | 100 patterns, 10 x 10 categories, serialization, reverse/rotate |
| tapTempoAndClock | tap tempo, MIDI clock tempo and position |

## 2. Plugin build

| Target | Result |
|---|---|
| Core library + tests | built, warnings: 0 |
| VST3 (Linux x64) | built and linked; `juce_vst3_helper` loaded the module and generated `moduleinfo.json` |
| Standalone (Linux x64) | built and linked |
| Plugin source files | 0 warnings with JUCE's recommended warning flags (incl. -Wshadow) |
| AU, macOS, Windows | **not built here** (no macOS/Windows toolchain). Configured in CMake; built by `.github/workflows/build.yml` |

Note: the development machine lacked ALSA and some X11 extension headers, so that verification
build used `JUCE_ALSA=0`, `JUCE_USE_XRANDR/XINERAMA/XCURSOR=0`. A normal Linux build (see
`BUILD_INSTRUCTIONS.md`) uses the full JUCE configuration.

## 3. Runtime smoke test (test harness linking the plugin code, under Xvfb)

* DAW note passed through to the DAW route: 1 event. ✔
* Arpeggiator, internal clock, 2 held notes, 100 blocks of 512 @ 48 kHz: 9 note-ons (expected 8-9). ✔
* State save/restore into a new instance: parameters and name restored (11 KB state). ✔
* 96 kHz / 4096-sample blocks, gate 200 %, then bypass: 0 notes left sounding. ✔
* Editor created at 1200 x 800, all pages and bottom panels rendered (`Docs/screenshot-*.png`). ✔

## 4. Not tested

* **No physical Alpha Juno was available. No hardware test has been performed.** Use
  `HARDWARE_TESTING.md`.
* No DAW (Logic, Cubase, Reaper, Live, Studio One) was available; host automation, MIDI output
  routing per host and state restoration in real hosts are untested.
* Real MIDI ports (the verification build had no ALSA).

## 5. Completion work

| Change | Files | Tests added |
|---|---|---|
| MKS-50 tone layer; level 2/3 messages recognised | `AlphaJunoProtocol.*`, `PluginProcessor.cpp`, `BottomPanels.*`, `PluginEditor.cpp` | `mks50Levels` |
| Key mode MONO (CC 126 m=1) / POLY buttons | `AlphaJunoProtocol.h`, `PluginProcessor.*`, `PluginEditor.*` | `mks50Levels` (MONO bytes) |
| Factory bank filled to 500 (25 + 475 deterministic variations) | `FactoryPresets.cpp` | `factoryBankComplete` (count, unique names/ids, ranges, determinism, APR round trip) |
| Right-click reset, Shift+right-click / Alt+click menu | `Controls.*` | — |
| Per-parameter communication capability table | `BottomPanels.*` | — |
| MIDI note input monitoring (IN / OUT on the arpeggiator LCD) | `AlphaJunoArpeggiator.*`, `ArpPage.cpp` | — |
| MIDI mapping presets | `PluginEditor.cpp` | — |
| Plugin-level test program | `Tests/PluginTests.cpp`, `CMakeLists.txt` | port enumeration, instantiation, automation mapping of all 36 parameters, state, undo/redo, processBlock, bypass flush, factory bank, resizing 50-150 %, high-DPI |
| CI workflow manual only; Linux tests under Xvfb | `.github/workflows/build.yml` | — |

## 6. Build and test of the completion work (2026-12-23)

Linux x64, GCC 13.3, JUCE 8.0.4 (verification configuration as in section 2):

| Target | Result |
|---|---|
| AlphaJunoCore, AlphaJunoEditor (shared code), VST3, Standalone | built, 0 errors, 0 warnings in project code |
| AlphaJunoCoreTests | **32 test cases, 234,343 checks, 0 failures** |
| AlphaJunoPluginTests (under Xvfb) | **6 test groups, 142 checks, 0 failures** — 0 MIDI ports on the build machine (enumeration only) |

Windows x64, Visual Studio 2022 (GitHub Actions `windows-2022`, workflow `build`, run
51395188504, commit 3913ceb):

| Target | Result |
|---|---|
| VST3, Standalone, both test programs | built (first run failed on MSVC error C2440, nested-lambda `SafePointer` capture; fixed in 3913ceb) |
| ctest | **2/2 passed** (AlphaJunoCoreTests, AlphaJunoPluginTests) |
| Artefact | `AlphaJunoEditor-Windows-x64` (VST3 + Standalone), kept until 2027-03-23 |

Not tested on Windows: real MIDI interfaces, hosts (Cubase, Reaper, Live, Studio One), the Alpha Juno.
