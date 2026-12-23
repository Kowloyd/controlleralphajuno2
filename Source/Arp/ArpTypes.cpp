#include "ArpTypes.h"
#include <algorithm>
#include <random>

namespace ajarp
{

const char* modeName (Mode m)
{
    static const char* n[] = { "Up", "Down", "Up & Down", "Down & Up", "Up & Down Incl.", "Down & Up Incl.",
                               "Played Order", "Random", "As Played", "Chord", "Note Repeat", "Custom Pattern" };
    return (int) m < (int) Mode::NumModes ? n[(int) m] : "";
}

const char* octaveDirectionName (OctaveDirection d)
{
    static const char* n[] = { "Up", "Down", "Up & Down" };
    return (int) d < (int) OctaveDirection::NumDirections ? n[(int) d] : "";
}

double divisionInQuarters (Division d)
{
    switch (d)
    {
        case Division::D1_1:    return 4.0;
        case Division::D1_2:    return 2.0;
        case Division::D1_4:    return 1.0;
        case Division::D1_8:    return 0.5;
        case Division::D1_16:   return 0.25;
        case Division::D1_32:   return 0.125;
        case Division::D1_64:   return 0.0625;
        case Division::D1_2Dot: return 3.0;
        case Division::D1_4Dot: return 1.5;
        case Division::D1_8Dot: return 0.75;
        case Division::D1_16Dot:return 0.375;
        case Division::D1_2T:   return 4.0 / 3.0;
        case Division::D1_4T:   return 2.0 / 3.0;
        case Division::D1_8T:   return 1.0 / 3.0;
        case Division::D1_16T:  return 1.0 / 6.0;
        case Division::D1_32T:  return 1.0 / 12.0;
        case Division::NumDivisions: break;
    }
    return 0.25;
}

const char* divisionName (Division d)
{
    static const char* n[] = { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64",
                               "1/2.", "1/4.", "1/8.", "1/16.", "1/2T", "1/4T", "1/8T", "1/16T", "1/32T" };
    return (int) d < (int) Division::NumDivisions ? n[(int) d] : "";
}

const char* grooveName (Groove g)
{
    static const char* n[] = { "None", "Shuffle", "Push", "Lazy", "Broken" };
    return (int) g < (int) Groove::NumGrooves ? n[(int) g] : "";
}

double grooveOffset (Groove g, int step)
{
    static const double shuffle[16] = { 0, .08, 0, .12, 0, .08, 0, .12, 0, .08, 0, .12, 0, .08, 0, .12 };
    static const double push[16]    = { 0, -.05, -.03, -.06, 0, -.05, -.03, -.06, 0, -.05, -.03, -.06, 0, -.05, -.03, -.06 };
    static const double lazy[16]    = { 0, .06, .04, .09, .02, .06, .04, .09, 0, .06, .04, .09, .02, .06, .04, .09 };
    static const double broken[16]  = { 0, .1, -.04, .06, 0, -.06, .1, 0, .03, .1, -.04, .06, 0, .12, -.05, .04 };
    const int i = ((step % 16) + 16) % 16;
    switch (g)
    {
        case Groove::Shuffle: return shuffle[i];
        case Groove::Push:    return push[i];
        case Groove::Lazy:    return lazy[i];
        case Groove::Broken:  return broken[i];
        default:              return 0.0;
    }
}

bool Step::operator== (const Step& o) const
{
    return on == o.on && note == o.note && velocity == o.velocity && gate == o.gate && probability == o.probability
        && ratchet == o.ratchet && accent == o.accent && tie == o.tie && slide == o.slide && timing == o.timing;
}

void Pattern::clear()
{
    for (auto& s : steps) s = Step {};
}

void Pattern::reverse()
{
    std::reverse (steps.begin(), steps.begin() + std::clamp (length, 1, kMaxSteps));
}

void Pattern::rotate (int amount)
{
    const int n = std::clamp (length, 1, kMaxSteps);
    amount = ((amount % n) + n) % n;
    std::rotate (steps.begin(), steps.begin() + (n - amount), steps.begin() + n);
}

void Pattern::shiftNotes (int semitones)
{
    for (auto& s : steps) s.note = std::clamp (s.note + semitones, -48, 48);
}

void Pattern::randomize (uint64_t seed, float density, int noteRange)
{
    std::mt19937_64 rng (seed);
    std::uniform_real_distribution<float> u (0.f, 1.f);
    static const int scale[] = { 0, 2, 3, 5, 7, 8, 10 }; // natural minor degrees
    for (int i = 0; i < kMaxSteps; ++i)
    {
        auto& s = steps[(size_t) i];
        s = Step {};
        s.on = u (rng) < density || i == 0;
        const int deg = (int) (u (rng) * 7);
        const int oct = noteRange > 12 && u (rng) < 0.3f ? 12 : 0;
        s.note = scale[deg % 7] + oct;
        s.velocity = 70 + (int) (u (rng) * 50);
        s.gate = 0.4f + u (rng) * 1.0f;
        s.accent = u (rng) < 0.15f;
        s.ratchet = u (rng) < 0.08f ? 2 : 1;
        s.probability = u (rng) < 0.15f ? 0.6f : 1.0f;
    }
}

MidiOut MidiOut::noteOn (int offset, int channel, int note, int velocity)
{
    MidiOut m; m.sampleOffset = offset; m.size = 3;
    m.data[0] = (uint8_t) (0x90 | (channel & 15));
    m.data[1] = (uint8_t) std::clamp (note, 0, 127);
    m.data[2] = (uint8_t) std::clamp (velocity, 1, 127);
    return m;
}

MidiOut MidiOut::noteOff (int offset, int channel, int note)
{
    MidiOut m; m.sampleOffset = offset; m.size = 3;
    m.data[0] = (uint8_t) (0x80 | (channel & 15));
    m.data[1] = (uint8_t) std::clamp (note, 0, 127);
    m.data[2] = 0;
    return m;
}

MidiOut MidiOut::cc (int offset, int channel, int controller, int value)
{
    MidiOut m; m.sampleOffset = offset; m.size = 3;
    m.data[0] = (uint8_t) (0xB0 | (channel & 15));
    m.data[1] = (uint8_t) (controller & 127);
    m.data[2] = (uint8_t) (value & 127);
    return m;
}

const std::vector<std::string>& patternCategories()
{
    static const std::vector<std::string> c { "Classic Juno", "Analog Bass", "Berlin School", "Ambient", "Cinematic",
                                              "Minimal", "Rhythmic", "Experimental", "Random", "Polyrhythmic" };
    return c;
}

} // namespace ajarp
