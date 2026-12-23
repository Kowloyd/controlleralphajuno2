// ALPHA JUNO EDITOR — PROFESSIONAL EDITION
// Parameter model for the Roland Alpha Juno 1 / Alpha Juno 2 (JU-1 / JU-2).
//
// Source: Roland "JU-2 MIDI Implementation", Version 1.1, Jan. 27 1986
// (Owner's Manual pp. 48-50) and the Parameter Table (pp. 40-42).
// Parameter numbers are the IPR parameter numbers 0..35.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace aj
{

enum class Section : uint8_t { DCO, VCF, VCA, LFO, ENV, CHORUS, PERFORMANCE };

enum ParamId : int
{
    DCO_ENV_MODE      = 0,
    VCF_ENV_MODE      = 1,
    VCA_ENV_MODE      = 2,
    DCO_WAVE_PULSE    = 3,
    DCO_WAVE_SAW      = 4,
    DCO_WAVE_SUB      = 5,
    DCO_RANGE         = 6,
    DCO_SUB_LEVEL     = 7,
    DCO_NOISE_LEVEL   = 8,
    HPF_CUTOFF        = 9,
    CHORUS_SWITCH     = 10,
    DCO_LFO_DEPTH     = 11,
    DCO_ENV_DEPTH     = 12,
    DCO_AFTER_DEPTH   = 13,
    DCO_PW_PWM_DEPTH  = 14,
    DCO_PWM_RATE      = 15,
    VCF_CUTOFF        = 16,
    VCF_RESONANCE     = 17,
    VCF_LFO_DEPTH     = 18,
    VCF_ENV_DEPTH     = 19,
    VCF_KEY_FOLLOW    = 20,
    VCF_AFTER_DEPTH   = 21,
    VCA_LEVEL         = 22,
    VCA_AFTER_DEPTH   = 23,
    LFO_RATE          = 24,
    LFO_DELAY         = 25,
    ENV_T1            = 26,
    ENV_L1            = 27,
    ENV_T2            = 28,
    ENV_L2            = 29,
    ENV_T3            = 30,
    ENV_L3            = 31,
    ENV_T4            = 32,
    ENV_KEY_FOLLOW    = 33,
    CHORUS_RATE       = 34,
    BENDER_RANGE      = 35,
    NUM_TONE_PARAMS   = 36
};

/** How the parameter is represented on the hardware. */
enum class Resolution : uint8_t
{
    Bits7,   // 0..127 everywhere
    Bits4,   // panel 0..15, stored as a nibble in TONE data, 0..127 in IPR/APR (see MIDI_PROTOCOL.md)
    Enum     // small integer range, identical in panel, IPR/APR and TONE data
};

struct ParamDef
{
    int id;
    const char* key;          // stable identifier (presets, automation)
    const char* name;         // full name
    const char* lcd;          // panel display abbreviation (Owner's Manual p.40-42)
    Section section;
    int minValue;             // panel/display range
    int maxValue;
    Resolution resolution;
    std::vector<std::string> valueLabels; // for Enum parameters
};

const std::array<ParamDef, NUM_TONE_PARAMS>& toneParams();
const ParamDef& paramDef (int id);
int paramIdFromKey (const std::string& key);

/** Panel value (as stored in the model) -> value transmitted in IPR / APR. */
uint8_t toMidiValue (int id, int panelValue);
/** Value received in IPR / APR -> panel value. */
int fromMidiValue (int id, uint8_t midiValue);

int clampParam (int id, int value);
std::string formatValue (int id, int value);
const char* sectionName (Section s);

} // namespace aj
