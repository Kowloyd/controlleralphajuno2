# HARDWARE_TESTING.md — checklist for a real Roland Alpha Juno 2

None of these have been performed yet. Record date, unit (JU-1/JU-2, firmware if known), MIDI
interface, OS and host for every run. Keep the MIDI MONITOR (HEX on) open during the tests.

## Setup
- [ ] Alpha Juno MIDI OUT -> interface IN, interface OUT -> Alpha Juno MIDI IN.
- [ ] On the unit: MIDI channel = editor channel; EXCL ON; program change, hold, portamento,
      modulation, aftertouch, bender function switches ON.
- [ ] Editor: select ports and channel; status shows CONNECTED.

## Tone parameters (IPR out)
- [ ] For each of the 36 knobs: move it and confirm the sound changes and the unit's display
      shows the parameter (press the parameter on the unit to read its value).
- [ ] 4-bit parameters (DCO/VCF/VCA AFTER, VCF KEY FOLLOW, ENV KEY FOLLOW): set 0, 7, 15 in the
      editor; read 00, 07, 15 on the unit (verifies the 0-15 -> 0-127 scaling).
- [ ] Enum parameters: every position of RANGE, PULSE, SAW, SUB WAVE, SUB/NOISE LEVEL, HPF, all
      ENV MODEs, CHORUS.
- [ ] Fast knob sweeps: no MIDI errors, no hanging notes, the unit keeps up (try 2/5/8 ms rate
      limit in SETTINGS).

## Patch transfer
- [ ] SEND PATCH: unit takes all 36 values (APR without name). Name on the unit unchanged (expected).
- [ ] Select tones on the unit: editor receives APR with name and follows (ACCEPT HW EDITS on).
- [ ] Edit on the unit's panel: editor follows (IPR in).
- [ ] SYNC SOFTWARE with a program number: does the unit answer with APR? Record the result
      (MIDI_PROTOCOL.md, unverified item 2).
- [ ] Send one IPR with two pairs (debug: `buildIPR` multi-pair) — record whether both apply.

## Banks
- [ ] Unit DATA TRANSFER -> BULK DUMP (MIDI): editor reports 64 tones; IMPORT BANK; compare
      several tones parameter by parameter with the unit.
- [ ] Same with handshake dump (unit "Dump" mode): ACKs visible in the monitor, 64 tones, no ERR.
- [ ] OFFER BANK, then unit BULK LOAD (MIDI): 16 DAT + EOF, unit memory contains the user tones
      including names. **Back up the unit's memory first (bulk dump to .syx).**
- [ ] Re-import the exported .syx bank: identical to the unit's data.

## Performance / channel messages
- [ ] PORTA on/off + TIME, HOLD, MOD WHEEL, VOLUME, LOCAL ON/OFF, ALL OFF.
- [ ] Key mode: MONO (CC 126 m=1) — record what the unit does (expected per the manual: MONO with
      chord memory on); POLY (CC 127) returns to poly. Both should also end sounding notes.
- [ ] Program change 0-63 and 64-127 select memory and preset tones.

## DAW (Logic Pro on Apple Silicon first, then Cubase, Reaper, Live, Studio One)
- [ ] Instrument track notes play the Alpha Juno (Hardware routing).
- [ ] Automation of cutoff, resonance, envelope: recorded and played back.
- [ ] Save, close, reopen project: software state restored; status UNKNOWN; SEND PATCH (or
      AUTO ON LOAD) restores the sound.
- [ ] Two instances on different ports/channels.

## Arpeggiator
- [ ] Host sync at 60, 120, 180 BPM, divisions 1/4 .. 1/32 and triplets: steady timing (record
      the Alpha Juno's audio and check against the grid).
- [ ] Stop transport mid-note, loop a region, bypass the plugin, switch patterns, unplug the MIDI
      interface: no stuck notes.
- [ ] Internal clock + TAP; MIDI clock from an external device on the selected input.
- [ ] Real-time and step recording into the sequencer.
- [ ] Hardware keyboard as source (SETTINGS) with the unit set to LOCAL OFF.

## MKS-50 (if available)
- [ ] Model "Roland MKS-50 (tone layer)": knob edits change the tone (IPR level 1).
- [ ] SEND PATCH (tone APR without name) is accepted.
- [ ] Tone bulk dump (WRITE in TONE Bulk Dump mode) imports 64 tones; patch / chord-memory dumps
      appear in the monitor as "MKS-50 PATCH / CHORD MEMORY ... not edited".
- [ ] Tone parameters 26-35 (envelope, key follow, chorus rate, bender range) behave as on the JU-2.
- [ ] Program change selects Patch A / B.

## Result log
| Date | Unit | Interface | Host | Section | Result | Notes |
|---|---|---|---|---|---|---|
