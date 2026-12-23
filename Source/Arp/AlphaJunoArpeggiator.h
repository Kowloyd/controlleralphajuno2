// AlphaJunoArpeggiator — deterministic, sample-accurate MIDI arpeggiator and step
// sequencer. No JUCE dependency, no allocation on the audio thread after prepare().
//
// Components (see ARCHITECTURE.md):
//   NoteTracker      — held / latched / sustained input notes
//   ArpEngine        — note selection for the 12 playback modes
//   ClockEngine      — host / internal / MIDI-clock position -> step boundaries
//   EventScheduler   — absolute-sample note on/off queue, stuck-note protection
//   AlphaJunoArpeggiator — facade used by the plugin's processBlock
#pragma once

#include "ArpTypes.h"
#include <atomic>
#include <climits>
#include <cstdint>
#include <vector>
#include <cstdint>
#include <mutex>
#include <random>

namespace ajarp
{

// --------------------------------------------------------------------------------------
/** Fixed-capacity output buffer, never allocates. */
struct MidiOutBuffer
{
    static constexpr int kCapacity = 2048;
    MidiOut events[kCapacity];
    int count = 0;
    void clear() { count = 0; }
    bool push (const MidiOut& m) { if (count >= kCapacity) return false; events[count++] = m; return true; }
};

// --------------------------------------------------------------------------------------
class NoteTracker
{
public:
    struct Held { int note; int velocity; uint32_t order; };

    void reset();
    /** Returns true if this note starts a new chord (nothing was held before). */
    bool noteOn (int note, int velocity, bool latch);
    void noteOff (int note, bool keepHeld);
    void releaseUnpressed();               // when Hold / sustain is switched off
    void clear();

    int count() const                      { return numHeld; }
    int physicalCount() const              { return numDown; }
    const Held* held() const               { return heldNotes; }
    /** Notes sorted by pitch (out must hold 128). */
    int sortedByPitch (Held* out) const;
    /** Notes sorted by played order. */
    int sortedByOrder (Held* out) const;
    const Held* byPriority (NotePriority p) const;

private:
    Held heldNotes[128] {};
    int numHeld = 0;
    bool down[128] {};
    int numDown = 0;
    uint32_t orderCounter = 0;
};

// --------------------------------------------------------------------------------------
class ArpEngine
{
public:
    /** Build the note sequence for the current mode; returns length (max 640). */
    int buildSequence (const NoteTracker& t, const Settings& s, int* outNotes, int* outVel, std::mt19937& rng) const;
    static constexpr int kMaxSequence = 128 * 5 * 2;
};

// --------------------------------------------------------------------------------------
class EventScheduler
{
public:
    static constexpr int kCapacity = 1024;

    void clear()                             { count = 0; }
    /** Queue an event at absolute sample time. Offs before ons at equal time. */
    bool add (int64_t time, const MidiOut& m);
    /** Move pending note-offs of `note` that fall after `time` to `time`. */
    void truncateNoteOff (int note, int64_t time);
    /** Delay every pending note-off that would happen before `newTime` to `newTime` (tie). */
    void extendAllNoteOffs (int64_t newTime);
    /** Bring every pending note-off forward to `time` (transport stop / jump). */
    void pullAllNoteOffs (int64_t time);
    /** Emit events in [start, start+n) into out (sampleOffset relative to start). */
    void emit (int64_t start, int n, MidiOutBuffer& out);
    int pending() const                      { return count; }
    /** Remove all queued note-ons (keeps offs). */
    void dropNoteOns();

private:
    struct Ev { int64_t time; MidiOut m; };
    Ev events[kCapacity];
    int count = 0;
};

// --------------------------------------------------------------------------------------
class MidiClockTracker
{
public:
    void onStart (double timeSec)            { running = true; ticks = 0; lastTick = timeSec; startTime = timeSec; }
    void onContinue (double timeSec)         { running = true; lastTick = timeSec; }
    void onStop()                            { running = false; }
    void onTick (double timeSec);
    void onSongPosition (int sixteenths)     { ticks = (int64_t) sixteenths * 6; }

    bool isRunning() const                   { return running; }
    double bpm() const                       { return smoothedBpm; }
    /** Position in quarter notes, interpolated between ticks. */
    double ppqAt (double timeSec) const;

private:
    bool running = false;
    int64_t ticks = 0;
    double lastTick = 0, startTime = 0;
    double smoothedBpm = 120.0;
};

class TapTempo
{
public:
    /** Returns the new BPM, or 0 if not enough taps yet. */
    double tap (double timeSec);
private:
    double taps[8] {};
    int n = 0;
};

// --------------------------------------------------------------------------------------
struct TransportInfo
{
    bool playing = false;       // host transport or MIDI clock running
    bool hasPosition = false;   // ppq valid
    double ppq = 0.0;           // position at block start, in quarter notes
    double bpm = 120.0;
};

struct RecordedNote { int step; int note; int velocity; };

class AlphaJunoArpeggiator
{
public:
    enum class RecordMode { Off, RealTime, Step };

    AlphaJunoArpeggiator();

    void prepare (double sampleRate, int maxBlockSize);

    // message thread ------------------------------------------------------------------
    void setSettings (const Settings& s);
    void setPattern (const Pattern& p);
    /** Pattern chain: patterns played in order, each for its length. Empty = single pattern. */
    void setChain (const std::vector<Pattern>& chain);
    void setRecordMode (RecordMode m, bool overdub);
    void requestAllNotesOff()                         { allOffRequest.store (true); }
    /** Pull notes recorded on the audio thread (message thread applies them to the pattern). */
    int  popRecorded (RecordedNote* out, int max);

    int  currentStep() const                          { return playStep.load(); }
    int  lastNotePlayed() const                       { return lastNote.load(); }
    int  lastInputNote() const                        { return lastIn.load(); }
    uint32_t noteActivityCounter() const              { return activity.load(); }
    double currentBpm() const                         { return bpmNow.load(); }
    bool isRunning() const                            { return runningFlag.load(); }

    // audio thread --------------------------------------------------------------------
    /** Replace the settings from the audio thread (used for host automation). */
    void applySettingsNow (const Settings& s);
    const Settings& activeSettings() const            { return settings; }
    /** in/numIn: input MIDI for this block (sampleOffset set). out: generated and
        passed-through events, sorted by sampleOffset. */
    void process (const MidiOut* in, int numIn, int numSamples, const TransportInfo& transport, MidiOutBuffer& out);

    /** Immediately end every sounding note (bypass, transport stop, port change). */
    void flushAll (MidiOutBuffer& out, int sampleOffset);

private:
    void syncFromMessageThread();
    void handleInput (const MidiOut& m, MidiOutBuffer& out, double blockStartPpq, double samplesPerPpq);
    void triggerStep (int64_t stepIndex, double stepLenPpq, double blockStartPpq, double samplesPerPpq);
    void runSteps (double startPpq, double endPpq, double samplesPerPpq);
    void markSounding (int note, bool on);

    // configuration (audio-thread copies)
    Settings settings;
    Pattern pattern;
    Pattern chain[8];
    int chainLength = 0;

    // shared with message thread
    std::mutex configLock;
    Settings pendingSettings;
    Pattern pendingPattern;
    Pattern pendingChain[8];
    int pendingChainLength = 0;
    std::atomic<bool> settingsDirty { false }, patternDirty { false }, chainDirty { false };
    std::atomic<bool> allOffRequest { false };
    std::atomic<int> recordModeAtomic { 0 };
    std::atomic<bool> overdubAtomic { true };

    // record FIFO (single producer audio, single consumer message)
    static constexpr int kRecSize = 256;
    RecordedNote recBuffer[kRecSize];
    std::atomic<int> recWrite { 0 }, recRead { 0 };
    int stepCursor = 0;

    // runtime
    NoteTracker tracker;
    ArpEngine engine;
    EventScheduler scheduler;
    std::mt19937 rng { 0x4A554E4F };
    double sampleRate = 44100.0;
    int64_t sampleClock = 0;           // absolute sample position of the current block start
    double internalPpq = 0.0;
    double expectedPpq = -1.0;
    int64_t lastStepIndex = INT64_MIN;
    int64_t arpCounter = 0;
    int64_t stepsSinceReset = 0;
    bool wasPlaying = false;
    bool sustainDown = false;
    int sounding[128] {};
    int64_t blockStartSample = 0;

    int seqNotes[ArpEngine::kMaxSequence] {};
    int seqVel[ArpEngine::kMaxSequence] {};

    std::atomic<int> playStep { -1 };
    std::atomic<int> lastNote { -1 };
    std::atomic<int> lastIn { -1 };
    std::atomic<uint32_t> activity { 0 };
    std::atomic<double> bpmNow { 120.0 };
    std::atomic<bool> runningFlag { false };
};

} // namespace ajarp

