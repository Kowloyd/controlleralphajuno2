// AlphaJunoArpeggiator — data types shared by the engines.
// Independent of JUCE and of the Alpha Juno: reusable for other instruments.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ajarp
{

enum class Mode : uint8_t
{
    Up, Down, UpDown, DownUp, UpDownInclusive, DownUpInclusive,
    PlayedOrder, Random, AsPlayed, Chord, NoteRepeat, CustomPattern,
    NumModes
};
const char* modeName (Mode m);

enum class OctaveDirection : uint8_t { Up, Down, UpDown, NumDirections };
const char* octaveDirectionName (OctaveDirection d);

enum class NotePriority : uint8_t { Last, Lowest, Highest, NumPriorities };

/** Clock divisions, expressed as the step length in quarter notes. */
enum class Division : uint8_t
{
    D1_1, D1_2, D1_4, D1_8, D1_16, D1_32, D1_64,
    D1_2Dot, D1_4Dot, D1_8Dot, D1_16Dot,
    D1_2T, D1_4T, D1_8T, D1_16T, D1_32T,
    NumDivisions
};
double divisionInQuarters (Division d);
const char* divisionName (Division d);

enum class ClockSource : uint8_t { Internal, Host, MidiClock };

enum class Groove : uint8_t { None, Shuffle, Push, Lazy, Broken, NumGrooves };
const char* grooveName (Groove g);
/** Per-step timing offset of a groove template, in fractions of a step (16-step cycle). */
double grooveOffset (Groove g, int step);

constexpr int kMaxSteps = 32;

struct Step
{
    bool  on = true;
    int   note = 0;          // semitone offset (CustomPattern mode) relative to the root note
    int   velocity = 100;    // 1..127
    float gate = 1.0f;       // relative gate, multiplied with Settings::gate (0.05..2.0)
    float probability = 1.0f;// 0..1
    int   ratchet = 1;       // 1..4 repeats within the step
    bool  accent = false;
    bool  tie = false;       // continue the previous note (no retrigger)
    bool  slide = false;     // legato into the next step
    float timing = 0.0f;     // offset in fractions of a step, -0.5..0.5

    bool operator== (const Step& o) const;
};

struct Settings
{
    bool enabled = false;
    Mode mode = Mode::Up;
    Division division = Division::D1_16;
    int octaves = 1;                      // 1..5
    OctaveDirection octaveDirection = OctaveDirection::Up;
    float gate = 0.5f;                    // 0.01..2.0, multiplied with the step gate
    float swing = 0.5f;                   // 0.50..0.75
    Groove groove = Groove::None;
    float humanizeMs = 0.0f;              // 0..30 ms random timing
    float humanizeVelocity = 0.0f;        // 0..40 velocity units
    float timingOffsetMs = 0.0f;          // -50..+50 ms global offset
    int velocity = 100;                   // fixed velocity (when !velocityFromInput)
    bool velocityFromInput = true;
    int velocityVariation = 0;            // 0..64 random +/-
    int accentAmount = 20;
    float noteProbability = 1.0f;         // global, multiplied with step probability
    int transpose = 0;                    // -24..24
    int keyRangeLow = 0, keyRangeHigh = 127;
    NotePriority priority = NotePriority::Last;
    bool retrigger = true;                // restart on new chord
    bool legato = false;
    bool hold = false;                    // keep notes after release
    bool latch = false;                   // new chord replaces latched one
    bool sustainPedalHolds = true;        // CC64 from the input behaves as Hold
    int repeats = 1;                      // 1..8 note repetition count
    int rootNote = 60;                    // CustomPattern root when no note held
    bool playWithoutInput = false;        // CustomPattern runs without held notes
    int patternLength = 16;               // 1..32
    double internalBpm = 120.0;
    ClockSource clock = ClockSource::Host;
    int outputChannel = 0;                // 0..15
};

struct Pattern
{
    std::string name = "Init";
    std::string category = "Classic Juno";
    bool favorite = false;
    bool factory = false;
    int length = 16;
    std::array<Step, kMaxSteps> steps {};
    // pattern-level preferences, applied when the pattern is loaded
    Mode mode = Mode::Up;
    Division division = Division::D1_16;
    int octaves = 1;
    float swing = 0.5f;

    // editing operations
    void clear();
    void reverse();
    void rotate (int amount);                  // positive = right
    void shiftNotes (int semitones);
    void randomize (uint64_t seed, float density = 0.75f, int noteRange = 12);
};

/** Small, allocation-free MIDI event used by the engines. */
struct MidiOut
{
    int sampleOffset = 0;   // within the current block
    uint8_t data[3] {};
    uint8_t size = 0;

    static MidiOut noteOn (int offset, int channel, int note, int velocity);
    static MidiOut noteOff (int offset, int channel, int note);
    static MidiOut cc (int offset, int channel, int controller, int value);
};

const std::vector<std::string>& patternCategories();

} // namespace ajarp
