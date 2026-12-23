// Original factory presets of ALPHA JUNO EDITOR (programmed for this project; they are
// not copies of Roland's factory tones). The factory bank has 500 slots; these fill the
// first ones. Roland factory banks owned by the user can be imported as .syx files.
#include "PresetLibrary.h"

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
        { "E.PIANO",    "Electric Piano", { "Tine" },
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
    return out;
}

} // namespace aj
