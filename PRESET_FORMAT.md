# PRESET_FORMAT.md

All files are UTF-8 JSON, written by `Source/Core/Json.cpp`. Unknown keys are ignored when
reading, missing keys get defaults, every value is clamped to the documented hardware range.

## `.ajpreset` — one tone

```json
{
  "format": "AlphaJunoEditor.preset",
  "version": 1,
  "id": "3f9c0d2a7b6e1145",
  "name": "SLOW PAD  ",
  "model": "Roland Alpha Juno 2",
  "category": "Pad",
  "tags": ["Evolving"],
  "favorite": false,
  "factory": false,
  "author": "",
  "notes": "",
  "created": "2026-12-19T12:00:00Z",
  "modified": "2026-12-19T12:00:00Z",
  "lastUsed": 0,
  "parameters": { "dcoEnvMode": 0, "vcfCutoff": 60, "...": 0 },
  "originalSysex": "F0 41 35 00 23 20 01 ... F7"
}
```

* `name`: exactly 10 characters from the Alpha Juno character set (A-Z a-z 0-9 space -).
* `parameters`: the 36 keys listed in `MIDI_PROTOCOL.md` (`key` column of `Parameters.cpp`),
  stored as **panel values** (4-bit parameters 0-15, bender range 0-12, enums as indices).
* `originalSysex` (optional): hex of the message the tone came from (APR with name, BLD or DAT).

## `UserLibrary.json` — user bank (1000 slots)

```json
{ "format": "AlphaJunoEditor.userLibrary", "version": 1,
  "presets": [ { ...preset..., "slot": 0 } ],
  "customCategories": ["Bells"],
  "factoryState": { "<factory id>": { "favorite": true, "lastUsed": 1766000000 } } }
```

## `.syx`

Import accepts any mix of: APR with or without name (1 tone), BLD (4 tones per message),
handshake DAT (4 tones, checksum verified). Real-time bytes inside the stream are skipped.
Export writes APR with name per tone, or a 64-tone bank as 16 BLD messages.

## Arpeggiator

`.ajpattern`:
```json
{ "format": "AlphaJunoEditor.arpPattern", "version": 1, "name": "Berlin Seq 1",
  "category": "Berlin School", "favorite": false, "length": 16, "mode": 11, "division": 4,
  "octaves": 1, "swing": 0.5,
  "steps": [ { "on": true, "note": 0, "velocity": 100, "gate": 1.0, "probability": 1.0,
               "ratchet": 1, "accent": true, "tie": false, "slide": false, "timing": 0.0 } ] }
```
`ArpUserPatterns.json` holds all user patterns plus the names of favourite factory patterns.
Mode and division are indices into the lists in `Source/Arp/ArpTypes.cpp`.

## `.ajmap` — MIDI controller mapping

`{ "74": "vcfCutoff", "71": "vcfReso" }` — CC number -> parameter ID.

## DAW project state

XML (`AlphaJunoEditorState`): APVTS state, patch name, MIDI device identifiers, channel, model,
routing, sync options, zoom, arpeggiator extras (JSON), current pattern (JSON), pattern chain,
MIDI map, A/B slots (APR hex).
