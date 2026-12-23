#include "AlphaJunoArpeggiator.h"
#include <algorithm>
#include <cmath>

namespace ajarp
{

// ======================================================================================
// NoteTracker
void NoteTracker::reset()
{
    numHeld = 0;
    numDown = 0;
    std::fill (std::begin (down), std::end (down), false);
}

void NoteTracker::clear() { numHeld = 0; }

bool NoteTracker::noteOn (int note, int velocity, bool latch)
{
    note = std::clamp (note, 0, 127);
    const bool newGesture = numDown == 0;
    bool startsChord = numHeld == 0;
    if (latch && newGesture)
    {
        numHeld = 0;
        startsChord = true;
    }
    if (! down[note]) { down[note] = true; ++numDown; }

    for (int i = 0; i < numHeld; ++i)
        if (heldNotes[i].note == note)
        {
            heldNotes[i].velocity = velocity;
            return startsChord;
        }
    if (numHeld < 128)
        heldNotes[numHeld++] = { note, velocity, ++orderCounter };
    return startsChord;
}

void NoteTracker::noteOff (int note, bool keepHeld)
{
    note = std::clamp (note, 0, 127);
    if (down[note]) { down[note] = false; --numDown; }
    if (keepHeld) return;
    for (int i = 0; i < numHeld; ++i)
        if (heldNotes[i].note == note)
        {
            for (int j = i; j + 1 < numHeld; ++j) heldNotes[j] = heldNotes[j + 1];
            --numHeld;
            return;
        }
}

void NoteTracker::releaseUnpressed()
{
    int w = 0;
    for (int i = 0; i < numHeld; ++i)
        if (down[heldNotes[i].note]) heldNotes[w++] = heldNotes[i];
    numHeld = w;
}

int NoteTracker::sortedByPitch (Held* out) const
{
    std::copy (heldNotes, heldNotes + numHeld, out);
    std::sort (out, out + numHeld, [] (const Held& a, const Held& b) { return a.note < b.note; });
    return numHeld;
}

int NoteTracker::sortedByOrder (Held* out) const
{
    std::copy (heldNotes, heldNotes + numHeld, out);
    std::sort (out, out + numHeld, [] (const Held& a, const Held& b) { return a.order < b.order; });
    return numHeld;
}

const NoteTracker::Held* NoteTracker::byPriority (NotePriority p) const
{
    if (numHeld == 0) return nullptr;
    const Held* best = &heldNotes[0];
    for (int i = 1; i < numHeld; ++i)
    {
        const Held& h = heldNotes[i];
        if ((p == NotePriority::Last && h.order > best->order) || (p == NotePriority::Lowest && h.note < best->note)
            || (p == NotePriority::Highest && h.note > best->note))
            best = &h;
    }
    return best;
}

// ======================================================================================
// ArpEngine
int ArpEngine::buildSequence (const NoteTracker& t, const Settings& s, int* outN, int* outV, std::mt19937&) const
{
    NoteTracker::Held buf[128];
    const int octaves = std::clamp (s.octaves, 1, 5);
    int octOrder[10];
    int numOct = 0;
    switch (s.octaveDirection)
    {
        case OctaveDirection::Down:   for (int o = octaves - 1; o >= 0; --o) octOrder[numOct++] = o; break;
        case OctaveDirection::UpDown:
            for (int o = 0; o < octaves; ++o) octOrder[numOct++] = o;
            for (int o = octaves - 2; o >= 1; --o) octOrder[numOct++] = o;
            break;
        default:                      for (int o = 0; o < octaves; ++o) octOrder[numOct++] = o; break;
    }

    int n = 0;
    auto push = [&] (int note, int vel) { if (n < kMaxSequence && note >= 0 && note <= 127) { outN[n] = note; outV[n] = vel; ++n; } };

    const bool ordered = s.mode == Mode::PlayedOrder || s.mode == Mode::AsPlayed;
    const int count = ordered ? t.sortedByOrder (buf) : t.sortedByPitch (buf);
    if (count == 0) return 0;

    if (s.mode == Mode::AsPlayed)
    {
        for (int i = 0; i < count; ++i)
            for (int o = 0; o < numOct; ++o) push (buf[i].note + 12 * octOrder[o], buf[i].velocity);
        return n;
    }

    for (int o = 0; o < numOct; ++o)
        for (int i = 0; i < count; ++i) push (buf[i].note + 12 * octOrder[o], buf[i].velocity);

    if (s.mode == Mode::Up || s.mode == Mode::PlayedOrder || s.mode == Mode::Random)
        return n;

    const int base = n;
    auto reverseRange = [&] (int a, int b) { std::reverse (outN + a, outN + b); std::reverse (outV + a, outV + b); };

    if (s.mode == Mode::Down) { reverseRange (0, n); return n; }

    const bool inclusive = s.mode == Mode::UpDownInclusive || s.mode == Mode::DownUpInclusive;
    const bool downFirst = s.mode == Mode::DownUp || s.mode == Mode::DownUpInclusive;
    if (downFirst) reverseRange (0, base);
    // append the mirrored part
    const int from = inclusive ? base - 1 : base - 2;
    const int to   = inclusive ? 0 : 1;
    for (int i = from; i >= to; --i) push (outN[i], outV[i]);
    return n;
}

// ======================================================================================
// EventScheduler
bool EventScheduler::add (int64_t time, const MidiOut& m)
{
    if (count >= kCapacity) return false;
    const bool isOff = (m.data[0] & 0xf0) == 0x80;
    // insertion keeping (time, offs-first) order
    int i = count;
    while (i > 0)
    {
        const Ev& p = events[i - 1];
        const bool pOff = (p.m.data[0] & 0xf0) == 0x80;
        if (p.time < time || (p.time == time && (pOff || ! isOff))) break;
        events[i] = events[i - 1];
        --i;
    }
    events[i] = { time, m };
    ++count;
    return true;
}

void EventScheduler::truncateNoteOff (int note, int64_t time)
{
    for (int i = 0; i < count; ++i)
        if ((events[i].m.data[0] & 0xf0) == 0x80 && events[i].m.data[1] == note && events[i].time > time)
        {
            MidiOut m = events[i].m;
            for (int j = i; j + 1 < count; ++j) events[j] = events[j + 1];
            --count;
            add (time, m);
            return;
        }
}

void EventScheduler::extendAllNoteOffs (int64_t newTime)
{
    MidiOut offs[kCapacity];
    int numOffs = 0, w = 0;
    for (int i = 0; i < count; ++i)
    {
        if ((events[i].m.data[0] & 0xf0) == 0x80 && events[i].time < newTime) offs[numOffs++] = events[i].m;
        else events[w++] = events[i];
    }
    count = w;
    for (int i = 0; i < numOffs; ++i) add (newTime, offs[i]);
}

void EventScheduler::pullAllNoteOffs (int64_t time)
{
    for (int i = 0; i < count; ++i)
        if ((events[i].m.data[0] & 0xf0) == 0x80 && events[i].time > time) events[i].time = time;
    // re-establish order: offs (now at `time`) must precede later ons
    for (int i = 1; i < count; ++i)
    {
        Ev e = events[i];
        const bool eOff = (e.m.data[0] & 0xf0) == 0x80;
        int j = i;
        while (j > 0)
        {
            const Ev& p = events[j - 1];
            const bool pOff = (p.m.data[0] & 0xf0) == 0x80;
            if (p.time < e.time || (p.time == e.time && (pOff || ! eOff))) break;
            events[j] = events[j - 1];
            --j;
        }
        events[j] = e;
    }
}

void EventScheduler::dropNoteOns()
{
    int w = 0;
    for (int i = 0; i < count; ++i)
        if ((events[i].m.data[0] & 0xf0) != 0x90) events[w++] = events[i];
    count = w;
}

void EventScheduler::emit (int64_t start, int n, MidiOutBuffer& out)
{
    int consumed = 0;
    while (consumed < count && events[consumed].time < start + n)
    {
        MidiOut m = events[consumed].m;
        m.sampleOffset = (int) std::clamp<int64_t> (events[consumed].time - start, 0, n - 1);
        out.push (m);
        ++consumed;
    }
    if (consumed)
    {
        for (int i = consumed; i < count; ++i) events[i - consumed] = events[i];
        count -= consumed;
    }
}

// ======================================================================================
// Clock helpers
void MidiClockTracker::onTick (double t)
{
    const double interval = t - lastTick;
    if (interval > 1e-4 && interval < 0.5)
    {
        const double inst = 60.0 / (interval * 24.0);
        smoothedBpm = smoothedBpm * 0.9 + inst * 0.1;
    }
    lastTick = t;
    if (running) ++ticks;
}

double MidiClockTracker::ppqAt (double t) const
{
    const double tickLen = 60.0 / (smoothedBpm * 24.0);
    const double frac = std::clamp ((t - lastTick) / tickLen, 0.0, 1.0);
    return ((double) ticks + frac) / 24.0;
}

double TapTempo::tap (double t)
{
    if (n > 0 && t - taps[n - 1] > 2.0) n = 0;
    if (n == 8) { std::copy (taps + 1, taps + 8, taps); n = 7; }
    taps[n++] = t;
    if (n < 2) return 0.0;
    const double avg = (taps[n - 1] - taps[0]) / (n - 1);
    return std::clamp (60.0 / avg, 20.0, 300.0);
}

// ======================================================================================
// Facade
AlphaJunoArpeggiator::AlphaJunoArpeggiator()
{
    pattern.length = 16;
}

void AlphaJunoArpeggiator::prepare (double sr, int)
{
    sampleRate = sr > 0 ? sr : 44100.0;
    scheduler.clear();
    tracker.reset();
    std::fill (std::begin (sounding), std::end (sounding), 0);
    lastStepIndex = INT64_MIN;
    expectedPpq = -1.0;
    sampleClock = 0;
}

void AlphaJunoArpeggiator::setSettings (const Settings& s)
{
    std::lock_guard<std::mutex> l (configLock);
    pendingSettings = s;
    settingsDirty = true;
}

void AlphaJunoArpeggiator::setPattern (const Pattern& p)
{
    std::lock_guard<std::mutex> l (configLock);
    pendingPattern = p;
    patternDirty = true;
}

void AlphaJunoArpeggiator::setChain (const std::vector<Pattern>& c)
{
    std::lock_guard<std::mutex> l (configLock);
    pendingChainLength = (int) std::min<size_t> (c.size(), 8);
    for (int i = 0; i < pendingChainLength; ++i) pendingChain[i] = c[(size_t) i];
    chainDirty = true;
}

void AlphaJunoArpeggiator::setRecordMode (RecordMode m, bool overdub)
{
    recordModeAtomic = (int) m;
    overdubAtomic = overdub;
    stepCursor = 0;
}

int AlphaJunoArpeggiator::popRecorded (RecordedNote* out, int max)
{
    int n = 0;
    int r = recRead.load();
    const int w = recWrite.load (std::memory_order_acquire);
    while (r != w && n < max)
    {
        out[n++] = recBuffer[r];
        r = (r + 1) % kRecSize;
    }
    recRead.store (r, std::memory_order_release);
    return n;
}

void AlphaJunoArpeggiator::applySettingsNow (const Settings& s)
{
    const bool holdWasOn = settings.hold || settings.latch;
    settings = s;
    if (holdWasOn && ! (settings.hold || settings.latch) && ! sustainDown)
        tracker.releaseUnpressed();
}

void AlphaJunoArpeggiator::syncFromMessageThread()
{
    if (! (settingsDirty || patternDirty || chainDirty)) return;
    std::unique_lock<std::mutex> l (configLock, std::try_to_lock);
    if (! l.owns_lock()) return;
    if (settingsDirty)
    {
        const bool holdWasOn = settings.hold || settings.latch;
        settings = pendingSettings;
        if (holdWasOn && ! (settings.hold || settings.latch) && ! sustainDown)
            tracker.releaseUnpressed();
        settingsDirty = false;
    }
    if (patternDirty) { pattern = pendingPattern; patternDirty = false; }
    if (chainDirty)
    {
        chainLength = pendingChainLength;
        for (int i = 0; i < chainLength; ++i) chain[i] = pendingChain[i];
        chainDirty = false;
    }
}

void AlphaJunoArpeggiator::markSounding (int note, bool on)
{
    if (on) ++sounding[note];
    else if (sounding[note] > 0) --sounding[note];
}

void AlphaJunoArpeggiator::flushAll (MidiOutBuffer& out, int offset)
{
    scheduler.clear();
    for (int n = 0; n < 128; ++n)
        if (sounding[n] > 0)
        {
            out.push (MidiOut::noteOff (offset, settings.outputChannel, n));
            sounding[n] = 0;
        }
    out.push (MidiOut::cc (offset, settings.outputChannel, 123, 0)); // All Notes Off (recognised by the JU-2)
}

void AlphaJunoArpeggiator::handleInput (const MidiOut& m, MidiOutBuffer& out, double blockStartPpq, double samplesPerPpq)
{
    const int status = m.data[0] & 0xf0;
    const int note = m.data[1];
    const int vel = m.data[2];
    const bool active = settings.enabled;
    const bool inRange = note >= settings.keyRangeLow && note <= settings.keyRangeHigh;

    auto passThrough = [&]
    {
        MidiOut p = m;
        if (status >= 0x80 && status <= 0xE0)
            p.data[0] = (uint8_t) (status | (settings.outputChannel & 15));
        out.push (p);
        if (status == 0x90 && vel > 0) markSounding (note, true);
        if (status == 0x80 || (status == 0x90 && vel == 0)) markSounding (note, false);
    };

    if (status == 0x90 && vel > 0)
    {
        lastIn.store (note);                 // MIDI note input monitoring
        if (! active || ! inRange) { passThrough(); return; }
        const bool startsChord = tracker.noteOn (note, vel, settings.latch);
        if (startsChord && settings.retrigger)
        {
            arpCounter = 0;
            if (settings.clock == ClockSource::Internal)
            {
                internalPpq = -(double) m.sampleOffset / samplesPerPpq; // first step lands on this note
                lastStepIndex = INT64_MIN;
                expectedPpq = -1.0;
            }
        }
        const auto rec = (RecordMode) recordModeAtomic.load();
        const int len = std::clamp (pattern.length, 1, kMaxSteps);
        int recStep = -1;
        if (rec == RecordMode::Step)
        {
            recStep = stepCursor;
            stepCursor = (stepCursor + 1) % len;
        }
        else if (rec == RecordMode::RealTime && runningFlag.load())
        {
            const double stepLen = divisionInQuarters (settings.division);
            const double ppq = blockStartPpq + m.sampleOffset / samplesPerPpq;
            recStep = (int) (((int64_t) std::llround (ppq / stepLen)) % len);
            if (recStep < 0) recStep += len;
        }
        if (recStep >= 0)
        {
            const int w = recWrite.load();
            const int next = (w + 1) % kRecSize;
            if (next != recRead.load (std::memory_order_acquire))
            {
                recBuffer[w] = { recStep, note, vel };
                recWrite.store (next, std::memory_order_release);
            }
        }
        return;
    }

    if (status == 0x80 || (status == 0x90 && vel == 0))
    {
        if (! active || ! inRange) { passThrough(); return; }
        tracker.noteOff (note, settings.hold || settings.latch || (sustainDown && settings.sustainPedalHolds));
        return;
    }

    if (status == 0xB0 && note == 64 && active && settings.sustainPedalHolds)
    {
        sustainDown = vel >= 64;
        if (! sustainDown && ! settings.hold && ! settings.latch) tracker.releaseUnpressed();
        return; // consumed: the pedal controls the arpeggiator, not the synth
    }

    passThrough();
}

void AlphaJunoArpeggiator::triggerStep (int64_t k, double stepLen, double blockStartPpq, double spp)
{
    // ---- which pattern / step --------------------------------------------------------
    const Pattern* pat = &pattern;
    int64_t local = k;
    if (chainLength > 0)
    {
        int64_t total = 0;
        for (int i = 0; i < chainLength; ++i) total += std::clamp (chain[i].length, 1, kMaxSteps);
        int64_t pos = ((k % total) + total) % total;
        for (int i = 0; i < chainLength; ++i)
        {
            const int len = std::clamp (chain[i].length, 1, kMaxSteps);
            if (pos < len) { pat = &chain[i]; local = pos; break; }
            pos -= len;
        }
    }
    const int len = std::clamp (chainLength > 0 ? pat->length : settings.patternLength, 1, kMaxSteps);
    const int s = (int) (((local % len) + len) % len);
    playStep.store (s);
    const Step& st = pat->steps[(size_t) s];

    // ---- timing ----------------------------------------------------------------------
    const double ppqPerMs = bpmNow.load() / 60000.0;
    double t = (double) k * stepLen;
    if (k & 1) t += (std::clamp ((double) settings.swing, 0.5, 0.75) - 0.5) * 2.0 * stepLen;
    t += grooveOffset (settings.groove, s) * stepLen;
    t += std::clamp ((double) st.timing, -0.5, 0.5) * stepLen;
    t += settings.timingOffsetMs * ppqPerMs;
    if (settings.humanizeMs > 0)
        t += std::uniform_real_distribution<double> (-settings.humanizeMs, settings.humanizeMs) (rng) * ppqPerMs;

    auto toSample = [&] (double ppq) { return blockStartSample + (int64_t) std::llround ((ppq - blockStartPpq) * spp); };
    const int64_t onTime = std::max (toSample (t), blockStartSample);

    if (! st.on) return;
    if (st.tie)
    {
        scheduler.extendAllNoteOffs (toSample ((double) (k + 1) * stepLen));
        return;
    }
    std::uniform_real_distribution<float> u01 (0.f, 1.f);
    if (u01 (rng) > st.probability * settings.noteProbability) return;

    // ---- note selection --------------------------------------------------------------
    int notes[128];
    int vels[128];
    int numNotes = 0;
    const int reps = std::clamp (settings.repeats, 1, 8);
    const int64_t idx = arpCounter / reps;
    const int octaves = std::clamp (settings.octaves, 1, 5);
    auto octaveShift = [&] () -> int
    {
        int o = (int) (idx % (settings.octaveDirection == OctaveDirection::UpDown && octaves > 1 ? 2 * octaves - 2 : octaves));
        if (settings.octaveDirection == OctaveDirection::Down) o = octaves - 1 - o;
        if (settings.octaveDirection == OctaveDirection::UpDown && o >= octaves) o = 2 * octaves - 2 - o;
        return 12 * o;
    };

    switch (settings.mode)
    {
        case Mode::Chord:
        {
            NoteTracker::Held buf[128];
            const int c = tracker.sortedByPitch (buf);
            const int sh = octaveShift();
            for (int i = 0; i < c; ++i) { notes[numNotes] = buf[i].note + sh; vels[numNotes++] = buf[i].velocity; }
            break;
        }
        case Mode::NoteRepeat:
            if (auto* h = tracker.byPriority (settings.priority)) { notes[0] = h->note + octaveShift(); vels[0] = h->velocity; numNotes = 1; }
            break;
        case Mode::CustomPattern:
        {
            const auto* h = tracker.byPriority (settings.priority);
            if (h || settings.playWithoutInput)
            {
                notes[0] = (h ? h->note : settings.rootNote) + st.note + octaveShift();
                vels[0] = h ? h->velocity : settings.velocity;
                numNotes = 1;
            }
            break;
        }
        default:
        {
            const int n = engine.buildSequence (tracker, settings, seqNotes, seqVel, rng);
            if (n > 0)
            {
                const int i = settings.mode == Mode::Random ? (int) (rng() % (unsigned) n) : (int) (idx % n);
                notes[0] = seqNotes[i]; vels[0] = seqVel[i]; numNotes = 1;
            }
        }
    }
    ++arpCounter;
    if (numNotes == 0) return;

    // ---- velocity / length -----------------------------------------------------------
    double noteLen = stepLen * std::clamp ((double) settings.gate, 0.01, 2.0) * std::clamp ((double) st.gate, 0.05, 2.0);
    if (settings.legato || st.slide) noteLen = std::max (noteLen, stepLen * 1.02);
    const int ratchet = std::clamp (st.ratchet, 1, 4);

    for (int r = 0; r < ratchet; ++r)
    {
        const double subStart = t + r * stepLen / ratchet;
        const double subLen = ratchet > 1 ? std::min (noteLen, stepLen) / ratchet : noteLen;
        const int64_t on = r == 0 ? onTime : std::max (toSample (subStart), blockStartSample);
        const int64_t off = std::max (on + 1, toSample (subStart + subLen));
        for (int i = 0; i < numNotes; ++i)
        {
            const int note = notes[i] + settings.transpose;
            if (note < 0 || note > 127) continue;
            int v = settings.velocityFromInput ? vels[i] : settings.velocity;
            v = v * std::clamp (st.velocity, 1, 127) / 100;
            if (st.accent) v += settings.accentAmount;
            if (settings.velocityVariation > 0)
                v += std::uniform_int_distribution<int> (-settings.velocityVariation, settings.velocityVariation) (rng);
            if (settings.humanizeVelocity > 0)
                v += (int) std::uniform_real_distribution<float> (-settings.humanizeVelocity, settings.humanizeVelocity) (rng);
            v = std::clamp (v, 1, 127);
            scheduler.truncateNoteOff (note, on);
            scheduler.add (on, MidiOut::noteOn (0, settings.outputChannel, note, v));
            scheduler.add (off, MidiOut::noteOff (0, settings.outputChannel, note));
            lastNote.store (note);
        }
    }
    activity.fetch_add (1);
}

void AlphaJunoArpeggiator::runSteps (double startPpq, double endPpq, double spp)
{
    const double stepLen = divisionInQuarters (settings.division);
    const double lookahead = 0.5 * stepLen
                           + (std::fabs (settings.timingOffsetMs) + settings.humanizeMs) * bpmNow.load() / 60000.0;
    int64_t k = lastStepIndex == INT64_MIN ? (int64_t) std::ceil (startPpq / stepLen - 1e-9) : lastStepIndex + 1;
    for (; (double) k * stepLen - lookahead < endPpq; ++k)
    {
        triggerStep (k, stepLen, startPpq, spp);
        lastStepIndex = k;
    }
}

void AlphaJunoArpeggiator::process (const MidiOut* in, int numIn, int numSamples, const TransportInfo& tr, MidiOutBuffer& out)
{
    syncFromMessageThread();
    blockStartSample = sampleClock;
    const int firstOut = out.count;

    const bool internal = settings.clock == ClockSource::Internal || ! tr.hasPosition;
    const double bpm = std::clamp (internal && settings.clock == ClockSource::Internal ? settings.internalBpm : tr.bpm, 20.0, 400.0);
    bpmNow.store (bpm);
    const double spp = sampleRate * 60.0 / bpm; // samples per quarter note

    if (allOffRequest.exchange (false))
    {
        flushAll (out, 0);
        tracker.reset();
        lastStepIndex = INT64_MIN;
    }

    const double hostStart = tr.ppq;
    for (int i = 0; i < numIn; ++i)
        handleInput (in[i], out, internal ? internalPpq : hostStart, spp);

    const bool hasInput = tracker.count() > 0 || (settings.mode == Mode::CustomPattern && settings.playWithoutInput);
    const bool running = settings.enabled && hasInput && (internal ? true : tr.playing);

    if (! settings.enabled && wasPlaying)
        flushAll (out, 0);

    if (running)
    {
        const double start = internal ? internalPpq : hostStart;
        const double end = start + numSamples / spp;
        if (! internal && expectedPpq >= 0 && std::fabs (start - expectedPpq) > 0.01)
        {
            // transport jump / loop: end what is sounding, restart step counting
            scheduler.pullAllNoteOffs (blockStartSample); // pending offs happen now
            scheduler.dropNoteOns();
            lastStepIndex = INT64_MIN;
        }
        runSteps (start, end, spp);
        expectedPpq = end;
    }
    else
    {
        if (wasPlaying && ! internal && ! tr.playing)
        {
            // host transport stopped: end everything now
            scheduler.pullAllNoteOffs (blockStartSample);
            scheduler.dropNoteOns();
        }
        lastStepIndex = INT64_MIN;
        expectedPpq = -1.0;
        playStep.store (-1);
        if (! hasInput) scheduler.dropNoteOns();
    }
    wasPlaying = running;
    runningFlag.store (running);

    const int before = out.count;
    scheduler.emit (sampleClock, numSamples, out);
    for (int i = before; i < out.count; ++i)
    {
        const auto& m = out.events[i];
        const int st = m.data[0] & 0xf0;
        if (st == 0x90) markSounding (m.data[1], true);
        else if (st == 0x80) markSounding (m.data[1], false);
    }

    // keep the block's output ordered by sample offset (stable insertion sort, no allocation)
    for (int i = firstOut + 1; i < out.count; ++i)
    {
        MidiOut m = out.events[i];
        int j = i;
        while (j > firstOut && out.events[j - 1].sampleOffset > m.sampleOffset) { out.events[j] = out.events[j - 1]; --j; }
        out.events[j] = m;
    }

    if (internal) internalPpq += numSamples / spp;
    sampleClock += numSamples;
}

} // namespace ajarp
