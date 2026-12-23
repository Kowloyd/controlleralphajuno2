#include "PatternManager.h"
#include <algorithm>
#include <fstream>

namespace ajarp
{
using aj::json::Value;

// ======================================================================================
// Serialization
Value patternToJson (const Pattern& p)
{
    auto v = Value::object();
    v["format"] = "AlphaJunoEditor.arpPattern";
    v["version"] = 1;
    v["name"] = p.name;
    v["category"] = p.category;
    v["favorite"] = p.favorite;
    v["length"] = p.length;
    v["mode"] = (int) p.mode;
    v["division"] = (int) p.division;
    v["octaves"] = p.octaves;
    v["swing"] = (double) p.swing;
    auto steps = Value::array();
    for (int i = 0; i < kMaxSteps; ++i)
    {
        const auto& s = p.steps[(size_t) i];
        auto o = Value::object();
        o["on"] = s.on; o["note"] = s.note; o["velocity"] = s.velocity; o["gate"] = (double) s.gate;
        o["probability"] = (double) s.probability; o["ratchet"] = s.ratchet; o["accent"] = s.accent;
        o["tie"] = s.tie; o["slide"] = s.slide; o["timing"] = (double) s.timing;
        steps.push (o);
    }
    v["steps"] = steps;
    return v;
}

Pattern patternFromJson (const Value& v)
{
    Pattern p;
    p.name = v.get ("name").asString ("Imported");
    p.category = v.get ("category").asString ("Experimental");
    p.favorite = v.get ("favorite").asBool();
    p.length = std::clamp (v.get ("length").asInt (16), 1, kMaxSteps);
    p.mode = (Mode) std::clamp (v.get ("mode").asInt (0), 0, (int) Mode::NumModes - 1);
    p.division = (Division) std::clamp (v.get ("division").asInt ((int) Division::D1_16), 0, (int) Division::NumDivisions - 1);
    p.octaves = std::clamp (v.get ("octaves").asInt (1), 1, 5);
    p.swing = (float) std::clamp (v.get ("swing").asNumber (0.5), 0.5, 0.75);
    const auto& steps = v.get ("steps");
    for (size_t i = 0; i < steps.size() && i < (size_t) kMaxSteps; ++i)
    {
        const auto& o = steps[i];
        auto& s = p.steps[i];
        s.on = o.get ("on").asBool (true);
        s.note = std::clamp (o.get ("note").asInt(), -48, 48);
        s.velocity = std::clamp (o.get ("velocity").asInt (100), 1, 127);
        s.gate = (float) std::clamp (o.get ("gate").asNumber (1.0), 0.05, 2.0);
        s.probability = (float) std::clamp (o.get ("probability").asNumber (1.0), 0.0, 1.0);
        s.ratchet = std::clamp (o.get ("ratchet").asInt (1), 1, 4);
        s.accent = o.get ("accent").asBool();
        s.tie = o.get ("tie").asBool();
        s.slide = o.get ("slide").asBool();
        s.timing = (float) std::clamp (o.get ("timing").asNumber(), -0.5, 0.5);
    }
    return p;
}

Value settingsToJson (const Settings& s)
{
    auto v = Value::object();
    v["enabled"] = s.enabled; v["mode"] = (int) s.mode; v["division"] = (int) s.division;
    v["octaves"] = s.octaves; v["octaveDirection"] = (int) s.octaveDirection; v["gate"] = (double) s.gate;
    v["swing"] = (double) s.swing; v["groove"] = (int) s.groove; v["humanizeMs"] = (double) s.humanizeMs;
    v["humanizeVelocity"] = (double) s.humanizeVelocity; v["timingOffsetMs"] = (double) s.timingOffsetMs;
    v["velocity"] = s.velocity; v["velocityFromInput"] = s.velocityFromInput; v["velocityVariation"] = s.velocityVariation;
    v["accentAmount"] = s.accentAmount; v["noteProbability"] = (double) s.noteProbability; v["transpose"] = s.transpose;
    v["keyRangeLow"] = s.keyRangeLow; v["keyRangeHigh"] = s.keyRangeHigh; v["priority"] = (int) s.priority;
    v["retrigger"] = s.retrigger; v["legato"] = s.legato; v["hold"] = s.hold; v["latch"] = s.latch;
    v["sustainPedalHolds"] = s.sustainPedalHolds; v["repeats"] = s.repeats; v["rootNote"] = s.rootNote;
    v["playWithoutInput"] = s.playWithoutInput; v["patternLength"] = s.patternLength; v["internalBpm"] = s.internalBpm;
    v["clock"] = (int) s.clock; v["outputChannel"] = s.outputChannel;
    return v;
}

Settings settingsFromJson (const Value& v)
{
    Settings s;
    auto i = [&] (const char* k, int d, int lo, int hi) { return std::clamp (v.get (k).asInt (d), lo, hi); };
    auto f = [&] (const char* k, double d, double lo, double hi) { return (float) std::clamp (v.get (k).asNumber (d), lo, hi); };
    s.enabled = v.get ("enabled").asBool (false);
    s.mode = (Mode) i ("mode", 0, 0, (int) Mode::NumModes - 1);
    s.division = (Division) i ("division", (int) Division::D1_16, 0, (int) Division::NumDivisions - 1);
    s.octaves = i ("octaves", 1, 1, 5);
    s.octaveDirection = (OctaveDirection) i ("octaveDirection", 0, 0, 2);
    s.gate = f ("gate", 0.5, 0.01, 2.0);
    s.swing = f ("swing", 0.5, 0.5, 0.75);
    s.groove = (Groove) i ("groove", 0, 0, (int) Groove::NumGrooves - 1);
    s.humanizeMs = f ("humanizeMs", 0, 0, 30);
    s.humanizeVelocity = f ("humanizeVelocity", 0, 0, 40);
    s.timingOffsetMs = f ("timingOffsetMs", 0, -50, 50);
    s.velocity = i ("velocity", 100, 1, 127);
    s.velocityFromInput = v.get ("velocityFromInput").asBool (true);
    s.velocityVariation = i ("velocityVariation", 0, 0, 64);
    s.accentAmount = i ("accentAmount", 20, 0, 64);
    s.noteProbability = f ("noteProbability", 1, 0, 1);
    s.transpose = i ("transpose", 0, -24, 24);
    s.keyRangeLow = i ("keyRangeLow", 0, 0, 127);
    s.keyRangeHigh = i ("keyRangeHigh", 127, 0, 127);
    s.priority = (NotePriority) i ("priority", 0, 0, 2);
    s.retrigger = v.get ("retrigger").asBool (true);
    s.legato = v.get ("legato").asBool (false);
    s.hold = v.get ("hold").asBool (false);
    s.latch = v.get ("latch").asBool (false);
    s.sustainPedalHolds = v.get ("sustainPedalHolds").asBool (true);
    s.repeats = i ("repeats", 1, 1, 8);
    s.rootNote = i ("rootNote", 60, 0, 127);
    s.playWithoutInput = v.get ("playWithoutInput").asBool (false);
    s.patternLength = i ("patternLength", 16, 1, kMaxSteps);
    s.internalBpm = std::clamp (v.get ("internalBpm").asNumber (120.0), 20.0, 300.0);
    s.clock = (ClockSource) i ("clock", 1, 0, 2);
    s.outputChannel = i ("outputChannel", 0, 0, 15);
    return s;
}

// ======================================================================================
// Factory patterns
namespace
{
    Pattern base (const std::string& name, const std::string& cat, Mode m, Division d, int len, int oct = 1)
    {
        Pattern p;
        p.name = name; p.category = cat; p.factory = true;
        p.mode = m; p.division = d; p.length = len; p.octaves = oct;
        for (auto& s : p.steps) s = Step {};
        return p;
    }

    void notes (Pattern& p, std::initializer_list<int> n)
    {
        int i = 0;
        for (int x : n) { if (i >= kMaxSteps) break; p.steps[(size_t) i].note = x; ++i; }
    }

    void rhythm (Pattern& p, const char* mask) // 'x' on, 'X' accent, '.' rest, '-' tie, 'r' ratchet 2, 'R' ratchet 3
    {
        for (int i = 0; mask[i] && i < kMaxSteps; ++i)
        {
            auto& s = p.steps[(size_t) i];
            const char c = mask[i];
            s.on = c != '.';
            s.accent = c == 'X';
            s.tie = c == '-';
            s.ratchet = c == 'r' ? 2 : c == 'R' ? 3 : 1;
        }
    }
}

std::vector<Pattern> makeFactoryPatterns()
{
    std::vector<Pattern> out;

    // ---- Classic Juno: held-chord arpeggios ------------------------------------------
    struct CJ { const char* n; Mode m; Division d; int oct; const char* r; float gate; };
    const CJ cj[] = {
        { "Juno Up 16",       Mode::Up,              Division::D1_16, 1, "xxxxxxxxxxxxxxxx", 0.6f },
        { "Juno Up 2 Oct",    Mode::Up,              Division::D1_16, 2, "Xxxxxxxxxxxxxxxx", 0.5f },
        { "Up Down 8ths",     Mode::UpDown,          Division::D1_8,  2, "Xxxxxxxx",         0.7f },
        { "Down Sparkle",     Mode::Down,            Division::D1_16, 3, "xxxxxxxxxxxxxxxx", 0.35f },
        { "Incl Bounce",      Mode::UpDownInclusive, Division::D1_16, 1, "XxxxXxxxXxxxXxxx", 0.5f },
        { "Played Order",     Mode::PlayedOrder,     Division::D1_16, 1, "xxxxxxxxxxxxxxxx", 0.55f },
        { "Triplet Climb",    Mode::Up,              Division::D1_8T, 2, "Xxxxxx",           0.6f },
        { "Down Up Glass",    Mode::DownUp,          Division::D1_16, 2, "xxxxxxxxxxxxxxxx", 0.3f },
        { "As Played Oct",    Mode::AsPlayed,        Division::D1_16, 2, "Xxxxxxxxxxxxxxxx", 0.5f },
        { "Dotted Eighths",   Mode::Up,              Division::D1_8Dot,1, "xxxxxxxxxxxxxxxx", 0.7f },
    };
    for (auto& c : cj)
    {
        auto p = base (c.n, "Classic Juno", c.m, c.d, (int) std::char_traits<char>::length (c.r), c.oct);
        rhythm (p, c.r);
        for (auto& s : p.steps) s.gate = c.gate * 2.0f;
        out.push_back (p);
    }

    // ---- Analog Bass: custom note lines --------------------------------------------
    struct AB { const char* n; const char* r; std::initializer_list<int> nt; };
    const AB ab[] = {
        { "Octave Pump",    "xXxXxXxXxXxXxXxX", { 0, 12, 0, 12, 0, 12, 0, 12, 0, 12, 0, 12, 0, 12, 0, 12 } },
        { "Root Fifth",     "X.xxX.xxX.xxX.xx", { 0, 0, 7, 0, 0, 0, 7, 12, 0, 0, 7, 0, 0, 0, 10, 12 } },
        { "Minor Walk",     "XxxxXxxxXxxxXxxx", { 0, 3, 5, 7, 0, 3, 5, 10, 0, 3, 5, 7, 12, 10, 7, 5 } },
        { "Offbeat Sub",    ".x.x.x.x.x.x.x.x", { 0, 0, 0, 12, 0, 0, 0, 7, 0, 0, 0, 12, 0, 0, 0, 10 } },
        { "Gallop",         "Xx.Xx.Xx.Xx.Xx.x", { 0, 0, 0, 0, 12, 0, 0, 7, 0, 0, 3, 0, 0, 5, 0, 7 } },
        { "Acid Slide",     "XxxXxxXxXxxXxxXx", { 0, 12, 0, 3, 15, 0, 7, 0, 0, 12, 10, 0, 7, 5, 3, 0 } },
        { "Funk Stab Bass", "X..x.xX..x.x..x.", { 0, 0, 0, 10, 0, 12, 0, 0, 0, 7, 0, 5, 0, 0, 3, 0 } },
        { "Driving Eights", "XxXxXxXx",         { 0, 0, 0, 0, 5, 5, 7, 7 } },
        { "Tied Growl",     "X-x.X-x.X-x.X-xx", { 0, 0, 12, 0, 0, 0, 10, 0, 0, 0, 7, 0, 0, 0, 5, 7 } },
        { "Syncopated Low", "X..X..X...X..X..", { 0, 0, 0, 7, 0, 0, 12, 0, 0, 0, 10, 0, 0, 5, 0, 0 } },
    };
    for (auto& c : ab)
    {
        auto p = base (c.n, "Analog Bass", Mode::CustomPattern, Division::D1_16, (int) std::char_traits<char>::length (c.r));
        rhythm (p, c.r); notes (p, c.nt);
        for (auto& s : p.steps) s.gate = 0.8f;
        out.push_back (p);
    }

    // ---- Berlin School: continuous minor sequences ---------------------------------
    const std::initializer_list<int> berlin[] = {
        { 0, 12, 7, 3, 0, 12, 7, 10, 0, 12, 7, 3, 15, 12, 10, 7 },
        { 0, 7, 12, 15, 12, 7, 0, 7, 0, 7, 12, 19, 15, 12, 7, 3 },
        { 0, 3, 7, 12, 0, 3, 7, 14, 0, 3, 7, 12, 15, 14, 12, 7 },
        { 0, 0, 12, 0, 7, 0, 10, 0, 0, 0, 12, 0, 15, 0, 14, 12 },
        { 0, 12, 3, 15, 7, 19, 3, 15, 0, 12, 5, 17, 7, 19, 10, 22 },
        { 0, 5, 7, 12, 7, 5, 0, -2, 0, 5, 7, 12, 14, 12, 7, 5 },
        { 0, 7, 3, 10, 0, 7, 3, 12, 0, 7, 3, 10, 0, 7, 5, 8 },
        { 12, 0, 10, 0, 7, 0, 3, 0, 12, 0, 15, 0, 14, 0, 10, 0 },
        { 0, 3, 0, 7, 0, 10, 0, 12, 0, 15, 0, 12, 0, 10, 0, 7 },
        { 0, 12, 24, 12, 7, 19, 15, 3, 0, 12, 24, 12, 10, 22, 19, 7 },
    };
    for (int i = 0; i < 10; ++i)
    {
        auto p = base ("Berlin Seq " + std::to_string (i + 1), "Berlin School", Mode::CustomPattern, Division::D1_16, 16);
        notes (p, berlin[i]);
        for (int k = 0; k < 16; ++k) { p.steps[(size_t) k].accent = k % 4 == 0; p.steps[(size_t) k].gate = 0.7f + 0.05f * (i % 4); }
        out.push_back (p);
    }

    // ---- Ambient: slow, long gates, probabilities ------------------------------------
    for (int i = 0; i < 10; ++i)
    {
        static const Mode m[] = { Mode::Up, Mode::UpDown, Mode::Random, Mode::PlayedOrder, Mode::DownUp };
        static const Division d[] = { Division::D1_4, Division::D1_8, Division::D1_2, Division::D1_4Dot, Division::D1_8 };
        auto p = base ("Ambient Drift " + std::to_string (i + 1), "Ambient", m[i % 5], d[i % 5], 8 + (i % 3) * 4, 2 + i % 2);
        for (int k = 0; k < kMaxSteps; ++k)
        {
            auto& s = p.steps[(size_t) k];
            s.gate = 1.5f + 0.05f * (k % 5);
            s.probability = (k + i) % 3 == 0 ? 0.6f : 0.9f;
            s.velocity = 70 + (k * 7 + i * 5) % 30;
        }
        out.push_back (p);
    }

    // ---- Cinematic: ostinati with 3-3-2 accents ---------------------------------------
    const char* cine[] = { "XxxXxxXxXxxXxxXx", "XxXxxXxXxxXxXxxx", "Xxxxxxxxxxxxxxxx", "XxxXxxXx",
                           "XxXxXxXxXxXxXxXr", "X.xX.xX.X.xX.xXx", "XxxxXxxxXxxxXxRx", "XxXXxXXxXxXXxXXx",
                           "Xxxxxx",           "XxxXxxXxxXxxXxXx" };
    const std::initializer_list<int> cineN[] = {
        { 0, 0, 7, 0, 0, 7, 0, 12, 0, 0, 7, 0, 0, 7, 0, 10 }, { 0, 3, 0, 3, 5, 0, 3, 0, 3, 5, 0, 3, 0, 3, 7, 5 },
        { 0, 7, 12, 7, 0, 7, 12, 7, -2, 5, 10, 5, -4, 3, 8, 3 }, { 0, 0, 0, 3, 0, 0, 0, 5 },
        { 0, 12, 0, 12, 0, 12, 0, 12, -2, 10, -2, 10, -4, 8, -4, 8 }, { 0, 0, 7, 3, 0, 7, 3, 0, 0, 0, 7, 3, 0, 7, 3, 12 },
        { 0, 3, 7, 3, 0, 3, 7, 3, 0, 3, 7, 3, 0, 3, 8, 3 }, { 0, 0, 12, 12, 0, 12, 12, 0, 0, 0, 12, 12, 0, 12, 15, 0 },
        { 0, 3, 7, 12, 7, 3 }, { 0, 0, 0, 7, 7, 7, 3, 3, 3, 5, 5, 5, 0, 0, 12, 0 } };
    for (int i = 0; i < 10; ++i)
    {
        const Division d = i == 8 ? Division::D1_8T : i == 3 ? Division::D1_8 : Division::D1_16;
        auto p = base ("Cinematic " + std::to_string (i + 1), "Cinematic", Mode::CustomPattern, d, (int) std::char_traits<char>::length (cine[i]));
        rhythm (p, cine[i]); notes (p, cineN[i]);
        for (auto& s : p.steps) s.gate = 0.9f;
        out.push_back (p);
    }

    // ---- Minimal: sparse steps --------------------------------------------------------
    const char* minimal[] = { "X...x...X...x...", "X..x..x.X..x..x.", "X.......x.......", "X..x....X.x.....",
                              "x.x.....x.x.....", "X...........x...", "X..x..x..x..x...", "X.x...x.X.x...x.",
                              "X...X...X...X.x.", "x..............x" };
    for (int i = 0; i < 10; ++i)
    {
        auto p = base ("Minimal " + std::to_string (i + 1), "Minimal", i % 2 ? Mode::CustomPattern : Mode::Up, Division::D1_16, 16);
        rhythm (p, minimal[i]);
        if (i % 2) notes (p, { 0, 0, 0, 7, 0, 0, 12, 0, 0, 0, 7, 0, 0, 0, 0, 3 });
        for (auto& s : p.steps) s.gate = 0.4f;
        out.push_back (p);
    }

    // ---- Rhythmic: chord stabs ---------------------------------------------------------
    const char* rhy[] = { "X..x..x...x.x...", "X.x.x..xX.x.x..x", "..x...x...x...x.", "X..X..X.X..X..X.",
                          "XxX.xX.xX.xXx.X.", "X...x.x.X...x.x.", "x.xx.x.xx.xx.x.x", "X.....x.X.....x.",
                          "XrX.XrX.XrX.XrX.", "X..x.x..X..x.x.x" };
    for (int i = 0; i < 10; ++i)
    {
        auto p = base ("Chord Rhythm " + std::to_string (i + 1), "Rhythmic", Mode::Chord, Division::D1_16, 16);
        rhythm (p, rhy[i]);
        for (auto& s : p.steps) s.gate = 0.5f;
        out.push_back (p);
    }

    // ---- Experimental: ratchets, timing, wide intervals ------------------------------
    for (int i = 0; i < 10; ++i)
    {
        auto p = base ("Experiment " + std::to_string (i + 1), "Experimental", Mode::CustomPattern, Division::D1_16, 16);
        for (int k = 0; k < 16; ++k)
        {
            auto& s = p.steps[(size_t) k];
            s.note = ((k * (5 + i)) % 25) - 12;
            s.ratchet = (k + i) % 5 == 0 ? 3 : (k + i) % 4 == 0 ? 2 : 1;
            s.timing = (float) (((k * 3 + i) % 7) - 3) * 0.05f;
            s.on = (k * (i + 3)) % 7 != 0;
            s.gate = 0.3f + 0.1f * ((k + i) % 8);
            s.accent = (k + 2 * i) % 6 == 0;
        }
        out.push_back (p);
    }

    // ---- Random: deterministic randomised patterns --------------------------------------
    for (int i = 0; i < 10; ++i)
    {
        auto p = base ("Random Seed " + std::to_string (i + 1), "Random", i < 5 ? Mode::CustomPattern : Mode::Random, Division::D1_16, 16, i < 5 ? 1 : 2);
        p.randomize (0x5EED0000ull + (uint64_t) i * 7919ull, 0.6f + 0.04f * i, 24);
        p.factory = true; p.name = "Random Seed " + std::to_string (i + 1); p.category = "Random";
        out.push_back (p);
    }

    // ---- Polyrhythmic: odd lengths ------------------------------------------------------
    const int polyLen[] = { 5, 7, 9, 11, 13, 3, 6, 10, 12, 15 };
    for (int i = 0; i < 10; ++i)
    {
        auto p = base ("Poly " + std::to_string (polyLen[i]), "Polyrhythmic", Mode::CustomPattern, i == 6 ? Division::D1_8T : Division::D1_16, polyLen[i]);
        for (int k = 0; k < polyLen[i]; ++k)
        {
            auto& s = p.steps[(size_t) k];
            static const int sc[] = { 0, 3, 7, 10, 12, 15, 19 };
            s.note = sc[(k * 2 + i) % 7];
            s.accent = k == 0;
            s.gate = 0.7f;
        }
        out.push_back (p);
    }

    return out;
}

// ======================================================================================
PatternManager::PatternManager()
{
    all = makeFactoryPatterns();
    work = all.front();
}

void PatternManager::select (int i)
{
    currentIndex = std::clamp (i, 0, size() - 1);
    work = all[(size_t) currentIndex];
    undoStack.clear();
    redoStack.clear();
}

void PatternManager::beginEdit (const std::string&)
{
    undoStack.push_back (work);
    if (undoStack.size() > 100) undoStack.pop_front();
    redoStack.clear();
}

bool PatternManager::undo()
{
    if (undoStack.empty()) return false;
    redoStack.push_back (work);
    work = undoStack.back();
    undoStack.pop_back();
    return true;
}

bool PatternManager::redo()
{
    if (redoStack.empty()) return false;
    undoStack.push_back (work);
    work = redoStack.back();
    redoStack.pop_back();
    return true;
}

int PatternManager::saveWorkingAsNew (const std::string& name, const std::string& category)
{
    Pattern p = work;
    p.name = name;
    p.category = category;
    p.factory = false;
    all.push_back (p);
    currentIndex = size() - 1;
    return currentIndex;
}

bool PatternManager::overwriteCurrent()
{
    if (all[(size_t) currentIndex].factory) return false;
    work.factory = false;
    all[(size_t) currentIndex] = work;
    return true;
}

int PatternManager::duplicate (int i)
{
    if (i < 0 || i >= size()) return -1;
    Pattern p = all[(size_t) i];
    p.name += " copy";
    p.factory = false;
    p.favorite = false;
    all.push_back (p);
    return size() - 1;
}

bool PatternManager::remove (int i)
{
    if (i < 0 || i >= size() || all[(size_t) i].factory) return false;
    all.erase (all.begin() + i);
    if (currentIndex >= size()) currentIndex = size() - 1;
    chain.erase (std::remove (chain.begin(), chain.end(), i), chain.end());
    for (auto& c : chain) if (c > i) --c;
    return true;
}

std::vector<int> PatternManager::filter (const std::string& category, bool favoritesOnly) const
{
    std::vector<int> r;
    for (int i = 0; i < size(); ++i)
    {
        const auto& p = all[(size_t) i];
        if (favoritesOnly && ! p.favorite) continue;
        if (! category.empty() && p.category != category) continue;
        r.push_back (i);
    }
    return r;
}

int PatternManager::addImported (const Pattern& p)
{
    Pattern c = p;
    c.factory = false;
    all.push_back (c);
    return size() - 1;
}

static bool writeFile (const std::filesystem::path& f, const std::string& s)
{
    std::error_code ec;
    if (f.has_parent_path()) std::filesystem::create_directories (f.parent_path(), ec);
    std::ofstream os (f, std::ios::binary | std::ios::trunc);
    os << s;
    return (bool) os;
}

static std::optional<std::string> readFile (const std::filesystem::path& f)
{
    std::ifstream is (f, std::ios::binary);
    if (! is) return std::nullopt;
    return std::string ((std::istreambuf_iterator<char> (is)), std::istreambuf_iterator<char>());
}

bool PatternManager::saveUserPatterns (const std::filesystem::path& file) const
{
    auto root = Value::object();
    root["format"] = "AlphaJunoEditor.arpUserPatterns";
    root["version"] = 1;
    auto arr = Value::array();
    for (auto& p : all)
        if (! p.factory) arr.push (patternToJson (p));
    root["patterns"] = arr;
    // favourites of factory patterns
    auto favs = Value::array();
    for (auto& p : all)
        if (p.factory && p.favorite) favs.push (p.name);
    root["factoryFavorites"] = favs;
    return writeFile (file, root.dump());
}

bool PatternManager::loadUserPatterns (const std::filesystem::path& file)
{
    auto text = readFile (file);
    if (! text) return false;
    auto root = Value::parse (*text);
    if (root.get ("format").asString() != "AlphaJunoEditor.arpUserPatterns") return false;
    all.erase (std::remove_if (all.begin(), all.end(), [] (const Pattern& p) { return ! p.factory; }), all.end());
    const auto& arr = root.get ("patterns");
    for (size_t i = 0; i < arr.size(); ++i) all.push_back (patternFromJson (arr[i]));
    const auto& favs = root.get ("factoryFavorites");
    for (size_t i = 0; i < favs.size(); ++i)
        for (auto& p : all)
            if (p.factory && p.name == favs[i].asString()) p.favorite = true;
    currentIndex = std::clamp (currentIndex, 0, size() - 1);
    return true;
}

bool PatternManager::exportPattern (const Pattern& p, const std::filesystem::path& file)
{
    return writeFile (file, patternToJson (p).dump());
}

std::optional<Pattern> PatternManager::importPattern (const std::filesystem::path& file)
{
    auto text = readFile (file);
    if (! text) return std::nullopt;
    auto v = Value::parse (*text);
    if (v.get ("format").asString() != "AlphaJunoEditor.arpPattern") return std::nullopt;
    return patternFromJson (v);
}

} // namespace ajarp
