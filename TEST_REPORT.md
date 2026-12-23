# TEST_REPORT.md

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
