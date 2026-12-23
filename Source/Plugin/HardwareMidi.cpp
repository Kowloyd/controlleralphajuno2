#include "HardwareMidi.h"

namespace
{
    double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    bool deviceListed (const juce::Array<juce::MidiDeviceInfo>& list, const juce::String& id)
    {
        for (auto& d : list)
            if (d.identifier == id) return true;
        return false;
    }
}

HardwareMidi::HardwareMidi() : juce::Thread ("Alpha Juno MIDI sender")
{
    for (auto& d : dirty) d.store (0);
    timedPending.reserve (kTimedSize);
    startThread (juce::Thread::Priority::high);
    startTimer (1000);
}

HardwareMidi::~HardwareMidi()
{
    stopTimer();
    signalThreadShouldExit();
    notify();
    stopThread (2000);
    closeAll();
}

// --------------------------------------------------------------------------------------
bool HardwareMidi::openInput (const juce::String& identifier)
{
    const juce::ScopedLock sl (deviceLock);
    if (input) { input->stop(); input.reset(); }
    inputOpen = false;
    wantedInput = identifier;
    if (identifier.isEmpty()) return true;
    input = juce::MidiInput::openDevice (identifier, this);
    if (! input)
    {
        setStatusError ("Cannot open MIDI input");
        return false;
    }
    input->start();
    inputOpen = true;
    return true;
}

bool HardwareMidi::openOutput (const juce::String& identifier)
{
    const juce::ScopedLock sl (deviceLock);
    output.reset();
    outputOpen = false;
    wantedOutput = identifier;
    if (identifier.isEmpty()) return true;
    output = juce::MidiOutput::openDevice (identifier);
    if (! output)
    {
        setStatusError ("Cannot open MIDI output");
        return false;
    }
    outputOpen = true;
    return true;
}

void HardwareMidi::closeAll()
{
    const juce::ScopedLock sl (deviceLock);
    if (output)
        for (int ch = 0; ch < 16; ++ch)
            output->sendMessageNow (juce::MidiMessage::allNotesOff (ch + 1));
    if (input) { input->stop(); input.reset(); }
    output.reset();
    inputOpen = outputOpen = false;
}

void HardwareMidi::setStatusError (const juce::String& e)
{
    {
        const juce::ScopedLock sl (errorLock);
        errorText = e;
    }
    errorFlag = true;
    errorTimeMs = nowMs();
}

HardwareMidi::Status HardwareMidi::status() const
{
    const double t = nowMs();
    if (errorFlag.load() && t - errorTimeMs.load() < 3000) return Status::Error;
    if (! outputOpen.load() && ! inputOpen.load()) return Status::Disconnected;
    if (t - lastTxMs.load() < 150) return Status::Sending;
    if (t - lastRxMs.load() < 150) return Status::Receiving;
    return Status::Connected;
}

juce::String HardwareMidi::statusText() const
{
    switch (status())
    {
        case Status::Disconnected: return "DISCONNECTED";
        case Status::Connected:    return outputOpen.load() ? "CONNECTED" : "INPUT ONLY";
        case Status::Sending:      return "SENDING";
        case Status::Receiving:    return "RECEIVING";
        case Status::Error:        return "ERROR";
    }
    return {};
}

juce::String HardwareMidi::lastError() const
{
    const juce::ScopedLock sl (errorLock);
    return errorText;
}

// --------------------------------------------------------------------------------------
void HardwareMidi::send (const aj::Bytes& message, const juce::String& description)
{
    if (message.empty()) return;
    if (message[0] == 0xF0 && ! sysexEnabled.load()) return;
    {
        const juce::ScopedLock sl (queueLock);
        queue.emplace_back (message, description);
    }
    notify();
}

void HardwareMidi::markParameterDirty (int paramId, int panelValue) noexcept
{
    if (paramId < 0 || paramId >= aj::NUM_TONE_PARAMS) return;
    dirty[(size_t) paramId].store (panelValue + 1, std::memory_order_release);
    notify();
}

void HardwareMidi::clearDirtyParameters() noexcept
{
    for (auto& d : dirty) d.store (0);
}

bool HardwareMidi::sendTimed (const uint8_t* data, int size, double dueMs) noexcept
{
    const int w = timedWrite.load (std::memory_order_relaxed);
    const int next = (w + 1) % kTimedSize;
    if (next == timedRead.load (std::memory_order_acquire)) return false; // full
    auto& t = timed[w];
    t.due = dueMs;
    t.size = (uint8_t) juce::jlimit (1, 3, size);
    for (int i = 0; i < t.size; ++i) t.data[i] = data[i];
    timedWrite.store (next, std::memory_order_release);
    notify();
    return true;
}

void HardwareMidi::sendNow (const aj::Bytes& b)
{
    const juce::ScopedLock sl (deviceLock);
    if (! output) return;
    output->sendMessageNow (juce::MidiMessage (b.data(), (int) b.size()));
    lastTxMs = nowMs();
    log (true, b.data(), (int) b.size());
}

void HardwareMidi::run()
{
    while (! threadShouldExit())
    {
        const double t = nowMs();

        // 1. timed short messages (arpeggiator / forwarded notes) — highest priority
        {
            int r = timedRead.load (std::memory_order_relaxed);
            const int w = timedWrite.load (std::memory_order_acquire);
            while (r != w)
            {
                timedPending.push_back (timed[r]);
                r = (r + 1) % kTimedSize;
            }
            timedRead.store (r, std::memory_order_release);
            std::stable_sort (timedPending.begin(), timedPending.end(), [] (const Timed& a, const Timed& b) { return a.due < b.due; });
            size_t sent = 0;
            while (sent < timedPending.size() && timedPending[sent].due <= t + 0.25)
            {
                const auto& e = timedPending[sent++];
                sendNow (aj::Bytes (e.data, e.data + e.size));
            }
            if (sent) timedPending.erase (timedPending.begin(), timedPending.begin() + (long) sent);
        }

        // 2. SysEx and other queued messages, rate limited
        if (t >= busyUntilMs.load())
        {
            aj::Bytes msg;
            juce::String desc;
            {
                const juce::ScopedLock sl (queueLock);
                if (! queue.empty())
                {
                    msg = std::move (queue.front().first);
                    desc = queue.front().second;
                    queue.pop_front();
                }
            }

            // 3. coalesced tone parameter edits -> IPR
            if (msg.empty() && sysexEnabled.load())
                for (int id = 0; id < aj::NUM_TONE_PARAMS; ++id)
                {
                    const int v = dirty[(size_t) id].exchange (0, std::memory_order_acq_rel);
                    if (v > 0)
                    {
                        msg = aj::AlphaJunoProtocol::buildIPR (channel.load(), id, v - 1);
                        break;
                    }
                }

            if (! msg.empty())
            {
                sendNow (msg);
                // 31250 baud = 0.32 ms per byte, plus processing gap for the instrument
                const double gap = msg[0] == 0xF0 ? msg.size() * 0.32 + minIntervalMs.load() : 0.5;
                busyUntilMs = nowMs() + gap;
                continue;
            }
        }

        // sleep until the next due event
        double waitMs = 20.0;
        if (! timedPending.empty()) waitMs = juce::jmin (waitMs, timedPending.front().due - nowMs());
        if (busyUntilMs.load() > nowMs()) waitMs = juce::jmin (waitMs, busyUntilMs.load() - nowMs());
        if (waitMs > 1.5)
            wait ((int) (waitMs - 1.0));
        else if (waitMs > 0.05)
            juce::Thread::yield(); // final approach: avoid coarse OS sleep granularity
    }
}

// --------------------------------------------------------------------------------------
void HardwareMidi::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    const double tSec = m.getTimeStamp();
    const auto* raw = m.getRawData();
    const int size = m.getRawDataSize();

    if (m.isMidiClock())
    {
        const juce::SpinLock::ScopedLockType sl (clockLock);
        clock.onTick (tSec);
        return; // not logged: 24 per quarter note
    }
    if (m.isMidiStart())    { const juce::SpinLock::ScopedLockType sl (clockLock); clock.onStart (tSec); }
    if (m.isMidiContinue()) { const juce::SpinLock::ScopedLockType sl (clockLock); clock.onContinue (tSec); }
    if (m.isMidiStop())     { const juce::SpinLock::ScopedLockType sl (clockLock); clock.onStop(); }
    if (m.isSongPositionPointer()) { const juce::SpinLock::ScopedLockType sl (clockLock); clock.onSongPosition (m.getSongPositionPointerMidiBeat()); }

    if (m.isActiveSense())
    {
        if (logActiveSensing.load()) log (false, raw, size);
        return;
    }

    lastRxMs = nowMs();
    log (false, raw, size);

    if (m.isSysEx())
    {
        const juce::ScopedLock sl (rxLock);
        rxSysEx.emplace_back (raw, raw + size);
        return;
    }

    if (forwardNotes.load() && (m.isNoteOnOrOff() || m.isController() || m.isPitchWheel() || m.isChannelPressure()))
    {
        const int w = shortWrite.load (std::memory_order_relaxed);
        const int next = (w + 1) % kShortSize;
        if (next != shortRead.load (std::memory_order_acquire))
        {
            ajarp::MidiOut o;
            o.size = (uint8_t) juce::jmin (3, size);
            for (int i = 0; i < o.size; ++i) o.data[i] = raw[i];
            rxShort[w] = o;
            shortWrite.store (next, std::memory_order_release);
        }
    }
}

std::vector<aj::Bytes> HardwareMidi::popReceivedSysEx()
{
    const juce::ScopedLock sl (rxLock);
    std::vector<aj::Bytes> out;
    out.swap (rxSysEx);
    return out;
}

int HardwareMidi::popReceivedShort (ajarp::MidiOut* out, int max) noexcept
{
    int n = 0;
    int r = shortRead.load (std::memory_order_relaxed);
    const int w = shortWrite.load (std::memory_order_acquire);
    while (r != w && n < max)
    {
        out[n++] = rxShort[r];
        r = (r + 1) % kShortSize;
    }
    shortRead.store (r, std::memory_order_release);
    return n;
}

ajarp::TransportInfo HardwareMidi::midiClockTransport (double tMs) const
{
    ajarp::TransportInfo t;
    const juce::SpinLock::ScopedLockType sl (clockLock);
    t.playing = clock.isRunning();
    t.hasPosition = true;
    t.bpm = clock.bpm();
    t.ppq = clock.ppqAt (tMs * 0.001);
    return t;
}

// --------------------------------------------------------------------------------------
void HardwareMidi::log (bool outgoing, const uint8_t* d, int size)
{
    LogEntry e;
    e.timeMs = nowMs();
    e.outgoing = outgoing;
    e.text = aj::AlphaJunoProtocol::describe (d, (size_t) size);
    juce::String hex;
    for (int i = 0; i < juce::jmin (size, 48); ++i) hex << juce::String::toHexString ((int) d[i]).paddedLeft ('0', 2).toUpperCase() << ' ';
    if (size > 48) hex << "... (" << size << " bytes)";
    e.hex = hex.trimEnd();
    const juce::ScopedLock sl (logLock);
    logEntries.push_back (std::move (e));
    while (logEntries.size() > 2000) logEntries.pop_front();
}

std::vector<HardwareMidi::LogEntry> HardwareMidi::popLog()
{
    const juce::ScopedLock sl (logLock);
    std::vector<LogEntry> out (logEntries.begin(), logEntries.end());
    logEntries.clear();
    return out;
}

void HardwareMidi::timerCallback()
{
    // connection monitoring and automatic reconnection
    bool changed = false;
    const auto outs = availableOutputs();
    const auto ins = availableInputs();
    if (wantedOutput.isNotEmpty())
    {
        const bool listed = deviceListed (outs, wantedOutput);
        if (outputOpen.load() && ! listed)
        {
            const juce::ScopedLock sl (deviceLock);
            output.reset();
            outputOpen = false;
            setStatusError ("MIDI output disconnected");
            changed = true;
        }
        else if (! outputOpen.load() && listed)
        {
            const auto id = wantedOutput;
            changed = openOutput (id) || changed;
        }
    }
    if (wantedInput.isNotEmpty())
    {
        const bool listed = deviceListed (ins, wantedInput);
        if (inputOpen.load() && ! listed)
        {
            const juce::ScopedLock sl (deviceLock);
            if (input) { input->stop(); input.reset(); }
            inputOpen = false;
            setStatusError ("MIDI input disconnected");
            changed = true;
        }
        else if (! inputOpen.load() && listed)
        {
            const auto id = wantedInput;
            changed = openInput (id) || changed;
        }
    }
    if (changed && onConnectionChanged) onConnectionChanged();
}
