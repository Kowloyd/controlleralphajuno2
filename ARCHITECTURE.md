# ARCHITECTURE.md

```
AlphaJunoEditor/
  CMakeLists.txt
  Source/
    Core/                 JUCE-independent, unit tested (library AlphaJunoCore)
      Parameters.*        36 tone parameters: ranges, labels, IPR numbers, value conversion
      Patch.*             Patch <-> 32-byte TONE data, tone-name character set
      AlphaJunoProtocol.* SysEx/channel message builders and decoder (APR, IPR, BLD, handshake)
      Handshake.*         Handshake bank-transfer state machine (WSF/RQF/DAT/ACK/EOF/ERR/RJC)
      Json.*              Small JSON reader/writer (no external dependency)
      Preset.*            Preset metadata, .ajpreset JSON, .syx import/export
      PresetLibrary.*     Factory (500) / user (1000) / file banks, search, persistence
      FactoryPresets.cpp  Original factory presets
      PatchTools.*        Randomizer, UndoHistory, ABCompare
    Arp/                  AlphaJunoArpeggiator module (JUCE-independent, reusable)
      ArpTypes.*          Settings, Step, Pattern, divisions, grooves, MidiOut
      AlphaJunoArpeggiator.*  NoteTracker, ArpEngine, EventScheduler, MidiClockTracker,
                          TapTempo, facade with record FIFO
      PatternManager.*    100 factory patterns, user patterns, serialization, undo/redo
    Plugin/
      HardwareMidi.*      MIDI port I/O, sender thread, rate limiting, timed events,
                          connection monitoring, MIDI monitor log, MIDI clock input
      PluginProcessor.*   APVTS (single source of truth), automation, state, sync manager,
                          MIDI learn, routing, arpeggiator host
      PluginEditor.*      Header, sound editor page, page switching, scaling, shortcuts
    GUI/
      AJLookAndFeel.*     Palette, knob and backlit-button rendering
      Controls.*          Knob, CreamButton, LcdDisplay, SectionPanel, ParamButton
      EnvelopeEditor.*    Graphic envelope editor
      BottomPanels.*      Presets, Random, A/B, MIDI monitor, Sync
      ArpPage.*           Arpeggiator controls, step grid, pattern toolbar
  Tests/CoreTests.cpp     Protocol / model / librarian / arpeggiator tests (ctest, no JUCE)
  Tests/PluginTests.cpp   Plugin-level tests: instantiation, automation, state, GUI, high-DPI
```

## Single source of truth

The 36 tone parameters live in the `AudioProcessorValueTreeState`. Everything else reads them:
the GUI (attachments), the protocol layer (`currentPatch()`), A/B, undo, presets, the DAW.

```
 knob / automation / MIDI learn ──► APVTS ──► parameterChanged()
                                                 │ (any thread, lock-free)
                                                 ▼
                                   HardwareMidi::markParameterDirty (atomic per parameter)
                                                 │
                                    sender thread coalesces ──► IPR ──► MIDI OUT
 MIDI IN ──► HardwareMidi (MIDI thread) ──► SysEx queue ──► processor timer (message thread)
            ──► decode APR / IPR / BLD / handshake ──► APVTS (echo suppressed)
```

Applying a whole patch (preset, undo, A/B, randomiser) sets the parameters with hardware echo
suppressed and then sends one APR, instead of 36 IPR messages.

## Threads

| Thread | Work | Rules |
|---|---|---|
| Audio | `processBlock`: read transport, run arpeggiator, route events | No locks except `try_lock`, no allocation, no MIDI I/O. Hardware events go to a lock-free SPSC ring with a due time |
| MIDI sender (`HardwareMidi`) | Sends timed short messages at their due time, queued SysEx, coalesced IPR | 0.32 ms/byte + configurable gap after SysEx; ~1 ms scheduling resolution |
| MIDI input (JUCE) | Collects SysEx, forwards keyboard notes (lock-free ring), MIDI clock | |
| Message | GUI, processor timer (30 Hz): incoming SysEx, handshake, performance CCs, MIDI-learn results, recorded steps, auto-sync | |

## Arpeggiator timing

The engine works in quarter notes from the host play head (or internal clock / MIDI clock) and in
absolute sample time. Steps are triggered with a look-ahead of half a step so that negative
timing offsets and grooves are honoured. Each event is scheduled in an `EventScheduler`
(sample-accurate, note-offs before note-ons at equal time, re-triggered notes truncate pending
offs). Events leave `processBlock` with a sample offset; for the hardware route they are converted
to an absolute millisecond due time one block ahead, so the spacing between notes is exact and the
constant latency is one block.

Stuck-note protection: sounding notes are counted; `flushAll` (note-offs + CC 123) runs on
transport stop, loop jumps, bypass, pattern change, port change / disconnection, release and
unload.

## Output routing

* **Hardware** (default): the plugin opens the MIDI output itself. Works in every host.
* **DAW**: events written to the plugin's MIDI output. Host-dependent: Logic Pro does not take
  MIDI output from AU instruments — use Hardware routing there (it needs nothing from the host).
* **Both**.
