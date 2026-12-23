#include "Parameters.h"
#include <algorithm>
#include <cstdio>

namespace aj
{

const std::array<ParamDef, NUM_TONE_PARAMS>& toneParams()
{
    static const std::vector<std::string> envModeDcoVcf3 { "Normal", "Inverted", "Normal + Dyn", "Inverted + Dyn" };
    static const std::array<ParamDef, NUM_TONE_PARAMS> defs {{
        { DCO_ENV_MODE,     "dcoEnvMode",   "DCO ENV Mode",            "DCO ENV",  Section::DCO, 0, 3,   Resolution::Enum, envModeDcoVcf3 },
        { VCF_ENV_MODE,     "vcfEnvMode",   "VCF ENV Mode",            "VCF ENV",  Section::VCF, 0, 3,   Resolution::Enum, { "Normal", "Inverted", "Normal + Dyn", "Dynamics" } },
        { VCA_ENV_MODE,     "vcaEnvMode",   "VCA ENV Mode",            "VCA ENV",  Section::VCA, 0, 3,   Resolution::Enum, { "ENV", "Gate", "ENV + Dyn", "Gate + Dyn" } },
        { DCO_WAVE_PULSE,   "dcoPulse",     "DCO Pulse Waveform",      "PULSE",    Section::DCO, 0, 3,   Resolution::Enum, { "Off", "1", "2", "3" } },
        { DCO_WAVE_SAW,     "dcoSaw",       "DCO Sawtooth Waveform",   "SAWTOOTH", Section::DCO, 0, 5,   Resolution::Enum, { "Off", "1", "2", "3", "4", "5" } },
        { DCO_WAVE_SUB,     "dcoSub",       "DCO Sub Osc Waveform",    "SUB",      Section::DCO, 0, 5,   Resolution::Enum, { "0", "1", "2", "3", "4", "5" } },
        { DCO_RANGE,        "dcoRange",     "DCO Range",               "DCO RNG",  Section::DCO, 0, 3,   Resolution::Enum, { "4'", "8'", "16'", "32'" } },
        { DCO_SUB_LEVEL,    "dcoSubLevel",  "DCO Sub Osc Level",       "SUB LEVL", Section::DCO, 0, 3,   Resolution::Enum, { "0", "1", "2", "3" } },
        { DCO_NOISE_LEVEL,  "dcoNoise",     "DCO Noise Level",         "NOIS LVL", Section::DCO, 0, 3,   Resolution::Enum, { "0", "1", "2", "3" } },
        { HPF_CUTOFF,       "hpfCutoff",    "HPF Cutoff Frequency",    "HPF FREQ", Section::VCF, 0, 3,   Resolution::Enum, { "0", "1", "2", "3" } },
        { CHORUS_SWITCH,    "chorus",       "Chorus",                  "CHORUS",   Section::CHORUS, 0, 1, Resolution::Enum, { "Off", "On" } },
        { DCO_LFO_DEPTH,    "dcoLfoDepth",  "DCO LFO Depth",           "DCO LFO",  Section::DCO, 0, 127, Resolution::Bits7, {} },
        { DCO_ENV_DEPTH,    "dcoEnvDepth",  "DCO ENV Depth",           "DCO ENV",  Section::DCO, 0, 127, Resolution::Bits7, {} },
        { DCO_AFTER_DEPTH,  "dcoAfter",     "DCO Aftertouch Sens.",    "DCO AFTR", Section::DCO, 0, 15,  Resolution::Bits4, {} },
        { DCO_PW_PWM_DEPTH, "dcoPwPwm",     "DCO PW/PWM Depth",        "PW/PWM",   Section::DCO, 0, 127, Resolution::Bits7, {} },
        { DCO_PWM_RATE,     "dcoPwmRate",   "DCO PWM Rate",            "PWM RATE", Section::DCO, 0, 127, Resolution::Bits7, {} },
        { VCF_CUTOFF,       "vcfCutoff",    "VCF Cutoff Frequency",    "VCF FREQ", Section::VCF, 0, 127, Resolution::Bits7, {} },
        { VCF_RESONANCE,    "vcfReso",      "VCF Resonance",           "VCF RESO", Section::VCF, 0, 127, Resolution::Bits7, {} },
        { VCF_LFO_DEPTH,    "vcfLfoDepth",  "VCF LFO Depth",           "VCF LFO",  Section::VCF, 0, 127, Resolution::Bits7, {} },
        { VCF_ENV_DEPTH,    "vcfEnvDepth",  "VCF ENV Depth",           "VCF ENV",  Section::VCF, 0, 127, Resolution::Bits7, {} },
        { VCF_KEY_FOLLOW,   "vcfKeyFollow", "VCF Keyboard Follow",     "VCF KYBD", Section::VCF, 0, 15,  Resolution::Bits4, {} },
        { VCF_AFTER_DEPTH,  "vcfAfter",     "VCF Aftertouch Sens.",    "VCF AFTR", Section::VCF, 0, 15,  Resolution::Bits4, {} },
        { VCA_LEVEL,        "vcaLevel",     "VCA Level",               "VCA LEVL", Section::VCA, 0, 127, Resolution::Bits7, {} },
        { VCA_AFTER_DEPTH,  "vcaAfter",     "VCA Aftertouch Sens.",    "VCA AFTR", Section::VCA, 0, 15,  Resolution::Bits4, {} },
        { LFO_RATE,         "lfoRate",      "LFO Rate",                "LFO RATE", Section::LFO, 0, 127, Resolution::Bits7, {} },
        { LFO_DELAY,        "lfoDelay",     "LFO Delay Time",          "LFO DELY", Section::LFO, 0, 127, Resolution::Bits7, {} },
        { ENV_T1,           "envT1",        "ENV Time 1 (Attack)",     "ENV T1",   Section::ENV, 0, 127, Resolution::Bits7, {} },
        { ENV_L1,           "envL1",        "ENV Level 1 (Attack)",    "ENV L1",   Section::ENV, 0, 127, Resolution::Bits7, {} },
        { ENV_T2,           "envT2",        "ENV Time 2 (Break)",      "ENV T2",   Section::ENV, 0, 127, Resolution::Bits7, {} },
        { ENV_L2,           "envL2",        "ENV Level 2 (Break)",     "ENV L2",   Section::ENV, 0, 127, Resolution::Bits7, {} },
        { ENV_T3,           "envT3",        "ENV Time 3 (Decay)",      "ENV T3",   Section::ENV, 0, 127, Resolution::Bits7, {} },
        { ENV_L3,           "envL3",        "ENV Level 3 (Sustain)",   "ENV L3",   Section::ENV, 0, 127, Resolution::Bits7, {} },
        { ENV_T4,           "envT4",        "ENV Time 4 (Release)",    "ENV T4",   Section::ENV, 0, 127, Resolution::Bits7, {} },
        { ENV_KEY_FOLLOW,   "envKeyFollow", "ENV Keyboard Follow",     "ENV KYBD", Section::ENV, 0, 15,  Resolution::Bits4, {} },
        { CHORUS_RATE,      "chorusRate",   "Chorus Rate",             "CRS RATE", Section::CHORUS, 0, 127, Resolution::Bits7, {} },
        { BENDER_RANGE,     "benderRange",  "DCO Bender Range",        "DCO BEND", Section::DCO, 0, 12,  Resolution::Enum, {} },
    }};
    return defs;
}

const ParamDef& paramDef (int id)
{
    return toneParams()[(size_t) std::clamp (id, 0, NUM_TONE_PARAMS - 1)];
}

int paramIdFromKey (const std::string& key)
{
    for (auto& d : toneParams())
        if (key == d.key)
            return d.id;
    return -1;
}

int clampParam (int id, int value)
{
    const auto& d = paramDef (id);
    return std::clamp (value, d.minValue, d.maxValue);
}

uint8_t toMidiValue (int id, int panelValue)
{
    const auto& d = paramDef (id);
    const int v = clampParam (id, panelValue);
    if (d.resolution == Resolution::Bits4)
        return (uint8_t) ((v << 3) | (v >> 1)); // 0..15 -> 0..127, exact inverse of >> 3
    return (uint8_t) v;
}

int fromMidiValue (int id, uint8_t midiValue)
{
    const auto& d = paramDef (id);
    const int m = midiValue & 0x7f;
    if (d.resolution == Resolution::Bits4)
        return m >> 3;
    return clampParam (id, m);
}

std::string formatValue (int id, int value)
{
    const auto& d = paramDef (id);
    value = clampParam (id, value);
    if (! d.valueLabels.empty())
        return d.valueLabels[(size_t) (value - d.minValue)];
    if (id == DCO_PWM_RATE && value == 0)
        return "PW Manual";
    char buf[8];
    std::snprintf (buf, sizeof (buf), "%02d", value);
    return buf;
}

const char* sectionName (Section s)
{
    switch (s)
    {
        case Section::DCO:         return "DCO";
        case Section::VCF:         return "VCF";
        case Section::VCA:         return "VCA";
        case Section::LFO:         return "LFO";
        case Section::ENV:         return "ENV";
        case Section::CHORUS:      return "CHORUS";
        case Section::PERFORMANCE: return "PERFORMANCE";
    }
    return "";
}

} // namespace aj
