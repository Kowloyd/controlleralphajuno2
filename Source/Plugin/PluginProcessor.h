// ALPHA JUNO EDITOR — PROFESSIONAL EDITION
// AudioProcessor: single source of truth for the tone parameters (APVTS), DAW
// automation and state, hardware synchronisation, librarian, arpeggiator.
// The processor produces no audio: the Roland Alpha Juno is the sound source.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "HardwareMidi.h"
#include "Core/Handshake.h"
#include "Core/PatchTools.h"
#include "Core/PresetLibrary.h"
#include "Arp/AlphaJunoArpeggiator.h"
#include "Arp/PatternManager.h"
#include <map>
#include <optional>

namespace ids
{
    // performance (sent as MIDI channel messages)
    inline const juce::String portamento   = "portamento";
    inline const juce::String portaTime    = "portaTime";
    inline const juce::String hold         = "holdPedal";
    inline const juce::String modWheel     = "modWheel";
    inline const juce::String volume       = "volume";
    // arpeggiator (automatable subset)
    inline const juce::String arpOn        = "arpOn";
    inline const juce::String arpMode      = "arpMode";
    inline const juce::String arpDivision  = "arpDivision";
    inline const juce::String arpOctaves   = "arpOctaves";
    inline const juce::String arpGate      = "arpGate";
    inline const juce::String arpSwing     = "arpSwing";
    inline const juce::String arpVelocity  = "arpVelocity";
    inline const juce::String arpHold      = "arpHold";
    inline const juce::String arpLatch     = "arpLatch";
    inline const juce::String arpPattern   = "arpPattern";
    inline const juce::String arpLength    = "arpLength";
}

class AlphaJunoProcessor : public juce::AudioProcessor,
                           private juce::AudioProcessorValueTreeState::Listener,
                           private juce::Timer
{
public:
    enum class Routing { Hardware = 0, Daw = 1, Both = 2 };
    enum class SyncState { Unknown, InSync, SoftwareChanged, HardwareChanged };

    AlphaJunoProcessor();
    ~AlphaJunoProcessor() override;

    // AudioProcessor ------------------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                   { return true; }
    const juce::String getName() const override       { return "Alpha Juno Editor"; }
    bool acceptsMidi() const override                 { return true; }
    bool producesMidi() const override                { return true; }
    bool isMidiEffect() const override                { return false; }
    double getTailLengthSeconds() const override      { return 0.0; }
    int getNumPrograms() override                     { return 1; }
    int getCurrentProgram() override                  { return 0; }
    void setCurrentProgram (int) override             {}
    const juce::String getProgramName (int) override  { return currentName; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // patch model ---------------------------------------------------------------------
    juce::AudioProcessorValueTreeState apvts;
    aj::Patch currentPatch() const;
    juce::String currentName = "INIT TONE";
    void setPatchName (const juce::String& n);
    /** Load a patch into the editor. sendToHardware: one APR message. */
    void applyPatch (const aj::Patch& p, const juce::String& undoDescription, bool sendToHardware = true, bool recordUndo = true);
    juce::RangedAudioParameter* toneParam (int id) const { return toneParams[(size_t) id]; }
    int  getToneValue (int id) const;
    void setToneValue (int id, int value);           // message thread, records undo per gesture
    void beginGesture (int id);
    void endGesture (int id);

    // undo / redo, A/B, randomizer -------------------------------------------------------
    aj::UndoHistory undo;
    void performUndo();
    void performRedo();
    aj::ABCompare ab;
    void selectAB (aj::ABCompare::Slot s);
    aj::Randomizer randomizer;
    void randomize (aj::Randomizer::Target t, aj::Randomizer::Intensity i);

    // library --------------------------------------------------------------------------
    aj::PresetLibrary library;
    juce::File userDataFolder() const;
    void saveLibrary();
    void loadPreset (aj::PresetLibrary::Bank bank, int slot);
    int  saveCurrentAsUserPreset (const juce::String& category, int slot = -1);
    struct Loaded { aj::PresetLibrary::Bank bank = aj::PresetLibrary::Bank::Factory; int slot = 0; };
    Loaded loadedPreset;

    // hardware --------------------------------------------------------------------------
    HardwareMidi hardware;
    aj::InstrumentModel model = aj::InstrumentModel::AlphaJuno2;
    void setModel (aj::InstrumentModel m);
    void setMidiChannel (int ch);
    int  midiChannel() const                          { return hardware.getChannel(); }
    std::atomic<Routing> routing { Routing::Hardware };
    bool autoSyncOnLoad = false;
    bool acceptHardwareEdits = true;
    bool forwardHardwareNotes = false;
    std::atomic<bool> liveTransmit { true };          // false = manual sync: edits sent only on "Send"
    double zoom = 1.0;

    void sendCurrentPatch();                          // APR (without name: the form the unit receives)
    void synchronizeHardware()                        { sendCurrentPatch(); }
    void synchronizeSoftware (int programNumber);     // program change -> unit transmits APR (needs EXCL on)
    juce::StringArray compareHardwareAndSoftware() const;
    SyncState syncState() const                       { return sync.load(); }
    bool hasHardwarePatch() const                     { return hardwarePatch.has_value(); }
    void sendProgramChange (int program);
    void sendAllNotesOff();
    void sendPolyOn();
    void sendMonoOn();                                // CC 126 m=1: JU-2 MONO / CHORD MEMORY on
    void sendLocal (bool on);

    // bank transfers
    aj::HandshakeSession handshake;
    std::vector<aj::Patch> lastReceivedBank;          // from BLD or handshake
    int bulkBlocksReceived = 0;
    void setBankForHardwareLoad (const std::vector<aj::Patch>& bank64);
    aj::Bytes exportBankAsBulk (const std::vector<aj::Patch>& bank64) const;
    int  importReceivedBankToUser();

    // MIDI learn --------------------------------------------------------------------------
    juce::StringArray learnableParameters() const     { return learnable; }
    void startMidiLearn (const juce::String& paramId);
    void clearMidiLearn (const juce::String& paramId);
    int  ccForParameter (const juce::String& paramId) const;
    juce::String learningParameter() const;
    juce::var midiMapToVar() const;
    void midiMapFromVar (const juce::var& v);

    // arpeggiator --------------------------------------------------------------------------
    ajarp::AlphaJunoArpeggiator arp;
    ajarp::PatternManager patterns;
    ajarp::Settings arpExtras() const;                // non-automatable settings
    void setArpExtras (const ajarp::Settings& s);
    void pushPatternToEngine();
    void selectPattern (int index);
    ajarp::TapTempo tapTempo;
    void tap();
    ajarp::AlphaJunoArpeggiator::RecordMode recordMode = ajarp::AlphaJunoArpeggiator::RecordMode::Off;
    bool overdub = true;
    void setRecordMode (ajarp::AlphaJunoArpeggiator::RecordMode m, bool overdub);

    std::function<void()> onPatchChanged;             // message thread, for the editor
    std::function<void (const juce::String&)> onStatusMessage;
    void status (const juce::String& s)               { if (onStatusMessage) onStatusMessage (s); }

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void timerCallback() override;
    void handleSysEx (const aj::Bytes& msg);
    ajarp::Settings buildArpSettings() const;
    void notifyPatchChanged()                         { if (onPatchChanged) onPatchChanged(); }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::array<juce::RangedAudioParameter*, aj::NUM_TONE_PARAMS> toneParams {};
    std::map<juce::String, int> toneIndex;
    std::atomic<int> suppressHardwareEcho { 0 };      // >0 while applying values that must not be re-sent
    std::optional<aj::Patch> hardwarePatch;
    std::atomic<SyncState> sync { SyncState::Unknown };
    std::array<int, aj::NUM_TONE_PARAMS> gestureCount {};

    // performance controls changed (possibly on the audio thread): sent from the timer
    std::atomic<bool> perfDirty[5] {};
    const juce::String perfIds[5] { ids::portamento, ids::portaTime, ids::hold, ids::modWheel, ids::volume };

    // MIDI learn
    juce::StringArray learnable;
    std::array<std::atomic<int>, 128> ccMap;          // index into `learnable`, -1 = none
    std::atomic<int> learnTarget { -1 };
    std::atomic<int> learnedCc { -1 };

    // arpeggiator
    mutable juce::SpinLock extrasLock;
    ajarp::Settings extras;
    ajarp::MidiOutBuffer arpOut;
    ajarp::MidiOut arpIn[1024];
    double sampleRate = 44100.0;
    int lastPatternParam = -1;
    bool wasBypassed = false;
    std::atomic<bool> needsAllNotesOff { false };
    bool pendingAutoSync = false;
    aj::Patch abCache;
    std::vector<juce::RangedAudioParameter*> learnParams;
    ajarp::Settings audioExtras;
    std::array<std::atomic<float>*, 10> arpRaw {};
};
