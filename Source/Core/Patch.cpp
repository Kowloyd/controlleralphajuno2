#include "Patch.h"

namespace aj
{

char toneCharFromCode (int code)
{
    code &= 0x3f;
    if (code < 26)  return (char) ('A' + code);
    if (code < 52)  return (char) ('a' + code - 26);
    if (code < 62)  return (char) ('0' + code - 52);
    if (code == 62) return ' ';
    return '-';
}

int toneCodeFromChar (char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return 26 + (c - 'a');
    if (c >= '0' && c <= '9') return 52 + (c - '0');
    if (c == '-')             return 63;
    return 62;
}

std::string sanitiseToneName (const std::string& s)
{
    std::string out;
    for (int i = 0; i < kToneNameLength; ++i)
        out += toneCharFromCode (toneCodeFromChar (i < (int) s.size() ? s[(size_t) i] : ' '));
    return out;
}

Patch Patch::initPatch()
{
    Patch p;
    p.set (DCO_ENV_MODE, 0);   p.set (VCF_ENV_MODE, 0);   p.set (VCA_ENV_MODE, 0);
    p.set (DCO_WAVE_PULSE, 0); p.set (DCO_WAVE_SAW, 1);   p.set (DCO_WAVE_SUB, 0);
    p.set (DCO_RANGE, 1);      p.set (DCO_SUB_LEVEL, 0);  p.set (DCO_NOISE_LEVEL, 0);
    p.set (HPF_CUTOFF, 0);     p.set (CHORUS_SWITCH, 0);
    p.set (DCO_LFO_DEPTH, 0);  p.set (DCO_ENV_DEPTH, 0);  p.set (DCO_AFTER_DEPTH, 0);
    p.set (DCO_PW_PWM_DEPTH, 0); p.set (DCO_PWM_RATE, 0);
    p.set (VCF_CUTOFF, 127);   p.set (VCF_RESONANCE, 0);  p.set (VCF_LFO_DEPTH, 0);
    p.set (VCF_ENV_DEPTH, 0);  p.set (VCF_KEY_FOLLOW, 0); p.set (VCF_AFTER_DEPTH, 0);
    p.set (VCA_LEVEL, 100);    p.set (VCA_AFTER_DEPTH, 0);
    p.set (LFO_RATE, 64);      p.set (LFO_DELAY, 0);
    p.set (ENV_T1, 0);  p.set (ENV_L1, 127); p.set (ENV_T2, 0); p.set (ENV_L2, 127);
    p.set (ENV_T3, 0);  p.set (ENV_L3, 127); p.set (ENV_T4, 20);
    p.set (ENV_KEY_FOLLOW, 0); p.set (CHORUS_RATE, 64); p.set (BENDER_RANGE, 2);
    p.name = "INIT TONE ";
    return p;
}

namespace
{
    // 7-bit values stored in bits 6..0 of bytes 3..20, in this order (TONE data format table).
    constexpr int kSevenBitOrder[18] = {
        DCO_LFO_DEPTH, DCO_ENV_DEPTH, DCO_PW_PWM_DEPTH, DCO_PWM_RATE, VCF_CUTOFF, VCF_RESONANCE,
        VCF_ENV_DEPTH, VCF_LFO_DEPTH, VCA_LEVEL, LFO_RATE, LFO_DELAY,
        ENV_T1, ENV_L1, ENV_T2, ENV_L2, ENV_T3, ENV_L3, ENV_T4
    };

    // Switch bits b00..b22 (b00 lives in byte 4 bit 7, ..., b22 in byte 26 bit 7).
    // Each field: parameter, first bit index (MSB of the field), width.
    struct SwitchField { int param; int firstBit; int width; };
    constexpr SwitchField kSwitchFields[] = {
        { CHORUS_SWITCH,   0, 1 },
        { DCO_ENV_MODE,    1, 2 },
        { VCF_ENV_MODE,    3, 2 },
        { VCA_ENV_MODE,    5, 2 },
        { DCO_WAVE_SUB,    7, 3 },
        { DCO_WAVE_SAW,   10, 3 },
        { DCO_WAVE_PULSE, 13, 2 },
        { HPF_CUTOFF,     15, 2 },
        { DCO_RANGE,      17, 2 },
        { DCO_SUB_LEVEL,  19, 2 },
        { DCO_NOISE_LEVEL,21, 2 },
    };

    int switchBitByte (int bit) { return 4 + bit; } // b00 -> byte 4 ... b22 -> byte 26
}

ToneData Patch::toToneData() const
{
    ToneData d {};
    d[0] = (uint8_t) ((get (DCO_AFTER_DEPTH) & 0x0f) << 4 | (get (VCF_KEY_FOLLOW) & 0x0f));
    d[1] = (uint8_t) ((get (VCF_AFTER_DEPTH) & 0x0f) << 4 | (get (VCA_AFTER_DEPTH) & 0x0f));
    d[2] = (uint8_t) ((get (ENV_KEY_FOLLOW)  & 0x0f) << 4 | (get (BENDER_RANGE)    & 0x0f));

    for (int i = 0; i < 18; ++i)
        d[(size_t) (3 + i)] = (uint8_t) (get (kSevenBitOrder[i]) & 0x7f);

    for (auto& f : kSwitchFields)
    {
        const int v = get (f.param);
        for (int b = 0; b < f.width; ++b)
        {
            const int bitValue = (v >> (f.width - 1 - b)) & 1;
            d[(size_t) switchBitByte (f.firstBit + b)] |= (uint8_t) (bitValue << 7);
        }
    }

    const auto nm = sanitiseToneName (name);
    for (int i = 0; i < 6; ++i)                       // name chars 1..6: bytes 21..26 bits 5..0
        d[(size_t) (21 + i)] |= (uint8_t) toneCodeFromChar (nm[(size_t) i]);

    const int chorusRate = get (CHORUS_RATE) & 0x7f;  // c7..c0 spread over bytes 27..30 bits 7,6
    for (int i = 0; i < 4; ++i)
    {
        const int hi = (chorusRate >> (2 * i + 1)) & 1;
        const int lo = (chorusRate >> (2 * i)) & 1;
        d[(size_t) (27 + i)] = (uint8_t) (hi << 7 | lo << 6 | toneCodeFromChar (nm[(size_t) (6 + i)]));
    }
    d[31] = 0; // dummy
    return d;
}

Patch Patch::fromToneData (const ToneData& d)
{
    Patch p;
    p.set (DCO_AFTER_DEPTH, d[0] >> 4); p.set (VCF_KEY_FOLLOW,  d[0] & 0x0f);
    p.set (VCF_AFTER_DEPTH, d[1] >> 4); p.set (VCA_AFTER_DEPTH, d[1] & 0x0f);
    p.set (ENV_KEY_FOLLOW,  d[2] >> 4); p.set (BENDER_RANGE,    d[2] & 0x0f);

    for (int i = 0; i < 18; ++i)
        p.set (kSevenBitOrder[i], d[(size_t) (3 + i)] & 0x7f);

    for (auto& f : kSwitchFields)
    {
        int v = 0;
        for (int b = 0; b < f.width; ++b)
            v = (v << 1) | ((d[(size_t) switchBitByte (f.firstBit + b)] >> 7) & 1);
        p.set (f.param, v);
    }

    std::string nm;
    for (int i = 0; i < 6; ++i)  nm += toneCharFromCode (d[(size_t) (21 + i)] & 0x3f);
    int chorusRate = 0;
    for (int i = 0; i < 4; ++i)
    {
        nm += toneCharFromCode (d[(size_t) (27 + i)] & 0x3f);
        chorusRate |= ((d[(size_t) (27 + i)] >> 7) & 1) << (2 * i + 1);
        chorusRate |= ((d[(size_t) (27 + i)] >> 6) & 1) << (2 * i);
    }
    p.set (CHORUS_RATE, chorusRate);
    p.name = nm;
    return p;
}

} // namespace aj
