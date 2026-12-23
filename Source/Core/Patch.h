// Patch (Roland "TONE") with conversion to and from the 32-byte TONE data format
// (JU-2 MIDI Implementation, section 3.3 "TONE data format").
#pragma once

#include "Parameters.h"
#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace aj
{

constexpr int kToneNameLength = 10;
constexpr int kToneDataBytes  = 32;

using ToneData = std::array<uint8_t, kToneDataBytes>;

/** Tone-name character set (section 3.2, parameters 36-45): 6-bit codes 0..63. */
char toneCharFromCode (int code);
int  toneCodeFromChar (char c);          // characters outside the set map to space (62)
std::string sanitiseToneName (const std::string& s); // pads / truncates to 10 legal characters

struct Patch
{
    std::array<int, NUM_TONE_PARAMS> values {}; // panel values (see Parameters.h)
    std::string name = "INIT TONE ";

    static Patch initPatch();

    int  get (int id) const            { return values[(size_t) id]; }
    void set (int id, int v)           { values[(size_t) id] = clampParam (id, v); }

    bool operator== (const Patch& o) const { return values == o.values && name == o.name; }
    bool operator!= (const Patch& o) const { return ! (*this == o); }

    /** Pack into the 32-byte TONE data format used by Bulk Dump and handshake DAT. */
    ToneData toToneData() const;
    static Patch fromToneData (const ToneData& d);
};

} // namespace aj
