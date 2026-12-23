// Direct MIDI connection to the Alpha Juno 2 (MIDI interface ports opened by the
// plugin itself). This works in every host, including Logic Pro AU, independent of the
// host's MIDI-output support. All transmission happens on a dedicated thread: the audio
// thread never blocks on MIDI.
#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>
#include "Core/AlphaJunoProtocol.h"
#include "Arp/AlphaJunoArpeggiator.h"

#include <array>
#include <atomic>
#include <deque>

class HardwareMidi : private juce::MidiInputCallback,
                     private juce::Thread,
                     private juce::Timer
{
public:
    enum class Status { Disconnected, Connected, Sending, Receiving, Error };

    struct LogEntry
    {
        double timeMs;
        bool outgoing;
        juce::String text;
        juce::String hex;
    };

    HardwareMidi();
    ~HardwareMidi() override;

    // ports --------------------------------------------------------------------------
    static juce::Array<juce::MidiDeviceInfo> availableInputs()  { return juce::MidiInput::getAvailableDevices(); }
    static juce::Array<juce::MidiDeviceInfo> availableOutputs() { return juce::MidiOutput::getAvailableDevices(); }
    bool openInput (const juce::String& identifier);
    bool openOutput (const juce::String& identifier);
    void closeAll();
    juce::String inputId() const  { return wantedInput; }
    juce::String outputId() const { return wantedOutput; }
    bool hasOutput() const        { return outputOpen.load(); }
    bool hasInput() const         { return inputOpen.load(); }

    Status status() const;
    juce::String statusText() const;
    juce::String lastError() const;

    // transmission (any thread except audio) -------------------------------------------
    void send (const aj::Bytes& message, const juce::String& description = {});
    /** Mark a tone parameter as changed; the sender thread coalesces them into IPR messages. */
    void markParameterDirty (int paramId, int panelValue) noexcept; // lock-free, audio-thread safe
    void clearDirtyParameters() noexcept;
    void setChannel (int ch)               { channel.store (juce::jlimit (0, 15, ch)); }
    int  getChannel() const                { return channel.load(); }
    void setSysExEnabled (bool e)          { sysexEnabled.store (e); }
    void setMinMessageIntervalMs (double ms) { minIntervalMs.store (juce::jlimit (0.0, 100.0, ms)); }

    // timed short messages (audio thread, lock-free) ---------------------------------
    /** Queue a 1-3 byte message to be sent at the given Time::getMillisecondCounterHiRes() time. */
    bool sendTimed (const uint8_t* data, int size, double dueMs) noexcept;

    // reception ----------------------------------------------------------------------
    /** Pop received SysEx messages (message thread). */
    std::vector<aj::Bytes> popReceivedSysEx();
    /** Notes / controllers from the hardware keyboard, for the arpeggiator (audio thread). */
    int popReceivedShort (ajarp::MidiOut* out, int max) noexcept;
    void setForwardHardwareNotes (bool b)  { forwardNotes.store (b); }

    /** External MIDI clock from the hardware input. */
    ajarp::TransportInfo midiClockTransport (double nowMs) const;

    // monitor ------------------------------------------------------------------------
    std::vector<LogEntry> popLog();
    void setLogActiveSensing (bool b)      { logActiveSensing.store (b); }

    std::function<void()> onConnectionChanged; // message thread

private:
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void run() override;
    void timerCallback() override;
    void log (bool outgoing, const uint8_t* d, int size);
    void sendNow (const aj::Bytes& b);
    void setStatusError (const juce::String& e);

    std::unique_ptr<juce::MidiInput> input;
    std::unique_ptr<juce::MidiOutput> output;
    juce::String wantedInput, wantedOutput;
    std::atomic<bool> inputOpen { false }, outputOpen { false };
    juce::CriticalSection deviceLock;

    // queued messages
    juce::CriticalSection queueLock;
    std::deque<std::pair<aj::Bytes, juce::String>> queue;

    // dirty tone parameters (value + 1, 0 = clean)
    std::array<std::atomic<int>, aj::NUM_TONE_PARAMS> dirty;

    // timed short messages: single-producer (audio) / single-consumer (sender) ring
    struct Timed { double due; uint8_t data[3]; uint8_t size; };
    static constexpr int kTimedSize = 4096;
    Timed timed[kTimedSize];
    std::atomic<int> timedWrite { 0 }, timedRead { 0 };
    std::vector<Timed> timedPending; // sender-thread local, sorted

    // received
    juce::CriticalSection rxLock;
    std::vector<aj::Bytes> rxSysEx;
    static constexpr int kShortSize = 1024;
    ajarp::MidiOut rxShort[kShortSize];
    std::atomic<int> shortWrite { 0 }, shortRead { 0 };
    std::atomic<bool> forwardNotes { false };

    // clock
    mutable juce::SpinLock clockLock;
    ajarp::MidiClockTracker clock;

    // log
    juce::CriticalSection logLock;
    std::deque<LogEntry> logEntries;
    std::atomic<bool> logActiveSensing { false };

    std::atomic<int> channel { 0 };
    std::atomic<bool> sysexEnabled { true };
    std::atomic<double> minIntervalMs { 8.0 };
    std::atomic<double> lastTxMs { 0 }, lastRxMs { 0 }, busyUntilMs { 0 };
    std::atomic<bool> errorFlag { false };
    juce::CriticalSection errorLock;
    juce::String errorText;
    std::atomic<double> errorTimeMs { 0 };
};
