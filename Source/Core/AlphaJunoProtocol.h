// AlphaJunoProtocol — Roland JU-1 / JU-2 MIDI and System Exclusive protocol layer.
//
// Every byte layout in this file is taken from the "JU-2 MIDI Implementation"
// Version 1.1 (Jan. 27 1986), reproduced on pp. 48-50 of the Alpha Juno 2 Owner's Manual.
// No undocumented commands are used. This layer has no GUI or JUCE dependency.
#pragma once

#include "Patch.h"
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace aj
{

using Bytes = std::vector<uint8_t>;

namespace sysex
{
    constexpr uint8_t kStart      = 0xF0;
    constexpr uint8_t kEnd        = 0xF7;
    constexpr uint8_t kRolandId   = 0x41;
    constexpr uint8_t kFormatJU   = 0x23; // Format type (JU-1, JU-2)
    constexpr uint8_t kLevel      = 0x20; // Level # = 1 (tone)
    constexpr uint8_t kLevelPatch = 0x30; // Level # = 2 (MKS-50 patch)
    constexpr uint8_t kLevelChord = 0x40; // Level # = 3 (MKS-50 chord memory)
    constexpr uint8_t kGroup      = 0x01; // Group #

    // Operation codes
    constexpr uint8_t APR = 0x35; // All tone parameters
    constexpr uint8_t IPR = 0x36; // Individual tone parameter
    constexpr uint8_t BLD = 0x37; // Bulk dump
    constexpr uint8_t WSF = 0x40; // Want to send a file
    constexpr uint8_t RQF = 0x41; // Request a file
    constexpr uint8_t DAT = 0x42; // Data
    constexpr uint8_t ACK = 0x43; // Acknowledge
    constexpr uint8_t EOF_ = 0x45; // End of file
    constexpr uint8_t ERR = 0x4E; // Communication error
    constexpr uint8_t RJC = 0x4F; // Rejection

    constexpr int kTonesPerBlock   = 4;   // one BLD / DAT message carries 4 tones
    constexpr int kBlockNibbles    = kTonesPerBlock * kToneDataBytes * 2; // 256
    constexpr int kTonesPerBank    = 64;  // memory group / cartridge group
    constexpr int kBlocksPerBank   = kTonesPerBank / kTonesPerBlock;      // 16

    constexpr int kToneModifyParam = 48;  // transmitted only, ignored if received
}

/** Messages decoded from the hardware. */
struct DecodedMessage
{
    enum class Type
    {
        Unknown,
        AllParameters,        // APR, with or without the 10 name bytes
        IndividualParameters, // IPR (one or more parameter/value pairs)
        BulkDump,             // BLD: 4 tones starting at `program`
        HandshakeWSF, HandshakeRQF, HandshakeDAT, HandshakeACK,
        HandshakeEOF, HandshakeERR, HandshakeRJC,
        ToneModify,           // IPR parameter 48 (panel "Tone Modify" increments)
        Mks50PatchOrChord     // MKS-50 only: APR/IPR/BLD at level 2 (patch) or 3 (chord memory)
    };

    Type type = Type::Unknown;
    int channel = 0;                                   // 0..15 (Unit #)
    Patch patch;                                       // AllParameters
    bool hasName = false;                              // AllParameters with tone name
    std::vector<std::pair<int, int>> parameters;       // IndividualParameters: (id, panel value)
    int program = 0;                                   // BulkDump: first tone number
    std::vector<Patch> tones;                          // BulkDump / HandshakeDAT
    bool checksumOk = true;                            // HandshakeDAT
    int toneModifyCode = -1;
    int level = 1;                                     // 1 = tone, 2 = patch, 3 = chord memory (MKS-50)
    uint8_t opcode = 0;
    std::string error;
};

class AlphaJunoProtocol
{
public:
    // ---- System exclusive builders --------------------------------------------------
    /** IPR with one parameter (panel value is converted to the transmitted value). */
    static Bytes buildIPR (int channel, int paramId, int panelValue);
    /** IPR carrying several parameter/value pairs ("h and i repetitively"). */
    static Bytes buildIPR (int channel, const std::vector<std::pair<int, int>>& params);
    /** APR. withName = false is the form the unit recognises (section 4.1); true is the
        transmitted form (3.1), useful for .syx export. */
    static Bytes buildAPR (int channel, const Patch& p, bool withName);
    /** One bulk-dump block of 4 tones; firstTone = 0, 4, ..., 60. */
    static Bytes buildBulkBlock (int channel, int firstTone, const std::array<Patch, 4>& tones);
    /** Complete 64-tone bank as 16 BLD messages. */
    static std::vector<Bytes> buildBulkBank (int channel, const std::vector<Patch>& tones64);

    // Handshake messages (section 5)
    static Bytes buildHandshake (uint8_t opcode, int channel); // WSF, RQF, ACK, EOF, ERR, RJC
    static Bytes buildDAT (int channel, const std::array<Patch, 4>& tones);

    // ---- Channel messages the unit recognises (section 2) ---------------------------
    static Bytes programChange (int channel, int program);     // 0-63 memory/cartridge, 64-127 preset
    static Bytes controlChange (int channel, int cc, int value);
    static Bytes modulation (int channel, int v)        { return controlChange (channel, 1, v); }
    static Bytes portamentoTime (int channel, int v)    { return controlChange (channel, 5, v); }
    static Bytes mainVolume (int channel, int v)        { return controlChange (channel, 7, v); }
    static Bytes hold (int channel, bool on)            { return controlChange (channel, 64, on ? 127 : 0); }
    static Bytes portamento (int channel, bool on)      { return controlChange (channel, 65, on ? 127 : 0); }
    static Bytes localControl (int channel, bool on)    { return controlChange (channel, 122, on ? 127 : 0); }
    static Bytes allNotesOff (int channel)              { return controlChange (channel, 123, 0); }
    static Bytes polyOn (int channel)                   { return controlChange (channel, 127, 0); }
    /** MONO ON with m = 1. JU-2: recognised as MONO with CHORD MEMORY on (mode message table, p.48).
        Mode messages are also recognised as ALL NOTES OFF. */
    static Bytes monoOn (int channel)                   { return controlChange (channel, 126, 1); }
    static Bytes channelAftertouch (int channel, int v);
    static Bytes pitchBend (int channel, int value14);  // 0..16383, centre 8192
    static Bytes noteOn (int channel, int note, int velocity);
    static Bytes noteOff (int channel, int note);

    // ---- Decoding --------------------------------------------------------------------
    static DecodedMessage decode (const uint8_t* data, size_t size);
    static DecodedMessage decode (const Bytes& b) { return decode (b.data(), b.size()); }

    // ---- Helpers ---------------------------------------------------------------------
    static void appendNibbles (Bytes& out, const ToneData& d); // low nibble first
    static ToneData readNibbles (const uint8_t* src);          // 64 nibble bytes -> 32 bytes
    static uint8_t checksum (const uint8_t* data, size_t size); // value making the 7-bit sum 0
    static bool isAlphaJunoSysEx (const uint8_t* data, size_t size);
    static std::string describe (const uint8_t* data, size_t size); // for the MIDI monitor
};

} // namespace aj
