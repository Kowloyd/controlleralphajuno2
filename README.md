# ALPHA JUNO EDITOR — PROFESSIONAL EDITION

Hardware editor, librarian, random patch generator, arpeggiator and step sequencer for the
**Roland Alpha Juno 2** (and Alpha Juno 1; Roland MKS-50 through its shared tone layer).
VST3 / AU / Standalone, built with C++17, JUCE 8 and CMake.

This is **not** a synthesizer emulation. The plugin produces silence; the Alpha Juno is the sound
source. Every control talks to the real instrument over MIDI using only messages documented in
Roland's *JU-2 MIDI Implementation* (1986). See `MIDI_PROTOCOL.md`.

## What it does

| Area | Features |
|---|---|
| Sound editing | All 36 tone parameters (DCO, VCF, VCA, LFO, envelope, chorus, bender range) as rotary knobs; graphic T1-L1-T2-L2-T3-L3-T4 envelope editor; live transmission as IPR; whole patch as APR |
| Performance | Portamento on/off + time, hold, modulation, volume, key mode POLY / MONO (mode messages), local on/off, all notes off |
| Librarian | 500 original factory presets (25 hand-programmed + 475 deterministic variations), 1000 user slots, unlimited `.ajpreset` files; search, categories (custom too), tags, favourites, recently used, sorting; import/export `.ajpreset` and `.syx` (APR, Bulk Dump, handshake data); export 64-tone banks as Bulk Dump |
| Hardware banks | Receives Bulk Dump and handshake dumps; offers a bank when the Alpha Juno requests one (Bulk Load handshake) |
| Random generator | All / DCO / VCF / VCA / LFO / ENV / performance; Subtle, Moderate, Experimental, Extreme; per-parameter locks; always inside the hardware ranges |
| Undo / redo, A/B | Full patch history (knob gestures coalesced); A/B with copy, compare snapshot, restore, save |
| Synchronisation | Send patch, sync hardware, sync software, compare hardware/software, manual sync mode, optional send-on-load, connection monitor and auto-reconnect, MIDI monitor |
| MIDI learn | Any editor control from any CC (DAW or hardware input); mappings saved with the project and as `.ajmap` files; two mapping presets |
| Controls | Double-click: type a value. Right-click: reset. Shift+right-click / Alt+click: menu (MIDI learn, randomizer lock, copy/paste). Per-parameter communication capabilities in SYNC |
| Arpeggiator | 12 modes, 1-5 octaves with direction, 16 divisions incl. dotted/triplets, swing 50-75 %, grooves, humanize, timing offset, gate 1-200 %, velocity/variation/accents, probability, transpose, key range, note priority, retrigger, legato, hold, latch, pedal hold, repeats; host / internal / MIDI-clock sync, tap tempo |
| Step sequencer | 1-32 steps with on/off, note, velocity, gate, probability, ratchet, accent, tie, slide, timing offset; real-time and step recording with overdub; chain, reverse, rotate, shift, clear, randomise, undo/redo; 100 original factory patterns in 10 categories |
| DAW | All tone, performance and main arpeggiator parameters automatable; complete state restored with the project; explicit hardware sync (the DAW cannot restore external hardware) |

## Look

Colours sampled from a photograph of the Alpha Juno 2: matte charcoal chassis (#2B2B29), panel
(#343330), black knurled knobs (#1E1E1E), cream-white buttons (#F7F5E3) with a warm yellow
backlight (#F2D27A, ~15 % off / ~90 % on), grey LCD (#69665F), Roland red (#E56050); knob value
arcs, step bars, envelope curve and highlights in pale blue (#73AEC3). Default size 1200 x 800, resizable 50-150 %, high-DPI.

## Quick start

1. Connect the Alpha Juno's MIDI IN/OUT to a MIDI interface.
2. On the Alpha Juno: MIDI functions -> set the channel and turn **EXCL ON** (needed for patch
   transmission in both directions).
3. Open the plugin (or the Standalone app), choose MIDI IN, MIDI OUT and channel in the header.
4. Turn a knob — the Alpha Juno changes. Select a tone on the Alpha Juno — the editor follows.
5. In a DAW, put the plugin on an instrument track: notes from the track are forwarded to the
   Alpha Juno through the selected MIDI output (works in Logic Pro too).

## Documents

* `BUILD_INSTRUCTIONS.md` — building on macOS, Windows, Linux
* `INSTALL.md` — installing the built plugins
* `ARCHITECTURE.md` — modules and threads
* `MIDI_PROTOCOL.md` — every parameter and its MIDI/SysEx mapping, and what is unverified
* `PRESET_FORMAT.md` — `.ajpreset`, user library, arpeggiator patterns
* `HARDWARE_TESTING.md` — checklist for a real Alpha Juno 2
* `TEST_REPORT.md` — what was tested, and how

## Status

* Version 1.0 (commit 1) was compiled and tested: core tests, VST3 + Standalone on Linux x64 with
  JUCE 8.0.4, runtime smoke tests and GUI renders.
* The completion commits after that (MKS-50 tone layer, key mode, 500-tone factory bank,
  right-click reset, capability table, mapping presets, input monitoring, plugin tests) were
  written **without compiling, at the owner's request**. Build once and run both test programs
  before use (see `TEST_REPORT.md`).
* **Not yet tested with a physical Alpha Juno or in a DAW** — run `HARDWARE_TESTING.md`.
* AU and the macOS / Windows builds are configured; the GitHub Actions workflow (started manually
  from the Actions tab) builds them.

## License note

JUCE 8 is dual licensed (AGPLv3 or a commercial JUCE licence). Distributing closed-source
binaries requires an appropriate JUCE licence. The VST3 SDK is included with JUCE.
"Roland" and "Alpha Juno" are trademarks of Roland Corporation; this project is not affiliated with Roland.
