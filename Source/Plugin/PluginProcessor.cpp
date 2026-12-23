#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace aj;

namespace
{
    juce::ParameterID pid (const juce::String& s) { return juce::ParameterID { s, 1 }; }

    juce::StringArray toStringArray (const std::vector<std::string>& v)
    {
        juce::StringArray a;
        for (auto& s : v) a.add (s);
        return a;
    }

    double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
}

// ======================================================================================
juce::AudioProcessorValueTreeState::ParameterLayout AlphaJunoProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto init = Patch::initPatch();

    auto tone = std::make_unique<juce::AudioProcessorParameterGroup> ("tone", "Tone", "|");
    for (auto& d : aj::toneParams())
    {
        if (d.id == CHORUS_SWITCH)
            tone->addChild (std::make_unique<juce::AudioParameterBool> (pid (d.key), d.name, init.get (d.id) != 0));
        else if (! d.valueLabels.empty())
            tone->addChild (std::make_unique<juce::AudioParameterChoice> (pid (d.key), d.name, toStringArray (d.valueLabels), init.get (d.id)));
        else
            tone->addChild (std::make_unique<juce::AudioParameterInt> (pid (d.key), d.name, d.minValue, d.maxValue, init.get (d.id)));
    }
    layout.add (std::move (tone));

    auto perf = std::make_unique<juce::AudioProcessorParameterGroup> ("performance", "Performance", "|");
    perf->addChild (std::make_unique<juce::AudioParameterBool> (pid (ids::portamento), "Portamento", false));
    perf->addChild (std::make_unique<juce::AudioParameterInt>  (pid (ids::portaTime), "Portamento Time", 0, 127, 0));
    perf->addChild (std::make_unique<juce::AudioParameterBool> (pid (ids::hold), "Hold", false));
    perf->addChild (std::make_unique<juce::AudioParameterInt>  (pid (ids::modWheel), "Modulation", 0, 127, 0));
    perf->addChild (std::make_unique<juce::AudioParameterInt>  (pid (ids::volume), "Main Volume", 0, 127, 127));
    layout.add (std::move (perf));

    juce::StringArray modes, divs;
    for (int i = 0; i < (int) ajarp::Mode::NumModes; ++i) modes.add (ajarp::modeName ((ajarp::Mode) i));
    for (int i = 0; i < (int) ajarp::Division::NumDivisions; ++i) divs.add (ajarp::divisionName ((ajarp::Division) i));

    auto arp = std::make_unique<juce::AudioProcessorParameterGroup> ("arp", "Arpeggiator", "|");
    arp->addChild (std::make_unique<juce::AudioParameterBool>   (pid (ids::arpOn), "Arp On", false));
    arp->addChild (std::make_unique<juce::AudioParameterChoice> (pid (ids::arpMode), "Arp Mode", modes, 0));
    arp->addChild (std::make_unique<juce::AudioParameterChoice> (pid (ids::arpDivision), "Arp Division", divs, (int) ajarp::Division::D1_16));
    arp->addChild (std::make_unique<juce::AudioParameterInt>    (pid (ids::arpOctaves), "Arp Octaves", 1, 5, 1));
    arp->addChild (std::make_unique<juce::AudioParameterFloat>  (pid (ids::arpGate), "Arp Gate",
                        juce::NormalisableRange<float> (1.0f, 200.0f, 1.0f), 50.0f,
                        juce::AudioParameterFloatAttributes().withLabel ("%")));
    arp->addChild (std::make_unique<juce::AudioParameterFloat>  (pid (ids::arpSwing), "Arp Swing",
                        juce::NormalisableRange<float> (50.0f, 75.0f, 0.5f), 50.0f,
                        juce::AudioParameterFloatAttributes().withLabel ("%")));
    arp->addChild (std::make_unique<juce::AudioParameterInt>    (pid (ids::arpVelocity), "Arp Velocity", 1, 127, 100));
    arp->addChild (std::make_unique<juce::AudioParameterBool>   (pid (ids::arpHold), "Arp Hold", false));
    arp->addChild (std::make_unique<juce::AudioParameterBool>   (pid (ids::arpLatch), "Arp Latch", false));
    arp->addChild (std::make_unique<juce::AudioParameterInt>    (pid (ids::arpPattern), "Arp Pattern", 0, 999, 0));
    arp->addChild (std::make_unique<juce::AudioParameterInt>    (pid (ids::arpLength), "Arp Pattern Length", 1, ajarp::kMaxSteps, 16));
    layout.add (std::move (arp));
    return layout;
}

// ======================================================================================
AlphaJunoProcessor::AlphaJunoProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto& d : aj::toneParams())
    {
        toneParams[(size_t) d.id] = apvts.getParameter (d.key);
        jassert (toneParams[(size_t) d.id] != nullptr);
        toneIndex[d.key] = d.id;
        apvts.addParameterListener (d.key, this);
        learnable.add (d.key);
    }
    for (auto& p : perfIds)
    {
        apvts.addParameterListener (p, this);
        learnable.add (p);
    }
    for (auto& p : { ids::arpOn, ids::arpMode, ids::arpDivision, ids::arpOctaves, ids::arpGate, ids::arpSwing,
                     ids::arpVelocity, ids::arpHold, ids::arpLatch, ids::arpLength })
        learnable.add (p);
    for (auto& id : learnable) learnParams.push_back (apvts.getParameter (id));
    {
        const juce::String arpIds[] { ids::arpOn, ids::arpMode, ids::arpDivision, ids::arpOctaves, ids::arpGate,
                                      ids::arpSwing, ids::arpVelocity, ids::arpHold, ids::arpLatch, ids::arpLength };
        for (size_t i = 0; i < arpRaw.size(); ++i) arpRaw[i] = apvts.getRawParameterValue (arpIds[i]);
    }
    for (auto& c : ccMap) c.store (-1);

    extras.clock = ajarp::ClockSource::Host;
    audioExtras = extras;

    // library
    library.loadFactoryPresets (makeFactoryPresets());
    const auto folder = userDataFolder();
    library.loadUserLibrary (folder.getChildFile ("UserLibrary.json").getFullPathName().toStdString());
    library.scanPresetFolder (folder.getChildFile ("Presets").getFullPathName().toStdString());
    patterns.loadUserPatterns (folder.getChildFile ("ArpUserPatterns.json").getFullPathName().toStdString());
    pushPatternToEngine();

    hardware.onConnectionChanged = [this]
    {
        needsAllNotesOff = true;   // input/output vanished or came back: no stuck notes
        status ("MIDI connection: " + hardware.statusText());
    };

    abCache = currentPatch();
    ab.storeActive (abCache);
    startTimerHz (30);
}

AlphaJunoProcessor::~AlphaJunoProcessor()
{
    stopTimer();
    saveLibrary();
    hardware.send (AlphaJunoProtocol::allNotesOff (midiChannel()), "All Notes Off");
}

// ======================================================================================
bool AlphaJunoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void AlphaJunoProcessor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    arp.prepare (sr, block);
}

void AlphaJunoProcessor::releaseResources()
{
    needsAllNotesOff = true;
    hardware.send (AlphaJunoProtocol::allNotesOff (midiChannel()), "All Notes Off");
}

ajarp::Settings AlphaJunoProcessor::buildArpSettings() const
{
    ajarp::Settings s = audioExtras;
    auto raw = [this] (int i) { return arpRaw[(size_t) i]->load(); };
    s.enabled = raw (0) > 0.5f;
    s.mode = (ajarp::Mode) juce::jlimit (0, (int) ajarp::Mode::NumModes - 1, (int) raw (1));
    s.division = (ajarp::Division) juce::jlimit (0, (int) ajarp::Division::NumDivisions - 1, (int) raw (2));
    s.octaves = (int) raw (3);
    s.gate = raw (4) / 100.0f;
    s.swing = raw (5) / 100.0f;
    s.velocity = (int) raw (6);
    s.hold = raw (7) > 0.5f;
    s.latch = raw (8) > 0.5f;
    s.patternLength = (int) raw (9);
    s.outputChannel = hardware.getChannel();
    return s;
}

void AlphaJunoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();               // no audio: the Alpha Juno is the instrument
    wasBypassed = false;
    const int numSamples = buffer.getNumSamples();
    const double blockStartMs = nowMs();

    {
        const juce::SpinLock::ScopedTryLockType tl (extrasLock);
        if (tl.isLocked()) audioExtras = extras;
    }
    const auto settings = buildArpSettings();
    arp.applySettingsNow (settings);

    // ---- transport ---------------------------------------------------------------------
    ajarp::TransportInfo tr;
    if (settings.clock == ajarp::ClockSource::MidiClock)
        tr = hardware.midiClockTransport (blockStartMs);
    else if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            tr.playing = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) { tr.ppq = *ppq; tr.hasPosition = true; }
            if (auto bpm = pos->getBpm()) tr.bpm = *bpm;
        }

    // ---- input: DAW MIDI + hardware keyboard -------------------------------------------
    int numIn = 0;
    auto handleLearn = [this] (const ajarp::MidiOut& m) -> bool
    {
        if ((m.data[0] & 0xf0) != 0xB0) return false;
        const int cc = m.data[1] & 127;
        const int target = learnTarget.load();
        if (target >= 0)
        {
            for (auto& c : ccMap) if (c.load() == target) c.store (-1);
            ccMap[(size_t) cc].store (target);
            learnedCc.store (cc);
            learnTarget.store (-1);
            return true;
        }
        const int mapped = ccMap[(size_t) cc].load();
        if (mapped >= 0 && mapped < (int) learnParams.size())
        {
            learnParams[(size_t) mapped]->setValueNotifyingHost (m.data[2] / 127.0f);
            return true; // consumed: controls the editor, not sent to the synthesizer
        }
        return false;
    };

    for (const auto meta : midi)
    {
        // raw bytes only: constructing MidiMessage objects could allocate on the audio thread
        if (meta.numBytes < 1 || meta.numBytes > 3 || meta.data[0] == 0xF0 || numIn >= 1024) continue;
        ajarp::MidiOut o;
        o.sampleOffset = juce::jlimit (0, juce::jmax (0, numSamples - 1), meta.samplePosition);
        o.size = (uint8_t) meta.numBytes;
        for (int i = 0; i < o.size; ++i) o.data[i] = meta.data[i];
        if ((o.data[0] & 0xf0) >= 0x80 && (o.data[0] & 0xf0) <= 0xE0 && ! handleLearn (o))
            arpIn[numIn++] = o;
    }
    {
        ajarp::MidiOut hw[256];
        const int n = hardware.popReceivedShort (hw, 256);
        for (int i = 0; i < n && numIn < 1024; ++i)
            if (! handleLearn (hw[i])) arpIn[numIn++] = hw[i];
    }
    // input sorted by offset (stable insertion sort; hardware events have offset 0)
    for (int i = 1; i < numIn; ++i)
    {
        const auto m = arpIn[i];
        int j = i;
        while (j > 0 && arpIn[j - 1].sampleOffset > m.sampleOffset) { arpIn[j] = arpIn[j - 1]; --j; }
        arpIn[j] = m;
    }

    // ---- arpeggiator / pass-through -----------------------------------------------------
    arpOut.clear();
    if (needsAllNotesOff.exchange (false))
        arp.flushAll (arpOut, 0);
    arp.process (arpIn, numIn, numSamples, tr, arpOut);

    // ---- output routing -----------------------------------------------------------------
    midi.clear();
    const double latencyMs = 1000.0 * numSamples / sampleRate; // schedule one block ahead: sample-accurate spacing
    const auto route = routing.load();
    for (int i = 0; i < arpOut.count; ++i)
    {
        const auto& e = arpOut.events[i];
        if (route != Routing::Daw)
            hardware.sendTimed (e.data, e.size, blockStartMs + latencyMs + 1000.0 * e.sampleOffset / sampleRate);
        if (route != Routing::Hardware)
            midi.addEvent (e.data, e.size, e.sampleOffset);
    }
}

void AlphaJunoProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    midi.clear();
    if (! wasBypassed)
    {
        arpOut.clear();
        arp.flushAll (arpOut, 0);
        for (int i = 0; i < arpOut.count; ++i)
        {
            const auto& e = arpOut.events[i];
            if (routing != Routing::Daw) hardware.sendTimed (e.data, e.size, nowMs());
            if (routing != Routing::Hardware) midi.addEvent (e.data, e.size, 0);
        }
        wasBypassed = true;
    }
}

// ======================================================================================
// Patch model
Patch AlphaJunoProcessor::currentPatch() const
{
    Patch p;
    for (int id = 0; id < NUM_TONE_PARAMS; ++id) p.set (id, getToneValue (id));
    p.name = sanitiseToneName (currentName.toStdString());
    return p;
}

int AlphaJunoProcessor::getToneValue (int id) const
{
    return (int) std::lround (apvts.getRawParameterValue (paramDef (id).key)->load());
}

void AlphaJunoProcessor::setToneValue (int id, int value)
{
    auto* p = toneParams[(size_t) id];
    value = clampParam (id, value);
    if (getToneValue (id) == value) return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
    p->endChangeGesture();
}

void AlphaJunoProcessor::beginGesture (int id)
{
    if (id < 0 || id >= NUM_TONE_PARAMS) return;
    if (gestureCount[(size_t) id]++ == 0)
        undo.push (currentPatch(), paramDef (id).name, paramDef (id).key);
}

void AlphaJunoProcessor::endGesture (int id)
{
    if (id < 0 || id >= NUM_TONE_PARAMS) return;
    if (gestureCount[(size_t) id] > 0 && --gestureCount[(size_t) id] == 0)
        undo.endGesture();
}

void AlphaJunoProcessor::setPatchName (const juce::String& n)
{
    currentName = juce::String (sanitiseToneName (n.toStdString())).trimEnd();
    notifyPatchChanged();
}

void AlphaJunoProcessor::applyPatch (const Patch& p, const juce::String& desc, bool sendToHardware, bool recordUndo)
{
    if (recordUndo) undo.push (currentPatch(), desc.toStdString());
    ++suppressHardwareEcho;
    for (int id = 0; id < NUM_TONE_PARAMS; ++id)
    {
        auto* prm = toneParams[(size_t) id];
        const float norm = prm->convertTo0to1 ((float) p.get (id));
        if (std::abs (prm->getValue() - norm) > 1e-6f)
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (norm);
            prm->endChangeGesture();
        }
    }
    --suppressHardwareEcho;
    currentName = juce::String (p.name).trimEnd();
    if (sendToHardware) sendCurrentPatch();
    notifyPatchChanged();
}

void AlphaJunoProcessor::parameterChanged (const juce::String& id, float value)
{
    auto it = toneIndex.find (id);
    if (it != toneIndex.end())
    {
        if (suppressHardwareEcho.load() > 0) return;
        sync.store (SyncState::SoftwareChanged);
        if (! liveTransmit.load()) return;
        hardware.markParameterDirty (it->second, (int) std::lround (value));
        sync.store (SyncState::SoftwareChanged);
        return;
    }
    for (int i = 0; i < 5; ++i)
        if (id == perfIds[i]) perfDirty[i] = true;
}

// ======================================================================================
void AlphaJunoProcessor::performUndo()
{
    if (auto p = undo.undo (currentPatch())) applyPatch (*p, {}, true, false);
}

void AlphaJunoProcessor::performRedo()
{
    if (auto p = undo.redo (currentPatch())) applyPatch (*p, {}, true, false);
}

void AlphaJunoProcessor::selectAB (ABCompare::Slot s)
{
    ab.storeActive (currentPatch());
    const Patch p = ab.select (s);
    applyPatch (p, "A/B", true, true);
    abCache = p;
}

void AlphaJunoProcessor::randomize (Randomizer::Target t, Randomizer::Intensity i)
{
    auto p = randomizer.randomize (currentPatch(), t, i);
    applyPatch (p, "Randomize", true, true);
}

// ======================================================================================
// Library
juce::File AlphaJunoProcessor::userDataFolder() const
{
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
#if JUCE_MAC
                 .getChildFile ("Application Support")
#endif
                 .getChildFile ("AlphaJunoEditor");
    f.createDirectory();
    return f;
}

void AlphaJunoProcessor::saveLibrary()
{
    const auto folder = userDataFolder();
    library.saveUserLibrary (folder.getChildFile ("UserLibrary.json").getFullPathName().toStdString());
    patterns.saveUserPatterns (folder.getChildFile ("ArpUserPatterns.json").getFullPathName().toStdString());
}

void AlphaJunoProcessor::loadPreset (PresetLibrary::Bank bank, int slot)
{
    if (auto* p = library.get (bank, slot))
    {
        applyPatch (p->patch, "Load " + juce::String (p->patch.name).trimEnd(), true, true);
        loadedPreset = { bank, slot };
        library.markUsed (bank, slot, juce::Time::currentTimeMillis() / 1000);
        status ("Loaded " + juce::String (p->patch.name).trimEnd());
    }
}

int AlphaJunoProcessor::saveCurrentAsUserPreset (const juce::String& category, int slot)
{
    Preset p;
    p.patch = currentPatch();
    p.category = category.toStdString();
    p.model = model;
    p.created = p.modified = Preset::nowIso();
    p.originalSysex = AlphaJunoProtocol::buildAPR (midiChannel(), p.patch, true);
    const int s = library.saveToUser (p, slot);
    if (s >= 0)
    {
        loadedPreset = { PresetLibrary::Bank::User, s };
        saveLibrary();
        status ("Saved to user slot " + juce::String (s + 1));
    }
    else
        status ("User bank is full");
    return s;
}

// ======================================================================================
// Hardware
void AlphaJunoProcessor::setModel (InstrumentModel m)
{
    model = m;
    // All three models share the tone layer (format type 0x23, level 1): APR, IPR, BLD.
    hardware.setSysExEnabled (true);
    if (m == InstrumentModel::MKS50)
        status ("MKS-50: tone parameters via the shared tone layer (level 1). Patch and chord memory "
                "data are shown in the monitor but not edited. Program change selects PATCHES on the MKS-50.");
}

void AlphaJunoProcessor::setMidiChannel (int ch)
{
    hardware.setChannel (ch);
    handshake.setChannel (ch);
}

void AlphaJunoProcessor::sendCurrentPatch()
{
    if (! hardware.hasOutput()) { status ("No MIDI output selected"); return; }
    hardware.clearDirtyParameters();
    const auto p = currentPatch();
    hardware.send (AlphaJunoProtocol::buildAPR (midiChannel(), p, false), "APR current patch");
    hardwarePatch = p;
    sync.store (SyncState::InSync);
}

void AlphaJunoProcessor::synchronizeSoftware (int program)
{
    sendProgramChange (program);
    status ("Program change sent. With MIDI EXCL on, the Alpha Juno transmits the tone (APR). "
            "If nothing arrives, select the tone on the instrument's panel.");
}

void AlphaJunoProcessor::sendProgramChange (int program)
{
    hardware.send (AlphaJunoProtocol::programChange (midiChannel(), program), "Program Change");
}

void AlphaJunoProcessor::sendAllNotesOff()
{
    needsAllNotesOff = true;
    arp.requestAllNotesOff();
    hardware.send (AlphaJunoProtocol::allNotesOff (midiChannel()), "All Notes Off");
}

void AlphaJunoProcessor::sendPolyOn()           { hardware.send (AlphaJunoProtocol::polyOn (midiChannel()), "Poly On"); }
void AlphaJunoProcessor::sendMonoOn()           { hardware.send (AlphaJunoProtocol::monoOn (midiChannel()), "Mono On"); }
void AlphaJunoProcessor::sendLocal (bool on)    { hardware.send (AlphaJunoProtocol::localControl (midiChannel(), on), "Local"); }

juce::StringArray AlphaJunoProcessor::compareHardwareAndSoftware() const
{
    juce::StringArray out;
    if (! hardwarePatch)
    {
        out.add ("Hardware state unknown: no tone has been received from or sent to the instrument yet.");
        return out;
    }
    const auto sw = currentPatch();
    for (int id = 0; id < NUM_TONE_PARAMS; ++id)
        if (sw.get (id) != hardwarePatch->get (id))
            out.add (juce::String (paramDef (id).name) + ": software " + formatValue (id, sw.get (id))
                     + "  /  hardware " + formatValue (id, hardwarePatch->get (id)));
    if (out.isEmpty()) out.add ("Software and last known hardware state are identical.");
    return out;
}

void AlphaJunoProcessor::setBankForHardwareLoad (const std::vector<Patch>& bank64)
{
    handshake.setBankToSend (bank64);
}

Bytes AlphaJunoProcessor::exportBankAsBulk (const std::vector<Patch>& bank64) const
{
    return syx::exportAsBulkBank (bank64, midiChannel());
}

int AlphaJunoProcessor::importReceivedBankToUser()
{
    int n = 0;
    for (auto& t : lastReceivedBank)
    {
        Preset p;
        p.patch = t;
        p.tags = { "Hardware" };
        p.model = model;
        if (library.saveToUser (p) < 0) break;
        ++n;
    }
    saveLibrary();
    return n;
}

void AlphaJunoProcessor::handleSysEx (const Bytes& msg)
{
    const auto m = AlphaJunoProtocol::decode (msg);
    using T = DecodedMessage::Type;
    switch (m.type)
    {
        case T::AllParameters:
        {
            Patch p = m.patch;
            if (! m.hasName) p.name = currentPatch().name;
            hardwarePatch = p;
            if (acceptHardwareEdits)
            {
                applyPatch (p, "Tone from hardware", false, true);
                sync.store (SyncState::InSync);
                status ("Tone received from hardware: " + juce::String (p.name).trimEnd());
            }
            else
                sync.store (SyncState::HardwareChanged);
            break;
        }
        case T::IndividualParameters:
        {
            if (! hardwarePatch) hardwarePatch = currentPatch();
            for (auto& [id, v] : m.parameters) hardwarePatch->set (id, v);
            if (acceptHardwareEdits)
            {
                ++suppressHardwareEcho;
                for (auto& [id, v] : m.parameters)
                {
                    auto* prm = toneParams[(size_t) id];
                    prm->beginChangeGesture();
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v));
                    prm->endChangeGesture();
                }
                --suppressHardwareEcho;
                notifyPatchChanged();
            }
            else
                sync.store (SyncState::HardwareChanged);
            break;
        }
        case T::BulkDump:
        {
            if (lastReceivedBank.size() != 64 || m.program == 0) { lastReceivedBank.assign (64, Patch::initPatch()); bulkBlocksReceived = 0; }
            for (size_t i = 0; i < m.tones.size() && m.program + (int) i < 64; ++i)
                lastReceivedBank[(size_t) m.program + i] = m.tones[i];
            if (++bulkBlocksReceived >= sysex::kBlocksPerBank)
                status ("Bulk dump received: 64 tones. Use SYNC > Import received bank.");
            break;
        }
        case T::HandshakeWSF: case T::HandshakeRQF: case T::HandshakeDAT: case T::HandshakeACK:
        case T::HandshakeEOF: case T::HandshakeERR: case T::HandshakeRJC:
        {
            for (auto& reply : handshake.handle (m)) hardware.send (reply, "Handshake");
            if (handshake.state() == HandshakeSession::State::Done)
            {
                if (! handshake.receivedTones().empty())
                {
                    lastReceivedBank = handshake.receivedTones();
                    status ("Handshake dump received: " + juce::String ((int) lastReceivedBank.size()) + " tones");
                }
                else status ("Bank sent to hardware");
            }
            else if (handshake.state() == HandshakeSession::State::Failed)
                status ("Handshake failed: " + juce::String (handshake.lastError()));
            break;
        }
        case T::Mks50PatchOrChord:  // shown in the MIDI monitor; patch/chord editing is not implemented
        case T::ToneModify:
        case T::Unknown:
            break;
    }
}

// ======================================================================================
// MIDI learn
void AlphaJunoProcessor::startMidiLearn (const juce::String& id)
{
    learnTarget.store (learnable.indexOf (id));
    status ("MIDI Learn: move a controller for " + id);
}

void AlphaJunoProcessor::clearMidiLearn (const juce::String& id)
{
    const int idx = learnable.indexOf (id);
    for (auto& c : ccMap) if (c.load() == idx) c.store (-1);
}

int AlphaJunoProcessor::ccForParameter (const juce::String& id) const
{
    const int idx = learnable.indexOf (id);
    if (idx < 0) return -1;
    for (int cc = 0; cc < 128; ++cc) if (ccMap[(size_t) cc].load() == idx) return cc;
    return -1;
}

juce::String AlphaJunoProcessor::learningParameter() const
{
    const int t = learnTarget.load();
    return t >= 0 ? learnable[t] : juce::String();
}

juce::var AlphaJunoProcessor::midiMapToVar() const
{
    auto* o = new juce::DynamicObject();
    for (int cc = 0; cc < 128; ++cc)
    {
        const int idx = ccMap[(size_t) cc].load();
        if (idx >= 0) o->setProperty (juce::String (cc), learnable[idx]);
    }
    return juce::var (o);
}

void AlphaJunoProcessor::midiMapFromVar (const juce::var& v)
{
    for (auto& c : ccMap) c.store (-1);
    if (auto* o = v.getDynamicObject())
        for (auto& prop : o->getProperties())
        {
            const int cc = prop.name.toString().getIntValue();
            const int idx = learnable.indexOf (prop.value.toString());
            if (cc >= 0 && cc < 128 && idx >= 0) ccMap[(size_t) cc].store (idx);
        }
}

// ======================================================================================
// Arpeggiator
ajarp::Settings AlphaJunoProcessor::arpExtras() const
{
    const juce::SpinLock::ScopedLockType sl (extrasLock);
    return extras;
}

void AlphaJunoProcessor::setArpExtras (const ajarp::Settings& s)
{
    const juce::SpinLock::ScopedLockType sl (extrasLock);
    extras = s;
}

void AlphaJunoProcessor::pushPatternToEngine()
{
    arp.setPattern (patterns.working());
    std::vector<ajarp::Pattern> chain;
    for (int i : patterns.chain) if (i >= 0 && i < patterns.size()) chain.push_back (patterns.get (i));
    arp.setChain (chain);
}

void AlphaJunoProcessor::selectPattern (int index)
{
    patterns.select (index);
    const auto& p = patterns.working();
    auto setParam = [this] (const juce::String& id, float v)
    {
        if (auto* prm = apvts.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            prm->endChangeGesture();
        }
    };
    lastPatternParam = index;
    setParam (ids::arpPattern, (float) index);
    setParam (ids::arpLength, (float) p.length);
    setParam (ids::arpMode, (float) (int) p.mode);
    setParam (ids::arpDivision, (float) (int) p.division);
    setParam (ids::arpOctaves, (float) p.octaves);
    setParam (ids::arpSwing, p.swing * 100.0f);
    needsAllNotesOff = true;  // pattern change: end sounding notes cleanly
    pushPatternToEngine();
}

void AlphaJunoProcessor::tap()
{
    const double bpm = tapTempo.tap (nowMs() * 0.001);
    if (bpm > 0)
    {
        auto e = arpExtras();
        e.internalBpm = bpm;
        setArpExtras (e);
    }
}

void AlphaJunoProcessor::setRecordMode (ajarp::AlphaJunoArpeggiator::RecordMode m, bool od)
{
    recordMode = m;
    overdub = od;
    if (m != ajarp::AlphaJunoArpeggiator::RecordMode::Off && ! od)
    {
        patterns.beginEdit ("Record");
        for (auto& s : patterns.editable().steps) s.on = false;
        pushPatternToEngine();
    }
    arp.setRecordMode (m, od);
}

// ======================================================================================
void AlphaJunoProcessor::timerCallback()
{
    for (auto& m : hardware.popReceivedSysEx()) handleSysEx (m);

    for (auto& r : handshake.tick (nowMs())) hardware.send (r, "Handshake");

    // performance controls -> channel messages the JU-2 recognises
    const int ch = midiChannel();
    auto raw = [this] (const juce::String& id) { return (int) std::lround (apvts.getRawParameterValue (id)->load()); };
    if (perfDirty[0].exchange (false)) hardware.send (AlphaJunoProtocol::portamento (ch, raw (ids::portamento) != 0), "Portamento");
    if (perfDirty[1].exchange (false)) hardware.send (AlphaJunoProtocol::portamentoTime (ch, raw (ids::portaTime)), "Portamento Time");
    if (perfDirty[2].exchange (false)) hardware.send (AlphaJunoProtocol::hold (ch, raw (ids::hold) != 0), "Hold");
    if (perfDirty[3].exchange (false)) hardware.send (AlphaJunoProtocol::modulation (ch, raw (ids::modWheel)), "Modulation");
    if (perfDirty[4].exchange (false)) hardware.send (AlphaJunoProtocol::mainVolume (ch, raw (ids::volume)), "Volume");

    // MIDI learn finished?
    const int learned = learnedCc.exchange (-1);
    if (learned >= 0) status ("MIDI Learn: CC " + juce::String (learned) + " assigned");

    // notes recorded into the step sequencer
    ajarp::RecordedNote rec[64];
    const int n = arp.popRecorded (rec, 64);
    if (n > 0)
    {
        patterns.beginEdit ("Record");
        auto& p = patterns.editable();
        const int root = arpExtras().rootNote;
        for (int i = 0; i < n; ++i)
        {
            auto& s = p.steps[(size_t) juce::jlimit (0, ajarp::kMaxSteps - 1, rec[i].step)];
            s.on = true;
            s.note = juce::jlimit (-48, 48, rec[i].note - root);
            s.velocity = juce::jlimit (1, 127, rec[i].velocity * 100 / 127);
        }
        pushPatternToEngine();
    }

    // automation of the pattern selector
    const int patParam = raw (ids::arpPattern);
    if (patParam != lastPatternParam && patParam < patterns.size())
    {
        lastPatternParam = patParam;
        if (patParam != patterns.current()) selectPattern (patParam);
    }

    // keep the active A/B slot up to date with edits
    const auto cur = currentPatch();
    if (cur != abCache) { ab.storeActive (cur); abCache = cur; }

    if (pendingAutoSync && hardware.hasOutput())
    {
        pendingAutoSync = false;
        sendCurrentPatch();
        status ("Patch sent to hardware (automatic sync on load)");
    }
}

// ======================================================================================
// State
void AlphaJunoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree root ("AlphaJunoEditorState");
    root.setProperty ("version", 1, nullptr);
    root.appendChild (apvts.copyState(), nullptr);
    root.setProperty ("patchName", currentName, nullptr);
    root.setProperty ("midiIn", hardware.inputId(), nullptr);
    root.setProperty ("midiOut", hardware.outputId(), nullptr);
    root.setProperty ("channel", midiChannel(), nullptr);
    root.setProperty ("model", (int) model, nullptr);
    root.setProperty ("routing", (int) routing.load(), nullptr);
    root.setProperty ("autoSync", autoSyncOnLoad, nullptr);
    root.setProperty ("acceptHw", acceptHardwareEdits, nullptr);
    root.setProperty ("forwardHwNotes", forwardHardwareNotes, nullptr);
    root.setProperty ("zoom", zoom, nullptr);
    root.setProperty ("liveTransmit", liveTransmit.load(), nullptr);
    root.setProperty ("arpExtras", juce::String (ajarp::settingsToJson (arpExtras()).dump (0)), nullptr);
    root.setProperty ("arpPatternData", juce::String (ajarp::patternToJson (patterns.working()).dump (0)), nullptr);
    root.setProperty ("arpPatternIndex", patterns.current(), nullptr);
    juce::StringArray chain;
    for (int i : patterns.chain) chain.add (juce::String (i));
    root.setProperty ("arpChain", chain.joinIntoString (","), nullptr);
    root.setProperty ("midiMap", juce::JSON::toString (midiMapToVar(), true), nullptr);
    root.setProperty ("slotA", juce::String (syx::toHex (AlphaJunoProtocol::buildAPR (0, ab.get (ABCompare::Slot::A), true))), nullptr);
    root.setProperty ("abActive", ab.active() == ABCompare::Slot::A ? 0 : 1, nullptr);
    root.setProperty ("slotB", juce::String (syx::toHex (AlphaJunoProtocol::buildAPR (0, ab.get (ABCompare::Slot::B), true))), nullptr);
    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, dest);
}

void AlphaJunoProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml) return;
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("AlphaJunoEditorState")) return;

    ++suppressHardwareEcho; // restoring software state must not spray IPR messages
    if (auto params = root.getChildWithName (apvts.state.getType()); params.isValid())
        apvts.replaceState (params);
    --suppressHardwareEcho;
    hardware.clearDirtyParameters();

    currentName = root.getProperty ("patchName", "INIT TONE").toString();
    setMidiChannel ((int) root.getProperty ("channel", 0));
    setModel ((InstrumentModel) (int) root.getProperty ("model", (int) InstrumentModel::AlphaJuno2));
    routing.store ((Routing) (int) root.getProperty ("routing", 0));
    autoSyncOnLoad = (bool) root.getProperty ("autoSync", false);
    acceptHardwareEdits = (bool) root.getProperty ("acceptHw", true);
    forwardHardwareNotes = (bool) root.getProperty ("forwardHwNotes", false);
    hardware.setForwardHardwareNotes (forwardHardwareNotes);
    zoom = (double) root.getProperty ("zoom", 1.0);
    liveTransmit = (bool) root.getProperty ("liveTransmit", true);

    const auto in = root.getProperty ("midiIn").toString();
    const auto out = root.getProperty ("midiOut").toString();
    if (in.isNotEmpty()) hardware.openInput (in);
    if (out.isNotEmpty()) hardware.openOutput (out);

    setArpExtras (ajarp::settingsFromJson (json::Value::parse (root.getProperty ("arpExtras").toString().toStdString())));
    const int patIndex = (int) root.getProperty ("arpPatternIndex", 0);
    patterns.select (patIndex);
    lastPatternParam = patIndex;
    const auto patData = root.getProperty ("arpPatternData").toString();
    if (patData.isNotEmpty())
        patterns.editable() = ajarp::patternFromJson (json::Value::parse (patData.toStdString()));
    patterns.chain.clear();
    for (auto& s : juce::StringArray::fromTokens (root.getProperty ("arpChain").toString(), ",", ""))
        if (s.isNotEmpty()) patterns.chain.push_back (s.getIntValue());
    pushPatternToEngine();

    midiMapFromVar (juce::JSON::parse (root.getProperty ("midiMap").toString()));

    auto loadSlot = [this] (const juce::String& hex) -> std::optional<Patch>
    {
        auto m = AlphaJunoProtocol::decode (syx::fromHex (hex.toStdString()));
        if (m.type == DecodedMessage::Type::AllParameters) return m.patch;
        return std::nullopt;
    };
    if (auto a = loadSlot (root.getProperty ("slotA").toString())) { ab.select (ABCompare::Slot::A); ab.storeActive (*a); }
    if (auto b = loadSlot (root.getProperty ("slotB").toString())) { ab.select (ABCompare::Slot::B); ab.storeActive (*b); }
    ab.select ((int) root.getProperty ("abActive", 0) == 1 ? ABCompare::Slot::B : ABCompare::Slot::A);
    ab.storeActive (currentPatch());
    abCache = currentPatch();

    sync.store (SyncState::Unknown);       // the DAW cannot restore external hardware
    pendingAutoSync = autoSyncOnLoad;
    notifyPatchChanged();
}

// ======================================================================================
juce::AudioProcessorEditor* AlphaJunoProcessor::createEditor()
{
    return new AlphaJunoEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AlphaJunoProcessor();
}
