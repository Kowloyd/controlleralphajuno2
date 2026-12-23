// Original factory presets of ALPHA JUNO EDITOR (programmed for this project; they are
// not copies of Roland's factory tones). The factory bank has 500 slots:
//   * slots 1-25  : hand-programmed tones (table below)
//   * slots 26-500: deterministic variations of those tones ("<PREFIX> NNN"), generated with a
//                   fixed-seed xorshift generator so every platform builds the identical bank.
// Roland factory banks owned by the user can be imported as .syx files.
#include "PresetLibrary.h"
#include <algorithm>
#include <cstdio>
#include <map>

namespace aj
{

namespace
{
    struct Spec
    {
        const char* name;
        const char* category;
        std::vector<std::string> tags;
        // DCO
        int pulse, saw, sub, range, subLvl, noise, pwDepth, pwmRate, dcoLfo, dcoEnv, dcoEnvMode, dcoAfter, bend;
        // VCF
        int hpf, cutoff, reso, vcfEnv, vcfEnvMode, vcfLfo, vcfKey, vcfAfter;
        // VCA
        int vcaLevel, vcaEnvMode, vcaAfter;
        // LFO
        int lfoRate, lfoDelay;
        // ENV
        int t1, l1, t2, l2, t3, l3, t4, envKey;
        // Chorus
        int chorus, chorusRate;
    };

    /** Portable deterministic generator (std distributions differ between standard libraries). */
    struct XorShift
    {
        uint32_t s;
        uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        int range (int lo, int hi) { return lo + (int) (next() % (uint32_t) (hi - lo + 1)); }
        bool chance (int oneIn) { return next() % (uint32_t) oneIn == 0; }
    };

    const char* prefixFor (const std::string& category)
    {
        if (category == "Bass")           return "BASS";
        if (category == "Synth Bass")     return "SYNBASS";
        if (category == "Analog Lead")    return "LEAD";
        if (category == "Pad")            return "PAD";
        if (category == "Strings")        return "STRINGS";
        if (category == "Brass")          return "BRASS";
        if (category == "Organ")          return "ORGAN";
        if (category == "Electric Piano") return "EPIANO";
        if (category == "Pluck")          return "PLUCK";
        if (category == "FX")             return "FX";
        if (category == "Experimental")   return "EXPERI";
        return "TONE";
    }

    /** Vary a hand-programmed tone while keeping its character and keeping it playable. */
    Patch vary (const Patch& base, XorShift& rng, int amount)
    {
        Patch p = base;
        for (int id = 0; id < NUM_TONE_PARAMS; ++id)
        {
            const auto& d = paramDef (id);
            if (d.resolution == Resolution::Bits7)
                p.set (id, base.get (id) + rng.range (-amount, amount));
            else if (d.resolution == Resolution::Bits4)
                p.set (id, base.get (id) + rng.range (-2, 2));
        }
        // occasional changes of the oscillator recipe; ranges, env modes and HPF keep the character
        if (rng.chance (5)) p.set (DCO_WAVE_PULSE, base.get (DCO_WAVE_PULSE) + rng.range (-1, 1));
        if (rng.chance (5)) p.set (DCO_WAVE_SAW,   base.get (DCO_WAVE_SAW) + rng.range (-1, 1));
        if (rng.chance (6)) p.set (DCO_WAVE_SUB,   rng.range (0, 5));
        if (rng.chance (6)) p.set (DCO_SUB_LEVEL,  base.get (DCO_SUB_LEVEL) + rng.range (-1, 1));
        if (rng.chance (8)) p.set (CHORUS_SWITCH,  1 - base.get (CHORUS_SWITCH));

        // playability: audible level, filter not closed, release not endless, a sound source
        p.set (VCA_LEVEL, std::max (p.get (VCA_LEVEL), 85));
        p.set (VCF_CUTOFF, std::max (p.get (VCF_CUTOFF), 18));
        p.set (VCF_RESONANCE, std::min (p.get (VCF_RESONANCE), 115));
        p.set (ENV_T4, std::min (p.get (ENV_T4), 110));
        if (p.get (DCO_WAVE_PULSE) == 0 && p.get (DCO_WAVE_SAW) == 0 && p.get (DCO_SUB_LEVEL) == 0 && p.get (DCO_NOISE_LEVEL) == 0)
            p.set (DCO_WAVE_SAW, 1);
        if (p.get (VCA_ENV_MODE) % 2 == 0 && p.get (ENV_L1) < 40) p.set (ENV_L1, 100);
        return p;
    }

    void appendVariations (std::vector<Preset>& out, int total)
    {
        std::vector<size_t> bases;
        for (size_t i = 0; i < out.size(); ++i)
            if (out[i].category != "Other") bases.push_back (i);
        if (bases.empty()) return;

        XorShift rng { 0x414A5532u }; // "AJU2"
        std::map<std::string, int> counter;
        size_t k = 0;
        while ((int) out.size() < total)
        {
            const Preset& base = out[bases[k % bases.size()]];
            const int round = (int) (k / bases.size());
            Preset p = base;
            p.patch = vary (base.patch, rng, 6 + (round % 5) * 5);    // 6, 11, 16, 21, 26
            const int n = ++counter[base.category];
            char name[32];
            std::snprintf (name, sizeof (name), "%s %02d", prefixFor (base.category), n); // <= 10 characters
            p.patch.name = sanitiseToneName (name);
            char id[32];
            std::snprintf (id, sizeof (id), "factory-gen-%03d", (int) out.size() + 1);
            p.id = id;
            p.tags = base.tags;
            p.tags.push_back ("Variation");
            p.notes = "Variation of " + std::string (base.patch.name);
            out.push_back (p);
            ++k;
        }
    }

    Preset make (const Spec& s)
    {
        Preset p;
        p.id = std::string ("factory-") + s.name;
        for (auto& c : p.id) if (c == ' ') c = '-';
        p.factory = true;
        p.category = s.category;
        p.tags = s.tags;
        p.author = "Alpha Juno Editor";
        p.created = p.modified = "2026-12-19T00:00:00Z";
        auto& t = p.patch;
        t = Patch::initPatch();
        t.name = sanitiseToneName (s.name);
        t.set (DCO_WAVE_PULSE, s.pulse); t.set (DCO_WAVE_SAW, s.saw); t.set (DCO_WAVE_SUB, s.sub);
        t.set (DCO_RANGE, s.range); t.set (DCO_SUB_LEVEL, s.subLvl); t.set (DCO_NOISE_LEVEL, s.noise);
        t.set (DCO_PW_PWM_DEPTH, s.pwDepth); t.set (DCO_PWM_RATE, s.pwmRate); t.set (DCO_LFO_DEPTH, s.dcoLfo);
        t.set (DCO_ENV_DEPTH, s.dcoEnv); t.set (DCO_ENV_MODE, s.dcoEnvMode); t.set (DCO_AFTER_DEPTH, s.dcoAfter);
        t.set (BENDER_RANGE, s.bend);
        t.set (HPF_CUTOFF, s.hpf); t.set (VCF_CUTOFF, s.cutoff); t.set (VCF_RESONANCE, s.reso);
        t.set (VCF_ENV_DEPTH, s.vcfEnv); t.set (VCF_ENV_MODE, s.vcfEnvMode); t.set (VCF_LFO_DEPTH, s.vcfLfo);
        t.set (VCF_KEY_FOLLOW, s.vcfKey); t.set (VCF_AFTER_DEPTH, s.vcfAfter);
        t.set (VCA_LEVEL, s.vcaLevel); t.set (VCA_ENV_MODE, s.vcaEnvMode); t.set (VCA_AFTER_DEPTH, s.vcaAfter);
        t.set (LFO_RATE, s.lfoRate); t.set (LFO_DELAY, s.lfoDelay);
        t.set (ENV_T1, s.t1); t.set (ENV_L1, s.l1); t.set (ENV_T2, s.t2); t.set (ENV_L2, s.l2);
        t.set (ENV_T3, s.t3); t.set (ENV_L3, s.l3); t.set (ENV_T4, s.t4); t.set (ENV_KEY_FOLLOW, s.envKey);
        t.set (CHORUS_SWITCH, s.chorus); t.set (CHORUS_RATE, s.chorusRate);
        return p;
    }
}

std::vector<Preset> makeFactoryPresets()
{
    //            name          category          tags
    //            pul saw sub rng sl  ns  pw  pwmR dLfo dEnv dEM dAf bnd | hpf cut res vEnv vEM vLfo vKey vAf | lvl aEM aAf | lRate lDel | t1  l1  t2  l2  t3  l3  t4 eKey | ch chR
    const std::vector<Spec> specs {
        { "INIT TONE",  "Other",          { "Init" },
                       0, 1, 0, 1, 0, 0, 0,  0,   0,   0,  0,  0,  2,   0, 127, 0,  0,  0,  0,  0,  0,  100, 0, 0,   64,  0,   0, 127,  0, 127,  0, 127, 20, 0,  0, 64 },
        { "WARM BASS",  "Bass",           { "Analog", "Mono-ish" },
                       0, 1, 1, 2, 2, 0, 0,  0,   0,   0,  0,  0,  2,   0, 38, 30, 70,  0,  0,  8,  0,  110, 0, 0,   60,  0,   0, 127, 40,  80, 60,  60, 18, 0,  0, 64 },
        { "SUB PULSE",  "Synth Bass",     { "Punchy" },
                       1, 0, 1, 2, 3, 0, 70, 0,   0,   0,  0,  0,  2,   0, 30, 50, 85,  0,  0,  6,  0,  115, 0, 0,   60,  0,   0, 127, 25,  50, 45,  30, 12, 2,  0, 64 },
        { "PWM BASS",   "Synth Bass",     { "PWM" },
                       3, 0, 0, 2, 1, 0, 60, 40,  0,   0,  0,  0,  2,   0, 45, 20, 55,  0,  0,  8,  0,  108, 0, 0,   70,  0,   0, 127, 50,  90, 55,  70, 16, 0,  0, 64 },
        { "ACID LINE",  "Synth Bass",     { "Resonant", "Squelch" },
                       0, 1, 0, 2, 0, 0, 0,  0,   0,   0,  0,  0,  2,   0, 20, 105,100, 0,  0,  9,  0,  112, 0, 0,   60,  0,   0, 127, 30,  20, 40,   0, 10, 0,  0, 64 },
        { "SOFT LEAD",  "Analog Lead",    { "Vibrato" },
                       0, 1, 0, 1, 0, 0, 0,  0,  12,   0,  0,  4,  2,   0, 80, 25, 30,  0,  0, 10,  4,  105, 0, 6,   78, 70,  10, 127, 30, 110, 70, 100, 40, 0,  1, 50 },
        { "SQUARE LD",  "Analog Lead",    { "Hollow" },
                       2, 0, 0, 1, 0, 0, 0,  0,  10,   0,  0,  2,  2,   0, 90, 35, 25,  0,  0, 10,  2,  105, 0, 4,   80, 60,   5, 127, 30, 115, 60, 105, 35, 0,  0, 64 },
        { "SYNC SWEEP", "Analog Lead",    { "Env pitch" },
                       0, 3, 0, 1, 0, 0, 0,  0,   0,  50,  0,  0,  2,   0, 95, 45, 20,  0,  0,  8,  0,  105, 0, 0,   70,  0,  10, 127, 70,  60, 70,  50, 30, 0,  0, 64 },
        { "JUNO STRGS", "Strings",        { "Chorus", "Ensemble" },
                       0, 1, 0, 1, 0, 0, 0,  0,   4,   0,  0,  0,  2,   1, 75, 10, 25,  0,  6,  6,  0,   98, 0, 0,   72, 40,  55, 127, 70, 110, 80, 100, 70, 0,  1, 70 },
        { "SLOW PAD",   "Pad",            { "Evolving" },
                       3, 1, 0, 1, 0, 0, 50, 25,  0,   0,  0,  0,  2,   1, 60, 20, 40,  0, 10,  5,  4,  100, 0, 0,   35, 80,  90, 127, 90, 110, 90, 100, 95, 0,  1, 40 },
        { "AIR PAD",    "Pad",            { "Airy", "Noise" },
                       0, 1, 0, 0, 0, 1, 0,  0,   0,   0,  0,  0,  2,   2, 85, 15, 20,  0, 12,  6,  0,   95, 0, 0,   40, 90,  85, 127, 90, 115, 80, 105, 90, 0,  1, 30 },
        { "DARK PAD",   "Pad",            { "Dark", "Sub" },
                       1, 1, 1, 2, 1, 0, 40, 30,  0,   0,  0,  0,  2,   0, 40, 25, 35,  0,  8,  4,  0,  100, 0, 0,   30, 70,  85, 120, 95, 100, 90,  95, 95, 0,  1, 45 },
        { "BRASS STAB", "Brass",          { "Stab" },
                       0, 1, 0, 1, 0, 0, 0,  0,   0,   6,  0,  0,  2,   0, 50, 10, 70,  2,  0,  8,  6,  110, 2, 4,   64,  0,  15, 127, 40,  95, 45,  80, 30, 0,  1, 64 },
        { "SOFT BRASS", "Brass",          { "Swell" },
                       0, 1, 0, 1, 0, 0, 0,  0,   6,   4,  0,  0,  2,   0, 45, 15, 60,  0,  0,  8,  4,  105, 0, 4,   74, 60,  45, 127, 60, 105, 60,  95, 45, 0,  1, 55 },
        { "DRAW ORGAN", "Organ",          { "Gate" },
                       2, 0, 1, 1, 2, 0, 0,  0,   0,   0,  0,  0,  2,   1, 100, 0,  0,  0,  0, 10,  0,  100, 1, 0,   64,  0,   0, 127,  0, 127,  0, 127,  5, 0,  1, 85 },
        { "PERC ORGAN", "Organ",          { "Percussive" },
                       2, 1, 0, 1, 1, 0, 0,  0,   0,   0,  0,  0,  2,   1, 80, 10, 40,  0,  0, 10,  0,  100, 0, 0,   64,  0,   0, 127, 25, 100, 50, 100,  8, 0,  1, 80 },
        { "E PIANO",    "Electric Piano", { "Tine" },
                       1, 0, 0, 1, 0, 0, 30, 0,   0,   0,  0,  0,  2,   1, 55, 15, 55,  2,  0, 10,  0,  110, 2, 0,   70,  0,   0, 127, 50,  80, 80,  20, 50, 6,  1, 60 },
        { "WURLY TONE", "Electric Piano", { "Bark" },
                       3, 0, 0, 1, 0, 0, 20, 0,   0,   0,  0,  0,  2,   1, 50, 30, 60,  2,  0,  9,  4,  110, 2, 0,   70,  0,   0, 127, 45,  70, 75,  15, 45, 5,  0, 64 },
        { "PLUCK",      "Pluck",          { "Short" },
                       0, 1, 0, 1, 0, 0, 0,  0,   0,   0,  0,  0,  2,   1, 40, 40, 80,  0,  0, 10,  0,  110, 0, 0,   64,  0,   0, 127, 35,  0, 35,   0, 30, 6,  1, 64 },
        { "HARP PLUCK", "Pluck",          { "Bright" },
                       1, 1, 0, 0, 0, 0, 20, 0,   0,   0,  0,  0,  2,   2, 60, 20, 60,  2,  0, 12,  0,  108, 2, 0,   64,  0,   0, 127, 60,  10, 60,   0, 55, 4,  1, 70 },
        { "HOOVER",     "FX",             { "Rave", "Classic" },
                       3, 4, 0, 1, 2, 0, 80, 90,  0,  40,  1,  0,  2,   0, 70, 30, 50,  0,  0,  8,  0,  110, 0, 0,   90,  0,  20, 127, 60,  90, 60,  80, 50, 0,  1, 110 },
        { "WIND NOISE", "FX",             { "Noise" },
                       0, 0, 0, 1, 0, 3, 0,  0,   0,   0,  0,  0,  2,   0, 50, 90, 40,  0, 60,  0,  6,  100, 0, 0,   20, 0,   90, 127, 80, 100, 90,  90, 95, 0,  1, 20 },
        { "LASER ZAP",  "FX",             { "Pitch env" },
                       2, 0, 0, 0, 0, 0, 0,  0,   0, 127,  1,  0,  2,   2, 90, 60, 30,  0,  0, 10,  0,  110, 0, 0,   64,  0,   0, 127, 25,   0, 30,   0, 20, 0,  0, 64 },
        { "RING METAL", "Experimental",   { "Metallic" },
                       0, 5, 5, 1, 3, 0, 0,  0,  30,  20,  2,  0,  2,   1, 80, 90, 40,  1, 20, 15,  0,  105, 2, 0,   110, 0,   0, 127, 50,  60, 80,  50, 60, 8,  0, 64 },
        { "S&H BLIPS",  "Experimental",   { "LFO" },
                       2, 0, 0, 1, 0, 0, 0,  0,  60,   0,  0,  0,  2,   1, 70, 80,  0,  0, 90, 10,  0,  105, 1, 0,   100, 0,   0, 127,  0, 127,  0, 127, 10, 0,  1, 64 },
    };

    std::vector<Preset> out;
    for (auto& s : specs) out.push_back (make (s));
    appendVariations (out, PresetLibrary::kFactorySlots);
    return out;
}

} // namespace aj
