#include "PluginEditor.h"

using namespace juce;
using namespace aj;

// ======================================================================================
// Sound editor page
SoundEditorPage::SoundEditorPage (AlphaJunoProcessor& p)
    : processor (p),
      chorus (p, paramDef (CHORUS_SWITCH).key, "CHORUS"),
      portamento (p, ids::portamento, "PORTA"),
      hold (p, ids::hold, "HOLD"),
      envelope (p)
{
    for (auto* s : { &dco, &vcf, &vca, &lfo, &env, &perf }) addAndMakeVisible (s);

    auto key = [] (int id) { return String (paramDef (id).key); };
    // DCO
    add (key (DCO_RANGE), "RANGE"); add (key (DCO_WAVE_PULSE), "PULSE"); add (key (DCO_WAVE_SAW), "SAW");
    add (key (DCO_WAVE_SUB), "SUB WAVE"); add (key (DCO_SUB_LEVEL), "SUB LEVEL"); add (key (DCO_NOISE_LEVEL), "NOISE");
    add (key (BENDER_RANGE), "BEND RNG");
    add (key (DCO_PW_PWM_DEPTH), "PW/PWM"); add (key (DCO_PWM_RATE), "PWM RATE"); add (key (DCO_LFO_DEPTH), "LFO MOD");
    add (key (DCO_ENV_DEPTH), "ENV MOD"); add (key (DCO_ENV_MODE), "ENV MODE"); add (key (DCO_AFTER_DEPTH), "AFTER");
    // VCF
    add (key (HPF_CUTOFF), "HPF"); add (key (VCF_CUTOFF), "CUTOFF", true); add (key (VCF_RESONANCE), "RESONANCE", true);
    add (key (VCF_ENV_MODE), "ENV MODE");
    add (key (VCF_ENV_DEPTH), "ENV MOD"); add (key (VCF_LFO_DEPTH), "LFO MOD"); add (key (VCF_KEY_FOLLOW), "KEY FOLLOW");
    add (key (VCF_AFTER_DEPTH), "AFTER");
    // VCA
    add (key (VCA_LEVEL), "LEVEL", true); add (key (VCA_ENV_MODE), "ENV MODE"); add (key (VCA_AFTER_DEPTH), "AFTER");
    // LFO / chorus
    add (key (LFO_RATE), "RATE"); add (key (LFO_DELAY), "DELAY"); add (key (CHORUS_RATE), "CHORUS RATE");
    // ENV
    add (key (ENV_T1), "T1 ATTACK"); add (key (ENV_L1), "L1"); add (key (ENV_T2), "T2 BREAK"); add (key (ENV_L2), "L2");
    add (key (ENV_T3), "T3 DECAY"); add (key (ENV_L3), "L3 SUSTAIN"); add (key (ENV_T4), "T4 RELEASE"); add (key (ENV_KEY_FOLLOW), "KEY FOLLOW");
    // performance
    add (ids::portaTime, "PORTA TIME"); add (ids::modWheel, "MOD WHEEL"); add (ids::volume, "VOLUME");

    for (auto* b : { &chorus, &portamento, &hold }) addAndMakeVisible (b);
    addAndMakeVisible (envelope);
    envCopy.onClick = [this] { envelope.copyEnvelope(); };
    envPaste.onClick = [this] { envelope.pasteEnvelope(); };
    envReset.onClick = [this] { envelope.resetEnvelope(); };
    allOff.onClick = [this] { processor.sendAllNotesOff(); };
    polyOn.onClick = [this] { processor.sendPolyOn(); };
    polyOn.setTooltip ("Key mode POLY (Poly On, CC 127). Also ends all notes.");
    monoOn.onClick = [this] { processor.sendMonoOn(); };
    monoOn.setTooltip ("Mono On (CC 126, m=1): the JU-2 switches to MONO with CHORD MEMORY on (MIDI Implementation, mode messages). Also ends all notes.");
    sendPatch.setAccent ("red");
    sendPatch.setTooltip ("Send the complete patch to the Alpha Juno (APR)");
    sendPatch.onClick = [this] { processor.sendCurrentPatch(); };
    for (auto* b : { &envCopy, &envPaste, &envReset, &allOff, &polyOn, &monoOn, &sendPatch }) addAndMakeVisible (b);
    portamento.setTooltip ("Portamento on/off (CC 65). Recognised if the unit's MIDI function switch is on.");
    hold.setTooltip ("Hold (CC 64)");
}

Knob& SoundEditorPage::add (const String& id, const String& caption, bool large)
{
    auto* k = knobs.add (new Knob (processor, id, caption, large));
    byId[id] = k;
    addAndMakeVisible (k);
    return *k;
}

void SoundEditorPage::placeRow (std::initializer_list<Component*> items, Rectangle<int> area, int cellW)
{
    for (auto* c : items) c->setBounds (area.removeFromLeft (cellW));
}

void SoundEditorPage::resized()
{
    auto r = getLocalBounds();
    auto row1 = r.removeFromTop (r.getHeight() / 2);
    auto k = [this] (int id) -> Component* { return byId[paramDef (id).key]; };

    dco.setBounds (row1.removeFromLeft (590));
    vcf.setBounds (row1.removeFromLeft (390));
    vca.setBounds (row1);
    lfo.setBounds (r.removeFromLeft (200));
    env.setBounds (r.removeFromLeft (640));
    perf.setBounds (r);

    auto in = [] (SectionPanel& s) { return s.content().translated (s.getX(), s.getY()); };

    auto a = in (dco);
    placeRow ({ k (DCO_RANGE), k (DCO_WAVE_PULSE), k (DCO_WAVE_SAW), k (DCO_WAVE_SUB), k (DCO_SUB_LEVEL), k (DCO_NOISE_LEVEL), k (BENDER_RANGE) },
              a.removeFromTop (a.getHeight() / 2), 82);
    placeRow ({ k (DCO_PW_PWM_DEPTH), k (DCO_PWM_RATE), k (DCO_LFO_DEPTH), k (DCO_ENV_DEPTH), k (DCO_ENV_MODE), k (DCO_AFTER_DEPTH) }, a, 82);

    a = in (vcf);
    placeRow ({ k (HPF_CUTOFF), k (VCF_CUTOFF), k (VCF_RESONANCE), k (VCF_ENV_MODE) }, a.removeFromTop (a.getHeight() / 2), 94);
    placeRow ({ k (VCF_ENV_DEPTH), k (VCF_LFO_DEPTH), k (VCF_KEY_FOLLOW), k (VCF_AFTER_DEPTH) }, a, 94);

    a = in (vca);
    placeRow ({ k (VCA_LEVEL), k (VCA_ENV_MODE) }, a.removeFromTop (a.getHeight() / 2), 94);
    placeRow ({ k (VCA_AFTER_DEPTH) }, a, 94);

    a = in (lfo);
    placeRow ({ k (LFO_RATE), k (LFO_DELAY) }, a.removeFromTop (a.getHeight() / 2), 94);
    chorus.setBounds (a.removeFromLeft (94).withSizeKeepingCentre (86, 34));
    k (CHORUS_RATE)->setBounds (a.removeFromLeft (94));

    a = in (env);
    auto graph = a.removeFromLeft (320);
    auto envButtons = graph.removeFromBottom (30);
    envelope.setBounds (graph.reduced (2));
    for (auto* b : { &envCopy, &envPaste, &envReset }) b->setBounds (envButtons.removeFromLeft (80));
    a.removeFromLeft (4);
    placeRow ({ k (ENV_T1), k (ENV_L1), k (ENV_T2), k (ENV_L2) }, a.removeFromTop (a.getHeight() / 2), 76);
    placeRow ({ k (ENV_T3), k (ENV_L3), k (ENV_T4), k (ENV_KEY_FOLLOW) }, a, 76);

    a = in (perf);
    auto p1 = a.removeFromTop (a.getHeight() / 2);
    portamento.setBounds (p1.removeFromLeft (84).withSizeKeepingCentre (78, 34));
    placeRow ({ byId[ids::portaTime], byId[ids::modWheel], byId[ids::volume] }, p1, 84);
    for (auto* b : std::initializer_list<Component*> { &hold, &polyOn, &monoOn, &allOff, &sendPatch })
        b->setBounds (a.removeFromLeft (68).withSizeKeepingCentre (64, 34));
}

// ======================================================================================
// Editor
AlphaJunoEditor::AlphaJunoEditor (AlphaJunoProcessor& p)
    : AudioProcessorEditor (p), processor (p), soundPage (p), arpPageComp (p), bottom (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    for (auto* c : std::initializer_list<Component*> { &presetLcd, &prevBtn, &nextBtn, &saveBtn, &undoBtn, &redoBtn, &settingsBtn,
                                                       &editorPage, &arpPage, &midiLed, &modelBox, &inBox, &outBox, &channelBox,
                                                       &soundPage, &arpPageComp, &bottom })
        content.addAndMakeVisible (c);

    presetLcd.setTooltip ("Current patch. Double-click to rename.");
    presetLcd.onDoubleClick = [this] { renamePatch(); };
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    saveBtn.setAccent ("red");
    saveBtn.onClick = [this] { bottom.show (0); bottom.presets.refresh(); processor.saveCurrentAsUserPreset ("Other"); bottom.presets.refresh(); };
    saveBtn.setTooltip ("Save the current patch into the next free user slot (Cmd/Ctrl+S)");
    undoBtn.onClick = [this] { processor.performUndo(); };
    redoBtn.onClick = [this] { processor.performRedo(); };
    settingsBtn.onClick = [this] { showSettings(); };
    editorPage.setRadioGroupId (777);
    arpPage.setRadioGroupId (777);
    editorPage.onClick = [this] { showPage (0); };
    arpPage.onClick = [this] { showPage (1); };
    midiLed.setTooltip ("MIDI activity / connection");
    midiLed.onClick = [this] { bottom.show (3); };

    modelBox.addItem ("Roland Alpha Juno 2", 1);
    modelBox.addItem ("Roland Alpha Juno 1", 2);
    modelBox.addItem ("Roland MKS-50 (tone layer)", 3);
    modelBox.setSelectedId (processor.model == InstrumentModel::AlphaJuno2 ? 1 : processor.model == InstrumentModel::AlphaJuno1 ? 2 : 3, dontSendNotification);
    modelBox.onChange = [this]
    {
        const int id = modelBox.getSelectedId();
        processor.setModel (id == 1 ? InstrumentModel::AlphaJuno2 : id == 2 ? InstrumentModel::AlphaJuno1 : InstrumentModel::MKS50);
    };
    for (int ch = 1; ch <= 16; ++ch) channelBox.addItem ("CH " + String (ch), ch);
    channelBox.setSelectedId (processor.midiChannel() + 1, dontSendNotification);
    channelBox.onChange = [this] { processor.setMidiChannel (channelBox.getSelectedId() - 1); };
    channelBox.setTooltip ("MIDI channel of the Alpha Juno (its Unit # for SysEx)");
    inBox.onChange = [this]
    {
        const int i = inBox.getSelectedId() - 2;
        processor.hardware.openInput (i >= 0 && i < inputs.size() ? inputs[i].identifier : String());
    };
    outBox.onChange = [this]
    {
        const int i = outBox.getSelectedId() - 2;
        processor.sendAllNotesOff();
        processor.hardware.openOutput (i >= 0 && i < outputs.size() ? outputs[i].identifier : String());
    };
    inBox.setTooltip ("MIDI input from the Alpha Juno (tone dumps, panel edits, keyboard, MIDI clock)");
    outBox.setTooltip ("MIDI output to the Alpha Juno");
    refreshDeviceLists();

    processor.onStatusMessage = [sp = SafePointer<AlphaJunoEditor> (this)] (const String& s)
    {
        if (sp) { sp->statusMessage = s; sp->statusMessageTime = Time::getMillisecondCounterHiRes(); sp->content.repaint(); }
    };
    processor.onPatchChanged = [sp = SafePointer<AlphaJunoEditor> (this)] { if (sp) sp->bottom.presets.refresh(); };

    showPage (0);
    setResizable (true, true);
    setResizeLimits (kWidth / 2, kHeight / 2, kWidth * 3 / 2, kHeight * 3 / 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kWidth / kHeight);
    setSize ((int) (kWidth * processor.zoom), (int) (kHeight * processor.zoom));
    setWantsKeyboardFocus (true);
    timerCallback();
    startTimerHz (15);
}

AlphaJunoEditor::~AlphaJunoEditor()
{
    processor.onStatusMessage = nullptr;
    processor.onPatchChanged = nullptr;
    setLookAndFeel (nullptr);
}

void AlphaJunoEditor::paint (Graphics& g) { g.fillAll (palette::chassis); }

void AlphaJunoEditor::resized()
{
    const float scale = (float) getWidth() / (float) kWidth;
    content.setTransform (AffineTransform::scale (scale));
    content.setBounds (0, 0, kWidth, kHeight);
    processor.zoom = scale;
}

void AlphaJunoEditor::setZoom (double z)
{
    setSize ((int) (kWidth * z), (int) (kHeight * z));
}

// --------------------------------------------------------------------------------------
void AlphaJunoEditor::Content::paint (Graphics& g)
{
    g.fillAll (palette::chassis);

    // header plate
    auto header = getLocalBounds().removeFromTop (80).reduced (6, 4).toFloat();
    g.setColour (palette::panel);
    g.fillRoundedRectangle (header, 4.0f);
    g.setColour (palette::frame);
    g.drawRoundedRectangle (header, 4.0f, 1.0f);

    // product identity
    g.setFont (fonts::label (19.0f));
    g.setColour (palette::label);
    g.drawText ("ALPHA JUNO EDITOR", 18, 14, 210, 24, Justification::centredLeft);
    g.setFont (fonts::label (9.5f));
    g.setColour (palette::labelDim);
    g.drawText ("PROFESSIONAL EDITION", 18, 38, 210, 12, Justification::centredLeft);
    g.setColour (palette::red);
    g.fillRect (18.0f, 55.0f, 34.0f, 2.0f);
    g.setColour (palette::blue);
    g.fillRect (54.0f, 55.0f, 14.0f, 2.0f);

    g.setFont (fonts::label (9.0f));
    g.setColour (palette::labelDim);
    g.drawText ("MIDI IN", 396, 46, 60, 26, Justification::centredRight);
    g.drawText ("OUT", 662, 46, 34, 26, Justification::centredRight);

    // status text
    auto& o = owner;
    g.setFont (fonts::label (11.0f, false));
    const bool recent = Time::getMillisecondCounterHiRes() - o.statusMessageTime < 6000.0;
    g.setColour (o.processor.hardware.status() == HardwareMidi::Status::Error ? palette::red : palette::label);
    g.drawText (o.statusLine, 1042, 46, 150, 26, Justification::centredLeft);
    if (recent && o.statusMessage.isNotEmpty())
    {
        g.setColour (palette::glow);
        g.setFont (fonts::label (10.5f, false));
        g.drawFittedText (o.statusMessage, 230, 4, 760, 10, Justification::centredLeft, 1);
    }
}

void AlphaJunoEditor::Content::resized()
{
    auto& o = owner;
    // header row A
    o.presetLcd.setBounds (230, 12, 300, 32);
    o.prevBtn.setBounds (534, 10, 36, 36);
    o.nextBtn.setBounds (570, 10, 36, 36);
    o.saveBtn.setBounds (614, 10, 70, 36);
    o.undoBtn.setBounds (684, 10, 70, 36);
    o.redoBtn.setBounds (754, 10, 70, 36);
    o.settingsBtn.setBounds (824, 10, 90, 36);
    o.editorPage.setBounds (958, 10, 100, 36);
    o.arpPage.setBounds (1058, 10, 128, 36);
    // header row B
    o.modelBox.setBounds (230, 50, 160, 22);
    o.inBox.setBounds (460, 50, 200, 22);
    o.outBox.setBounds (700, 50, 200, 22);
    o.channelBox.setBounds (906, 50, 70, 22);
    o.midiLed.setBounds (980, 44, 56, 34);

    auto page = Rectangle<int> (6, 84, kWidth - 12, 464);
    o.soundPage.setBounds (page);
    o.arpPageComp.setBounds (page);
    o.bottom.setBounds (6, 552, kWidth - 12, kHeight - 556);
}

// --------------------------------------------------------------------------------------
void AlphaJunoEditor::showPage (int p)
{
    soundPage.setVisible (p == 0);
    arpPageComp.setVisible (p == 1);
    editorPage.setToggleState (p == 0, dontSendNotification);
    arpPage.setToggleState (p == 1, dontSendNotification);
    if (p == 1) arpPageComp.refreshFromProcessor();
}

void AlphaJunoEditor::refreshDeviceLists()
{
    auto newIn = HardwareMidi::availableInputs();
    auto newOut = HardwareMidi::availableOutputs();
    if (newIn == inputs && newOut == outputs && inBox.getNumItems() > 0) return;
    inputs = newIn;
    outputs = newOut;

    inBox.clear (dontSendNotification);
    outBox.clear (dontSendNotification);
    inBox.addItem ("(none)", 1);
    outBox.addItem ("(none)", 1);
    for (int i = 0; i < inputs.size(); ++i)
    {
        inBox.addItem (inputs[i].name, i + 2);
        if (inputs[i].identifier == processor.hardware.inputId()) inBox.setSelectedId (i + 2, dontSendNotification);
    }
    for (int i = 0; i < outputs.size(); ++i)
    {
        outBox.addItem (outputs[i].name, i + 2);
        if (outputs[i].identifier == processor.hardware.outputId()) outBox.setSelectedId (i + 2, dontSendNotification);
    }
    if (inBox.getSelectedId() == 0) inBox.setSelectedId (1, dontSendNotification);
    if (outBox.getSelectedId() == 0) outBox.setSelectedId (1, dontSendNotification);
}

void AlphaJunoEditor::timerCallback()
{
    static int tick = 0;
    if (++tick % 30 == 0) refreshDeviceLists();

    // LCD: patch name + where it came from
    String where;
    const auto& lp = processor.loadedPreset;
    if (auto* pr = processor.library.get (lp.bank, lp.slot))
        where = String (lp.bank == PresetLibrary::Bank::Factory ? "FACTORY " : lp.bank == PresetLibrary::Bank::User ? "USER " : "FILE ")
              + String (lp.slot + 1).paddedLeft ('0', 3) + "  " + String (pr->category);
    const auto ab = processor.ab.active() == ABCompare::Slot::A ? "A" : "B";
    presetLcd.setText (processor.currentName.paddedRight (' ', 10) + "  [" + ab + "]", where);

    const auto st = processor.hardware.status();
    if (st == HardwareMidi::Status::Sending || st == HardwareMidi::Status::Receiving) midiLed.flash();
    midiLed.setAccent (st == HardwareMidi::Status::Error ? "red" : "");
    const auto line = processor.hardware.statusText() + "  CH " + String (processor.midiChannel() + 1);
    if (line != statusLine) { statusLine = line; content.repaint (1036, 40, 164, 40); }
    undoBtn.setEnabled (processor.undo.canUndo());
    redoBtn.setEnabled (processor.undo.canRedo());
    if (Time::getMillisecondCounterHiRes() - statusMessageTime > 6000.0 && statusMessage.isNotEmpty())
    {
        statusMessage.clear();
        content.repaint (220, 0, 800, 16);
    }
}

void AlphaJunoEditor::renamePatch()
{
    auto* w = new AlertWindow ("Tone name", "10 characters (A-Z a-z 0-9 space -). Sent to the unit only with a bank transfer.", MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", processor.currentName);
    w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
    {
        if (r == 1) processor.setPatchName (w->getTextEditorContents ("name"));
    }), true);
}

void AlphaJunoEditor::stepPreset (int delta)
{
    PresetLibrary::Query q;
    q.sort = PresetLibrary::SortBy::Name;
    auto all = processor.library.search (q);
    if (all.empty()) return;
    int idx = -1;
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].bank == processor.loadedPreset.bank && all[i].slot == processor.loadedPreset.slot) idx = (int) i;
    idx = (idx + delta + (int) all.size()) % (int) all.size();
    processor.loadPreset (all[(size_t) idx].bank, all[(size_t) idx].slot);
}

void AlphaJunoEditor::showSettings()
{
    PopupMenu zoomM;
    for (int z : { 50, 75, 100, 125, 150 })
        zoomM.addItem ("Zoom " + String (z) + " %", [this, z] { setZoom (z / 100.0); });

    PopupMenu rateM;
    for (int ms : { 2, 5, 8, 15, 30 })
        rateM.addItem (String (ms) + " ms between SysEx messages", [this, ms] { processor.hardware.setMinMessageIntervalMs (ms); });

    PopupMenu m;
    m.addSubMenu ("Zoom", zoomM);
    m.addSubMenu ("SysEx rate limit", rateM);
    m.addSeparator();
    m.addItem ("Hardware keyboard plays the arpeggiator", true, processor.forwardHardwareNotes, [this]
    {
        processor.forwardHardwareNotes = ! processor.forwardHardwareNotes;
        processor.hardware.setForwardHardwareNotes (processor.forwardHardwareNotes);
        if (processor.forwardHardwareNotes)
            processor.status ("Tip: set the Alpha Juno to LOCAL OFF so its keyboard only drives the editor");
    });
    m.addItem ("Accept edits from the hardware", true, processor.acceptHardwareEdits, [this] { processor.acceptHardwareEdits = ! processor.acceptHardwareEdits; });
    m.addItem ("Send patch automatically when the project loads", true, processor.autoSyncOnLoad, [this] { processor.autoSyncOnLoad = ! processor.autoSyncOnLoad; });
    m.addItem ("Manual sync (do not transmit edits live)", true, ! processor.liveTransmit.load(), [this] { processor.liveTransmit = ! processor.liveTransmit.load(); });
    m.addSeparator();
    m.addItem ("Save MIDI controller mapping...", [this]
    {
        auto fc = std::make_shared<FileChooser> ("Save MIDI mapping", File(), "*.ajmap");
        fc->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this, fc] (const FileChooser& c)
        {
            if (c.getResult() != File()) c.getResult().withFileExtension ("ajmap").replaceWithText (JSON::toString (processor.midiMapToVar()));
        });
    });
    m.addItem ("Load MIDI controller mapping...", [this]
    {
        auto fc = std::make_shared<FileChooser> ("Load MIDI mapping", File(), "*.ajmap");
        fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, fc] (const FileChooser& c)
        {
            if (c.getResult().existsAsFile()) { processor.midiMapFromVar (JSON::parse (c.getResult())); soundPage.repaint(); }
        });
    });
    m.addItem ("Clear all MIDI controller assignments", [this] { processor.midiMapFromVar ({}); soundPage.repaint(); });
    {
        // Mapping presets: CC numbers of the controller -> editor parameters. They control the
        // editor; the editor then sends what the Alpha Juno understands (IPR / CC).
        auto makeMap = [] (std::initializer_list<std::pair<int, const char*>> pairs)
        {
            auto* o = new DynamicObject();
            for (auto& [cc, id] : pairs) o->setProperty (String (cc), String (id));
            return var (o);
        };
        PopupMenu presets;
        presets.addItem ("Filter & envelope (CC 74 71 73 72 75 79 76 77)", [this, makeMap]
        {
            processor.midiMapFromVar (makeMap ({ { 74, "vcfCutoff" }, { 71, "vcfReso" }, { 73, "envT1" }, { 72, "envT4" },
                                                 { 75, "envT3" }, { 79, "vcfEnvDepth" }, { 76, "lfoRate" }, { 77, "dcoPwPwm" } }));
            soundPage.repaint();
        });
        presets.addItem ("16 encoders (CC 16-31)", [this, makeMap]
        {
            processor.midiMapFromVar (makeMap ({ { 16, "vcfCutoff" }, { 17, "vcfReso" }, { 18, "vcfEnvDepth" }, { 19, "vcfLfoDepth" },
                                                 { 20, "envT1" }, { 21, "envL1" }, { 22, "envT2" }, { 23, "envL2" },
                                                 { 24, "envT3" }, { 25, "envL3" }, { 26, "envT4" }, { 27, "lfoRate" },
                                                 { 28, "dcoPwPwm" }, { 29, "dcoPwmRate" }, { 30, "dcoLfoDepth" }, { 31, "chorusRate" } }));
            soundPage.repaint();
        });
        m.addSubMenu ("MIDI mapping presets", presets);
    }
    m.addSeparator();
    m.addItem ("Backup user library...", [this]
    {
        auto fc = std::make_shared<FileChooser> ("Backup", File(), "*.ajbackup");
        fc->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this, fc] (const FileChooser& c)
        {
            if (c.getResult() == File()) return;
            processor.saveLibrary();
            processor.userDataFolder().getChildFile ("UserLibrary.json").copyFileTo (c.getResult().withFileExtension ("ajbackup"));
            processor.status ("User library backed up");
        });
    });
    m.addItem ("Restore user library...", [this]
    {
        auto fc = std::make_shared<FileChooser> ("Restore", File(), "*.ajbackup;*.json");
        fc->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, fc] (const FileChooser& c)
        {
            std::string err;
            if (processor.library.loadUserLibrary (c.getResult().getFullPathName().toStdString(), &err))
            { processor.saveLibrary(); processor.status ("User library restored"); bottom.presets.refresh(); }
            else processor.status ("Restore failed: " + String (err));
        });
    });
    m.addItem ("Factory reset of the software state", [safe = SafePointer<AlphaJunoEditor> (this)]
    {
        AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon)
                                    .withTitle ("Factory reset").withMessage ("Reset the patch, A/B slots, undo history, locks and arpeggiator settings? The preset library is kept.")
                                    .withButton ("Reset").withButton ("Cancel"),
                                [sp = safe] (int r)
        {
            if (! sp || r != 1) return;
            auto& pr = sp->processor;
            pr.applyPatch (Patch::initPatch(), "Factory reset", true, false);
            pr.undo.clear();
            pr.randomizer.clearLocks();
            pr.ab = ABCompare();
            pr.setArpExtras (ajarp::Settings());
            pr.selectPattern (0);
            sp->arpPageComp.refreshFromProcessor();
        });
    });
    m.addSeparator();
    m.addItem ("Shortcuts: Cmd/Ctrl+Z undo, Shift+Cmd/Ctrl+Z redo, Cmd/Ctrl+S save, Cmd/Ctrl+R randomize, "
               "Cmd/Ctrl+1/2 A/B, Cmd/Ctrl+E page, Cmd/Ctrl+Left/Right preset, Cmd/Ctrl+. all notes off", false, false, [] {});
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&settingsBtn));
}

bool AlphaJunoEditor::keyPressed (const KeyPress& k)
{
    const auto mods = k.getModifiers();
    if (! mods.isCommandDown()) return false;
    const int c = k.getKeyCode();
    if (c == 'Z' || c == 'z') { mods.isShiftDown() ? processor.performRedo() : processor.performUndo(); return true; }
    if (c == 'Y' || c == 'y') { processor.performRedo(); return true; }
    if (c == 'S' || c == 's') { processor.saveCurrentAsUserPreset ("Other"); bottom.presets.refresh(); return true; }
    if (c == 'R' || c == 'r') { processor.randomize (Randomizer::Target::All, Randomizer::Intensity::Moderate); return true; }
    if (c == '1') { processor.selectAB (ABCompare::Slot::A); return true; }
    if (c == '2') { processor.selectAB (ABCompare::Slot::B); return true; }
    if (c == 'E' || c == 'e') { showPage (soundPage.isVisible() ? 1 : 0); return true; }
    if (c == KeyPress::leftKey) { stepPreset (-1); return true; }
    if (c == KeyPress::rightKey) { stepPreset (1); return true; }
    if (c == '.') { processor.sendAllNotesOff(); return true; }
    return false;
}
