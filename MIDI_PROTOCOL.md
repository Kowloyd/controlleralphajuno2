# MIDI_PROTOCOL.md — Roland Alpha Juno 2 (JU-2) protocol as implemented

**Source of truth:** Roland *"JU-2 MIDI Implementation"*, Version 1.1, Jan. 27 1986, printed on
pp. 48-50 of the Alpha Juno 2 Owner's Manual, and the Parameter Table on pp. 40-42.
Nothing in `Source/Core/AlphaJunoProtocol.*` goes beyond that document. Where the document
leaves something open, it is listed under *Unverified* at the end and must be confirmed on
real hardware (see `HARDWARE_TESTING.md`).

## 1. System exclusive framing

All JU-1 / JU-2 exclusive messages:

```
F0 41 <op> 0n 23 ... F7
     |    |   |  `-- Format type 0x23 (JU-1, JU-2)
     |    |   `----- Unit # = MIDI basic channel - 1 (0-15)
     |    `--------- Operation code
     `-------------- Roland ID
```

| Op | Name | Direction | Body after `0n 23` |
|----|------|-----------|--------------------|
| 0x35 | APR — all tone parameters | unit sends (with name) / unit receives (without name) | `20 01` + 36 values (+ 10 name codes) |
| 0x36 | IPR — individual parameter | both | `20 01` + (param #, value) repeated |
| 0x37 | BLD — bulk dump | both (from the DATA TRANSFER menu) | `20 01 00 pp` + 4 tones as 256 nibbles |
| 0x40 | WSF — want to send a file | handshake | — |
| 0x41 | RQF — request a file | handshake | — |
| 0x42 | DAT — data | handshake | 4 tones as 256 nibbles + checksum |
| 0x43 | ACK | handshake | — |
| 0x45 | EOF | handshake | — |
| 0x4E | ERR | handshake | — |
| 0x4F | RJC — rejection | handshake | — |

`20` = Level # 1, `01` = Group #.

### APR (0x35)
* **Transmitted by the unit** (if EXCL is on in its MIDI functions) when the group, bank or number
  is changed: 36 parameter values followed by the 10 tone-name codes (46 data bytes).
* **Recognised by the unit:** the same message *without* the name (36 data bytes). The editor
  therefore sends APR without name (`AlphaJunoProtocol::buildAPR (ch, patch, false)`) to load a
  complete patch into the edit buffer. Exporting to `.syx` uses the form with the name.

### IPR (0x36)
`F0 41 36 0n 23 20 01 pp vv [pp vv ...] F7`, parameter # 0-35 (and 48 = Tone Modify, transmitted
only, ignored if received). Transmitted by the unit when a parameter is changed on the panel,
recognised by the unit. The editor sends one pair per message by default (the multi-pair form is
supported by the builder).

### BLD (0x37)
`F0 41 37 0n 23 20 01 00 pp <256 bytes> F7`. `pp` = first tone number of the block (n * 4,
n = 0-15). The 4 TONE data sets (32 bytes each) are sent as 4-bit nibbles, right-justified,
**least significant nibble first**. The dump repeats 16 times = 64 tones. No checksum. Bulk dump
is independent of the EXCL switch and is started from the unit's DATA TRANSFER menu.

### Handshake (section 5)
DAT: `F0 41 42 0n 23 <256 nibble bytes> <checksum> F7`. The checksum makes the 7-bit sum of all
data bytes and the checksum equal to 0.

*Dump* (unit sends): unit `WSF` -> editor `ACK`; unit `DAT` -> editor `ACK` (x16); unit `EOF` ->
editor `ACK`. A bad checksum is answered with `ERR`.

*Load* (unit receives): unit `RQF` -> editor `WSF`; unit `ACK` -> editor `DAT` ... (x16); editor `EOF`;
unit `ACK`. If no bank has been offered (SYNC > OFFER BANK) the editor answers `RJC`.
A transfer that is silent for 3 s is aborted with `RJC`.

## 2. TONE data format (32 bytes)

| Byte | bit 7 | bits 6-0 |
|------|-------|----------|
| 0 | DCO AFTER DEPTH (bits 7-4) | VCF KEY FOLLOW (bits 3-0) |
| 1 | VCF AFTER DEPTH (bits 7-4) | VCA AFTER DEPTH (bits 3-0) |
| 2 | ENV KEY FOLLOW (bits 7-4) | DCO BENDER RANGE (bits 3-0) |
| 3 | 0 | DCO LFO MOD DEPTH |
| 4 | b00 | DCO ENV MOD DEPTH |
| 5 | b01 | DCO PULSE PW/PWM DEPTH |
| 6 | b02 | DCO PWM RATE |
| 7 | b03 | VCF CUTOFF FREQ |
| 8 | b04 | VCF RESONANCE |
| 9 | b05 | VCF ENV MOD DEPTH |
| 10 | b06 | VCF LFO MOD DEPTH |
| 11 | b07 | VCA LEVEL |
| 12 | b08 | LFO RATE |
| 13 | b09 | LFO DELAY |
| 14-20 | b10-b16 | ENV T1, L1, T2, L2, T3, L3, T4 |
| 21-26 | b17-b22 | bit 6 = 0, bits 5-0 = TONE NAME 1-6 |
| 27-30 | c1c0, c3c2, c5c4, c7c6 (bits 7, 6) | bits 5-0 = TONE NAME 7-10 |
| 31 | 0 (dummy) | |

Switch bits: b00 CHORUS; b01 b02 DCO ENV MODE; b03 b04 VCF ENV MODE; b05 b06 VCA ENV MODE;
b07-b09 DCO WAVEFORM SUB; b10-b12 SAWTOOTH; b13 b14 PULSE; b15 b16 HPF; b17 b18 DCO RANGE
(00 = 4', 01 = 8', 10 = 16', 11 = 32'); b19 b20 SUB LEVEL; b21 b22 NOISE LEVEL. The first bit of
each field is its most significant bit. `c7..c0` = CHORUS RATE.

Tone-name codes: 0-25 = A-Z, 26-51 = a-z, 52-61 = 0-9, 62 = space, 63 = `-`.

## 3. Parameter map (every editable parameter)

Generated from `Source/Core/Parameters.cpp`; tested by `toneDataRoundTrip`, `toneDataBitPositions`,
`iprBytes`, `aprRoundTrip`.

| IPR # | Parameter | Panel display | Range (panel) | Transmitted in IPR/APR | TONE data location |
|---|---|---|---|---|---|
| 0 | DCO ENV Mode | `DCO ENV` | 0-3 | 0-3 | switch b01 b02 (bytes 5-6, bit 7) |
| 1 | VCF ENV Mode | `VCF ENV` | 0-3 | 0-3 | switch b03 b04 (bytes 7-8, bit 7) |
| 2 | VCA ENV Mode | `VCA ENV` | 0-3 | 0-3 | switch b05 b06 (bytes 9-10, bit 7) |
| 3 | DCO Pulse Waveform | `PULSE` | 0-3 | 0-3 | switch b13 b14 (bytes 17-18, bit 7) |
| 4 | DCO Sawtooth Waveform | `SAWTOOTH` | 0-5 | 0-5 | switch b10-b12 (bytes 14-16, bit 7) |
| 5 | DCO Sub Osc Waveform | `SUB` | 0-5 | 0-5 | switch b07-b09 (bytes 11-13, bit 7) |
| 6 | DCO Range | `DCO RNG` | 0-3 | 0-3 | switch b17 b18 (bytes 21-22, bit 7) |
| 7 | DCO Sub Osc Level | `SUB LEVL` | 0-3 | 0-3 | switch b19 b20 (bytes 23-24, bit 7) |
| 8 | DCO Noise Level | `NOIS LVL` | 0-3 | 0-3 | switch b21 b22 (bytes 25-26, bit 7) |
| 9 | HPF Cutoff Frequency | `HPF FREQ` | 0-3 | 0-3 | switch b15 b16 (bytes 19-20, bit 7) |
| 10 | Chorus | `CHORUS` | 0-1 | 0-1 | switch b00 (byte 4, bit 7) |
| 11 | DCO LFO Depth | `DCO LFO` | 0-127 | 0-127 | byte 3, bits 6-0 |
| 12 | DCO ENV Depth | `DCO ENV` | 0-127 | 0-127 | byte 4, bits 6-0 |
| 13 | DCO Aftertouch Sens. | `DCO AFTR` | 0-15 | 0-127 (panel value x 8, see below) | byte 0, bits 7-4 |
| 14 | DCO PW/PWM Depth | `PW/PWM` | 0-127 | 0-127 | byte 5, bits 6-0 |
| 15 | DCO PWM Rate | `PWM RATE` | 0-127 | 0-127 | byte 6, bits 6-0 |
| 16 | VCF Cutoff Frequency | `VCF FREQ` | 0-127 | 0-127 | byte 7, bits 6-0 |
| 17 | VCF Resonance | `VCF RESO` | 0-127 | 0-127 | byte 8, bits 6-0 |
| 18 | VCF LFO Depth | `VCF LFO` | 0-127 | 0-127 | byte 10, bits 6-0 |
| 19 | VCF ENV Depth | `VCF ENV` | 0-127 | 0-127 | byte 9, bits 6-0 |
| 20 | VCF Keyboard Follow | `VCF KYBD` | 0-15 | 0-127 (panel value x 8, see below) | byte 0, bits 3-0 |
| 21 | VCF Aftertouch Sens. | `VCF AFTR` | 0-15 | 0-127 (panel value x 8, see below) | byte 1, bits 7-4 |
| 22 | VCA Level | `VCA LEVL` | 0-127 | 0-127 | byte 11, bits 6-0 |
| 23 | VCA Aftertouch Sens. | `VCA AFTR` | 0-15 | 0-127 (panel value x 8, see below) | byte 1, bits 3-0 |
| 24 | LFO Rate | `LFO RATE` | 0-127 | 0-127 | byte 12, bits 6-0 |
| 25 | LFO Delay Time | `LFO DELY` | 0-127 | 0-127 | byte 13, bits 6-0 |
| 26 | ENV Time 1 (Attack) | `ENV T1` | 0-127 | 0-127 | byte 14 |
| 27 | ENV Level 1 (Attack) | `ENV L1` | 0-127 | 0-127 | byte 15 |
| 28 | ENV Time 2 (Break) | `ENV T2` | 0-127 | 0-127 | byte 16 |
| 29 | ENV Level 2 (Break) | `ENV L2` | 0-127 | 0-127 | byte 17 |
| 30 | ENV Time 3 (Decay) | `ENV T3` | 0-127 | 0-127 | byte 18 |
| 31 | ENV Level 3 (Sustain) | `ENV L3` | 0-127 | 0-127 | byte 19 |
| 32 | ENV Time 4 (Release) | `ENV T4` | 0-127 | 0-127 | byte 20 |
| 33 | ENV Keyboard Follow | `ENV KYBD` | 0-15 | 0-127 (panel value x 8, see below) | byte 2, bits 7-4 |
| 34 | Chorus Rate | `CRS RATE` | 0-127 | 0-127 | bytes 27-30, bits 7-6 (c1c0 ... c7c6) |
| 35 | DCO Bender Range | `DCO BEND` | 0-12 | 0-12 | byte 2, bits 3-0 |

**4-bit parameters.** The four aftertouch/key-follow depths and ENV KEY FOLLOW are 0-15 on the
panel and in the TONE data (one nibble), while the IPR/APR list gives 0-127. The editor stores the
panel value v (0-15) and transmits `(v << 3) | (v >> 1)` (0 -> 0, 15 -> 127); received values are
converted with `>> 3`, the same quantisation as the nibble. DCO BENDER RANGE is 0-12 everywhere.

## 4. Channel messages

Sent by the editor (all recognised by the unit according to section 2 of the implementation):

| Message | Use |
|---|---|
| Note On / Off | DAW / arpeggiator notes (note range 12-108; the unit transposes outside notes by octaves) |
| CC 1 | Modulation |
| CC 5 | Portamento time |
| CC 7 | Main volume (within the level set by the panel volume knob) |
| CC 64 | Hold |
| CC 65 | Portamento on/off |
| CC 122 | Local on/off |
| CC 123 | All notes off (also sent on transport stop, bypass, port change, unload) |
| CC 126 (m = 1) | Mono on — the JU-2 table: MONO with CHORD MEMORY on (button MONO) |
| CC 127 | Poly on (button POLY) |
| Program Change | 0-63 memory / cartridge group, 64-127 preset group |
| Channel aftertouch, pitch bend | passed through from the DAW |

Several of these are recognised only "if the corresponding function switch is ON" on the unit.
Mode messages 123-127 are also recognised as ALL NOTES OFF; Local on/off is ignored while a key
is held.

## 5. What is *not* possible over MIDI (and therefore not simulated)

* Requesting a tone dump. There is no request message; the unit sends APR when a tone is selected
  (EXCL on) and banks only from its DATA TRANSFER menu.
* Writing a tone name with APR (the recognised APR has no name). Names reach the unit only through
  a bank transfer (Bulk Load / handshake).
* Key mode beyond POLY ON / MONO ON (the mode-message table maps MONO ON m=1 to MONO with chord
  memory), chord-memory contents, the MIDI function switches and the unit's MIDI channel.
* Parameter feedback for channel messages (portamento, hold, volume ...): the editor shows these
  as "send only" (SYNC panel).

## 6. Unverified — confirm on hardware

1. Reception of IPR messages carrying several parameter/value pairs (the editor sends one pair
   per message, so normal operation does not depend on it).
2. Whether a received Program Change makes the unit transmit APR (used by SYNC SOFTWARE; the
   editor tells the user to select the tone on the panel if nothing arrives).
3. The exact quantisation of 4-bit parameters received via IPR/APR (see section 3).
4. Bulk Dump *reception* timing: the editor inserts 0.32 ms per byte plus the configurable gap
   (default 8 ms) between SysEx messages.
5. **MKS-50** — see section 7. Tone parameters 26-35 were read from the JU-2 document; the
   MKS-50 source page available for this project lists rows 0-25 only.
6. Alpha Juno 1: the implementation document is common to JU-1 and JU-2 (format type 0x23); not
   tested on a JU-1.

## 7. MKS-50 compatibility layer

Source: Roland MKS-50 MIDI Implementation, Version 1.0, Sep. 5 1986 (owner's manual pp. 64-66,
read from an OCR copy on ManualsLib — compare with a clean scan when possible).

Verified there:
* The same framing and format type `0x23` ("JU-1, JU-2, HS-10, HS-80, MKS-50").
* **Level 1 = tone**: APR (36 values + 10-character name), IPR (operation code 0x36, level 1),
  Bulk Dump (`F0 41 37 0n 23 20 01 00 pp` + 256 nibbles, 16 times). Tone parameter numbers 0-25
  match the JU-2 list exactly.
* **Level 2 = patch** and **level 3 = chord memory** exist only on the MKS-50 (`0x30`, `0x40`).
* Program change 0-63 selects Patch-A, 64-127 Patch-B (patches, not tones); recognised only when
  PROG.CG is on. Bend range is a patch parameter / RPN (0-24).
* APR is transmitted only when EXCL is on in the PATCH MIDI function *and* TX APR is on.

Implemented:
* With *Roland MKS-50* selected the editor uses the shared tone layer (APR / IPR / BLD, level 1).
* Level 2 / 3 messages are recognised (`DecodedMessage::Type::Mks50PatchOrChord`), shown in the
  MIDI monitor and never mistaken for tones. Patch and chord-memory editing is not implemented.
* The SYNC panel names programs PATCH A/B for the MKS-50.

Not verified: tone rows 26-35 on the MKS-50, reception of tone APR without name, IPR with several
pairs, the effect of DCO BENDER RANGE in MKS-50 tone data.
