#include "ArpPage.h"
#include "../Plugin/PluginProcessor.h"

using namespace juce;
using namespace ajarp;

// ======================================================================================
ValueKnob::ValueKnob (const String& cap, double mn, double mx, double step, std::function<String (double)> f)
    : caption (cap), toText (std::move (f))
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
    slider.setRange (mn, mx, step);
    slider.setMouseDragSensitivity (170);
    slider.onValueChange = [this] { repaint(); if (onChange) onChange (slider.getValue()); };
    addAndMakeVisible (slider);
}

void ValueKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (14);
    r.removeFromBottom (14);
    const int d = jmin (r.getWidth(), r.getHeight(), 46);
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void ValueKnob::paint (Graphics& g)
{
    drawEngraved (g, caption, getLocalBounds().removeFromTop (14));
    g.setFont (fonts::lcd (11.0f));
    g.setColour (slider.isMouseOverOrDragging() ? palette::glow : palette::labelDim);
    const auto v = slider.getValue();
    g.drawFittedText (toText ? toText (v) : String ((int) std::lround (v)),
                      getLocalBounds().removeFromBottom (14), Justification::centred, 1);
}

// ======================================================================================
StepGrid::StepGrid (AlphaJunoProcessor& p) : processor (p)
{
    setTooltip ("Top row: step on/off. Bars: drag velocity. Note lane: drag up/down (semitones, Custom Pattern mode). "
                "Flags: click A accent, T tie, S slide, R ratchet. Right-click a step for gate, probability, timing.");
}

int StepGrid::length() const
{
    return jlimit (1, kMaxSteps, (int) processor.apvts.getRawParameterValue (ids::arpLength)->load());
}

Rectangle<int> StepGrid::laneBounds (Lane l) const
{
    auto r = getLocalBounds().reduced (2);
    auto on = r.removeFromTop (18);
    auto flagArea = r.removeFromBottom (34);
    auto notes = r.removeFromBottom (30);
    switch (l)
    {
        case OnLane:       return on;
        case VelocityLane: return r.reduced (0, 3);
        case NoteLane:     return notes;
        case FlagLane:     return flagArea;
        case None:         break;
    }
    return {};
}

StepGrid::Lane StepGrid::laneAt (int y) const
{
    for (auto l : { OnLane, VelocityLane, NoteLane, FlagLane })
        if (y >= laneBounds (l).getY() - 2 && y < laneBounds (l).getBottom() + 2) return l;
    return None;
}

int StepGrid::stepAt (int x) const
{
    const auto r = getLocalBounds().reduced (2);
    const int n = processor.apvts.getRawParameterValue (ids::arpLength)->load() > 16 ? 32 : 16;
    const int s = (int) ((x - r.getX()) * n / (float) r.getWidth());
    return jlimit (0, n - 1, s);
}

void StepGrid::paint (Graphics& g)
{
    g.setColour (palette::knob);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    const auto r = getLocalBounds().reduced (2);
    const int shown = length() > 16 ? 32 : 16;
    const float w = r.getWidth() / (float) shown;
    const auto& pat = processor.patterns.working();
    const int len = length();

    for (int i = 0; i < shown; ++i)
    {
        const auto& st = pat.steps[(size_t) i];
        const float x = r.getX() + i * w;
        const bool inLen = i < len;
        const bool play = i == playStep;
        const float alpha = inLen ? 1.0f : 0.25f;

        // beat shading
        if ((i / 4) % 2 == 0) { g.setColour (Colours::white.withAlpha (0.025f)); g.fillRect (x, (float) r.getY(), w, (float) r.getHeight()); }
        if (play) { g.setColour (palette::glow.withAlpha (0.12f)); g.fillRect (x, (float) r.getY(), w, (float) r.getHeight()); }

        // on/off cap
        auto cap = laneBounds (OnLane).toFloat().withX (x + 2).withWidth (w - 4);
        AJLookAndFeel::drawCreamCap (g, cap.reduced (1.0f, 2.0f), st.on && inLen ? (play ? 1.0f : 0.6f) : 0.0f, false,
                                     (st.on ? palette::cream : palette::frame).withAlpha (alpha));

        // velocity bar
        auto vel = laneBounds (VelocityLane).toFloat().withX (x + 3).withWidth (w - 6);
        g.setColour (palette::divider.withAlpha (alpha));
        g.fillRect (vel);
        if (st.on)
        {
            const float h = vel.getHeight() * jlimit (1, 127, st.velocity) / 127.0f;
            auto bar = vel.withTop (vel.getBottom() - h);
            g.setColour ((st.accent ? palette::creamHi : palette::glow).withAlpha (0.75f * alpha));
            g.fillRect (bar);
            // gate shown as a thin line on the bar's top
            g.setColour (palette::chassis.withAlpha (0.6f * alpha));
            g.fillRect (bar.withHeight (2.0f).withWidth (bar.getWidth() * jlimit (0.05f, 1.0f, st.gate / 2.0f)));
            if (st.probability < 0.999f)
            {
                g.setColour (palette::labelDim.withAlpha (alpha));
                g.setFont (fonts::lcd (9.0f));
                g.drawText (String ((int) std::lround (st.probability * 100)) + "%", vel.withHeight (12).toNearestInt(), Justification::centred);
            }
        }

        // note lane
        auto nl = laneBounds (NoteLane).toFloat().withX (x + 1).withWidth (w - 2);
        g.setColour (palette::chassis.withAlpha (alpha));
        g.fillRect (nl.reduced (1.0f));
        g.setFont (fonts::lcd (w > 30 ? 12.0f : 9.5f));
        g.setColour ((st.note == 0 ? palette::labelDim : palette::label).withAlpha (alpha));
        g.drawText ((st.note > 0 ? "+" : "") + String (st.note), nl.toNearestInt(), Justification::centred);

        // flags
        auto fl = laneBounds (FlagLane).toFloat().withX (x + 1).withWidth (w - 2);
        auto top = fl.removeFromTop (fl.getHeight() / 2);
        g.setFont (fonts::label (w > 30 ? 9.5f : 8.0f));
        auto flag = [&] (Rectangle<float> rr, const String& t, bool on, Colour c)
        {
            g.setColour (on ? c.withAlpha (0.85f * alpha) : palette::divider.withAlpha (alpha));
            g.fillRect (rr.reduced (1.0f));
            g.setColour (on ? palette::chassis : palette::labelDim.withAlpha (alpha));
            g.drawText (t, rr.toNearestInt(), Justification::centred);
        };
        flag (top.removeFromLeft (top.getWidth() / 2), "A", st.accent, palette::cream);
        flag (top, "T", st.tie, palette::blue);
        flag (fl.removeFromLeft (fl.getWidth() / 2), "S", st.slide, palette::blue);
        flag (fl, st.ratchet > 1 ? "R" + String (st.ratchet) : "R", st.ratchet > 1, palette::red);

        g.setColour (palette::chassis);
        g.drawVerticalLine ((int) x, (float) r.getY(), (float) r.getBottom());
        if (i % 4 == 0)
        {
            g.setColour (palette::labelDim.withAlpha (0.7f));
            g.setFont (fonts::label (8.0f, false));
            g.drawText (String (i + 1), Rectangle<float> (x + 2, vel.getY(), 20, 10).toNearestInt(), Justification::topLeft);
        }
    }
}

void StepGrid::edit (const std::function<void (Step&)>& f, int step, bool newUndo)
{
    if (step < 0 || step >= kMaxSteps) return;
    if (newUndo) processor.patterns.beginEdit ("Step edit");
    f (processor.patterns.editable().steps[(size_t) step]);
    processor.pushPatternToEngine();
    repaint();
}

void StepGrid::mouseDown (const MouseEvent& e)
{
    const int s = stepAt (e.x);
    const auto lane = laneAt (e.y);
    if (e.mods.isPopupMenu()) { stepMenu (s); return; }
    dragStep = s;
    dragLane = lane;
    switch (lane)
    {
        case OnLane:
        {
            dragOnValue = ! processor.patterns.working().steps[(size_t) s].on;
            edit ([this] (Step& st) { st.on = dragOnValue; }, s, true);
            break;
        }
        case VelocityLane:
        {
            const auto vb = laneBounds (VelocityLane);
            const int v = jlimit (1, 127, (int) std::lround ((vb.getBottom() - e.y) * 127.0f / vb.getHeight()));
            edit ([v] (Step& st) { st.velocity = v; st.on = true; }, s, true);
            break;
        }
        case NoteLane:
            processor.patterns.beginEdit ("Note");
            dragStartNote = processor.patterns.working().steps[(size_t) s].note;
            dragStartY = e.y;
            break;
        case FlagLane:
        {
            const auto fb = laneBounds (FlagLane);
            const float w = getLocalBounds().reduced (2).getWidth() / (float) (length() > 16 ? 32 : 16);
            const float x0 = getLocalBounds().reduced (2).getX() + s * w;
            const bool left = e.x < x0 + w / 2;
            const bool top = e.y < fb.getCentreY();
            edit ([left, top] (Step& st)
            {
                if (top && left) st.accent = ! st.accent;
                else if (top) st.tie = ! st.tie;
                else if (left) st.slide = ! st.slide;
                else st.ratchet = st.ratchet >= 4 ? 1 : st.ratchet + 1;
            }, s, true);
            break;
        }
        case None: break;
    }
}

void StepGrid::mouseDrag (const MouseEvent& e)
{
    const int s = stepAt (e.x);
    if (dragLane == OnLane && s != dragStep)
    {
        dragStep = s;
        edit ([this] (Step& st) { st.on = dragOnValue; }, s, false);
    }
    else if (dragLane == VelocityLane)
    {
        const auto vb = laneBounds (VelocityLane);
        const int v = jlimit (1, 127, (int) std::lround ((vb.getBottom() - e.y) * 127.0f / vb.getHeight()));
        edit ([v] (Step& st) { st.velocity = v; st.on = true; }, s, false);
    }
    else if (dragLane == NoteLane)
    {
        const int n = jlimit (-48, 48, dragStartNote + (dragStartY - e.y) / 4);
        edit ([n] (Step& st) { st.note = n; }, dragStep, false);
    }
}

void StepGrid::mouseUp (const MouseEvent&) { dragLane = None; dragStep = -1; }

void StepGrid::stepMenu (int s)
{
    const auto st = processor.patterns.working().steps[(size_t) s];
    PopupMenu gateM, probM, ratM, timM, noteM;
    const float gates[] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };
    for (int i = 0; i < 6; ++i) gateM.addItem (100 + i, String ((int) (gates[i] * 100)) + " %", true, std::abs (st.gate - gates[i]) < 0.01f);
    const float probs[] = { 1.0f, 0.75f, 0.5f, 0.25f, 0.1f };
    for (int i = 0; i < 5; ++i) probM.addItem (200 + i, String ((int) (probs[i] * 100)) + " %", true, std::abs (st.probability - probs[i]) < 0.01f);
    for (int i = 1; i <= 4; ++i) ratM.addItem (300 + i, String (i) + "x", true, st.ratchet == i);
    const float tims[] = { -0.25f, -0.1f, 0.0f, 0.1f, 0.25f };
    for (int i = 0; i < 5; ++i) timM.addItem (400 + i, (tims[i] > 0 ? "+" : "") + String ((int) (tims[i] * 100)) + " % of step", true, std::abs (st.timing - tims[i]) < 0.01f);
    for (int n : { -12, -7, -5, 0, 5, 7, 12 }) noteM.addItem (500 + n + 48, (n > 0 ? "+" : "") + String (n), true, st.note == n);

    PopupMenu m;
    m.addSectionHeader ("Step " + String (s + 1));
    m.addItem (1, "On", true, st.on);
    m.addItem (2, "Accent", true, st.accent);
    m.addItem (3, "Tie", true, st.tie);
    m.addItem (4, "Slide / legato", true, st.slide);
    m.addSubMenu ("Gate", gateM);
    m.addSubMenu ("Probability", probM);
    m.addSubMenu ("Ratchet", ratM);
    m.addSubMenu ("Timing offset", timM);
    m.addSubMenu ("Note", noteM);
    m.addItem (9, "Reset step");
    m.showMenuAsync (PopupMenu::Options().withMousePosition(), [this, s, gates, probs, tims] (int r)
    {
        if (r <= 0) return;
        edit ([&] (Step& x)
        {
            if (r == 1) x.on = ! x.on;
            else if (r == 2) x.accent = ! x.accent;
            else if (r == 3) x.tie = ! x.tie;
            else if (r == 4) x.slide = ! x.slide;
            else if (r == 9) x = Step {};
            else if (r >= 100 && r < 106) x.gate = gates[r - 100];
            else if (r >= 200 && r < 205) x.probability = probs[r - 200];
            else if (r >= 301 && r <= 304) x.ratchet = r - 300;
            else if (r >= 400 && r < 405) x.timing = tims[r - 400];
            else if (r >= 500 && r < 600) x.note = r - 500 - 48;
        }, s, true);
    });
}

// ======================================================================================
ArpPage::ArpPage (AlphaJunoProcessor& p)
    : processor (p),
      onBtn (p, ids::arpOn, "ARP ON"), holdBtn (p, ids::arpHold, "HOLD"), latchBtn (p, ids::arpLatch, "LATCH"),
      mode (p, ids::arpMode, "MODE"), division (p, ids::arpDivision, "DIVISION"), octaves (p, ids::arpOctaves, "OCTAVES"),
      gate (p, ids::arpGate, "GATE"), swing (p, ids::arpSwing, "SWING"), velocity (p, ids::arpVelocity, "VELOCITY"),
      length (p, ids::arpLength, "LENGTH"), grid (p)
{
    for (auto* c : std::initializer_list<Component*> { &arpPanel, &extraPanel, &seqPanel })
        addAndMakeVisible (c);
    onBtn.setAccent ("red");
    for (auto* c : std::initializer_list<Component*> { &onBtn, &holdBtn, &latchBtn, &mode, &division, &octaves, &gate, &swing,
                                                       &velocity, &length, &bpm, &tapBtn, &randomBtn, &lcd, &grid })
        addAndMakeVisible (c);

    clock.addItemList ({ "Internal clock", "Host sync", "MIDI clock in" }, 1);
    octDir.addItemList ({ "Oct up", "Oct down", "Oct up/down" }, 1);
    for (int i = 0; i < (int) Groove::NumGrooves; ++i) groove.addItem (String ("Groove: ") + grooveName ((Groove) i), i + 1);
    priority.addItemList ({ "Last note", "Lowest note", "Highest note" }, 1);
    routing.addItemList ({ "Out: Hardware", "Out: DAW", "Out: Both" }, 1);
    recMode.addItemList ({ "Rec off", "Rec real-time", "Rec step" }, 1);
    clock.setTooltip ("Clock source. Host sync follows the DAW transport; MIDI clock comes from the selected hardware input.");
    routing.setTooltip ("Where generated notes go. Hardware: directly to the Alpha Juno MIDI output (works in every host). "
                        "DAW: plugin MIDI output (host-dependent; Logic Pro AU instruments cannot output MIDI).");
    for (auto* c : { &clock, &octDir, &groove, &priority, &routing, &recMode }) addAndMakeVisible (c);

    clock.onChange    = [this] { applyExtras ([this] (Settings& s) { s.clock = (ClockSource) (clock.getSelectedId() - 1); }); };
    octDir.onChange   = [this] { applyExtras ([this] (Settings& s) { s.octaveDirection = (OctaveDirection) (octDir.getSelectedId() - 1); }); };
    groove.onChange   = [this] { applyExtras ([this] (Settings& s) { s.groove = (Groove) (groove.getSelectedId() - 1); }); };
    priority.onChange = [this] { applyExtras ([this] (Settings& s) { s.priority = (NotePriority) (priority.getSelectedId() - 1); }); };
    routing.onChange  = [this] { processor.routing = (AlphaJunoProcessor::Routing) (routing.getSelectedId() - 1); };
    recMode.onChange  = [this] { processor.setRecordMode ((AlphaJunoArpeggiator::RecordMode) (recMode.getSelectedId() - 1), overdub.getToggleState()); };

    for (auto* k : { &humanize, &timing, &velVar, &probability, &transpose, &repeats, &keyLow, &keyHigh, &rootNote })
        addAndMakeVisible (k);
    bpm.onChange         = [this] (double v) { applyExtras ([v] (Settings& s) { s.internalBpm = v; }); };
    humanize.onChange    = [this] (double v) { applyExtras ([v] (Settings& s) { s.humanizeMs = (float) v; s.humanizeVelocity = (float) v; }); };
    timing.onChange      = [this] (double v) { applyExtras ([v] (Settings& s) { s.timingOffsetMs = (float) v; }); };
    velVar.onChange      = [this] (double v) { applyExtras ([v] (Settings& s) { s.velocityVariation = (int) v; }); };
    probability.onChange = [this] (double v) { applyExtras ([v] (Settings& s) { s.noteProbability = (float) (v / 100.0); }); };
    transpose.onChange   = [this] (double v) { applyExtras ([v] (Settings& s) { s.transpose = (int) v; }); };
    repeats.onChange     = [this] (double v) { applyExtras ([v] (Settings& s) { s.repeats = (int) v; }); };
    keyLow.onChange      = [this] (double v) { applyExtras ([v] (Settings& s) { s.keyRangeLow = (int) v; }); };
    keyHigh.onChange     = [this] (double v) { applyExtras ([v] (Settings& s) { s.keyRangeHigh = (int) v; }); };
    rootNote.onChange    = [this] (double v) { applyExtras ([v] (Settings& s) { s.rootNote = (int) v; }); };

    for (auto* b : { &retrig, &legato, &velIn, &sustain, &freeRun, &overdub }) addAndMakeVisible (b);
    retrig.onClick  = [this] { applyExtras ([this] (Settings& s) { s.retrigger = retrig.getToggleState(); }); };
    legato.onClick  = [this] { applyExtras ([this] (Settings& s) { s.legato = legato.getToggleState(); }); };
    velIn.onClick   = [this] { applyExtras ([this] (Settings& s) { s.velocityFromInput = velIn.getToggleState(); }); };
    sustain.onClick = [this] { applyExtras ([this] (Settings& s) { s.sustainPedalHolds = sustain.getToggleState(); }); };
    freeRun.onClick = [this] { applyExtras ([this] (Settings& s) { s.playWithoutInput = freeRun.getToggleState(); }); };
    freeRun.setTooltip ("Custom Pattern mode runs from the ROOT note without held keys");
    overdub.onClick = [this] { processor.setRecordMode (processor.recordMode, overdub.getToggleState()); };

    tapBtn.onClick = [this] { processor.tap(); bpm.setValue (processor.arpExtras().internalBpm); };
    randomBtn.onClick = [this] { patternEdit ([] (Pattern& pt) { pt.randomize ((uint64_t) Time::getHighResolutionTicks(), 0.7f, 24); }); };

    // pattern toolbar
    patternBox.onChange = [this]
    {
        const int id = patternBox.getSelectedId();
        if (id > 0 && id - 1 < (int) patternMenuIndex.size()) { processor.selectPattern (patternMenuIndex[(size_t) id - 1]); refreshFromProcessor(); }
    };
    addAndMakeVisible (patternBox);
    fav.onClick = [this] { processor.patterns.setFavorite (processor.patterns.current(), fav.getToggleState()); processor.saveLibrary(); rebuildPatternMenu(); };
    saveAs.onClick = [this]
    {
        auto* w = new AlertWindow ("Save pattern", "Pattern name:", MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", processor.patterns.working().name + " user");
        StringArray cats;
        for (auto& c : patternCategories()) cats.add (c);
        w->addComboBox ("cat", cats, "Category");
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r != 1) return;
            auto* cb = w->getComboBoxComponent ("cat");
            const int idx = processor.patterns.saveWorkingAsNew (w->getTextEditorContents ("name").toStdString(), cb ? cb->getText().toStdString() : "Experimental");
            processor.saveLibrary();
            processor.selectPattern (idx);
            rebuildPatternMenu();
            refreshFromProcessor();
        }), true);
    };
    save.onClick = [this]
    {
        if (processor.patterns.overwriteCurrent()) { processor.saveLibrary(); processor.status ("Pattern saved"); }
        else processor.status ("Factory patterns cannot be overwritten - use SAVE AS");
    };
    dup.onClick = [this] { const int i = processor.patterns.duplicate (processor.patterns.current()); processor.saveLibrary(); processor.selectPattern (i); rebuildPatternMenu(); refreshFromProcessor(); };
    del.onClick = [this]
    {
        if (processor.patterns.remove (processor.patterns.current())) { processor.saveLibrary(); processor.selectPattern (0); rebuildPatternMenu(); refreshFromProcessor(); }
        else processor.status ("Factory patterns cannot be deleted");
    };
    imp.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Import pattern", File(), "*.ajpattern");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            if (auto pt = PatternManager::importPattern (fc.getResult().getFullPathName().toStdString()))
            {
                const int i = processor.patterns.addImported (*pt);
                processor.saveLibrary();
                processor.selectPattern (i);
                rebuildPatternMenu();
                refreshFromProcessor();
            }
        });
    };
    exp.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Export pattern", File(), "*.ajpattern");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& fc)
        {
            if (fc.getResult() != File())
                PatternManager::exportPattern (processor.patterns.working(), fc.getResult().withFileExtension ("ajpattern").getFullPathName().toStdString());
        });
    };
    rev.onClick  = [this] { patternEdit ([] (Pattern& pt) { pt.reverse(); }); };
    rotL.onClick = [this] { patternEdit ([] (Pattern& pt) { pt.rotate (-1); }); };
    rotR.onClick = [this] { patternEdit ([] (Pattern& pt) { pt.rotate (1); }); };
    shDn.onClick = [this] { patternEdit ([] (Pattern& pt) { pt.shiftNotes (-1); }); };
    shUp.onClick = [this] { patternEdit ([] (Pattern& pt) { pt.shiftNotes (1); }); };
    clr.onClick  = [this] { patternEdit ([] (Pattern& pt) { pt.clear(); }); };
    undoBtn.onClick = [this] { if (processor.patterns.undo()) { processor.pushPatternToEngine(); grid.repaint(); } };
    redoBtn.onClick = [this] { if (processor.patterns.redo()) { processor.pushPatternToEngine(); grid.repaint(); } };
    panic.setAccent ("red");
    panic.onClick = [this] { processor.sendAllNotesOff(); };
    for (auto* b : { &fav, &saveAs, &save, &dup, &del, &imp, &exp, &rev, &rotL, &rotR, &shDn, &shUp, &clr, &undoBtn, &redoBtn, &panic })
        addAndMakeVisible (b);

    chain.setTextToShowWhenEmpty ("Chain: e.g. 1,5,5,8", palette::labelDim);
    chain.setTooltip ("Pattern chain: pattern numbers (as listed) played one after another. Empty = current pattern only.");
    chain.onReturnKey = [this]
    {
        processor.patterns.chain.clear();
        for (auto& t : StringArray::fromTokens (chain.getText(), ",; ", ""))
            if (t.getIntValue() > 0) processor.patterns.chain.push_back (t.getIntValue() - 1);
        processor.pushPatternToEngine();
    };
    chain.onFocusLost = chain.onReturnKey;
    addAndMakeVisible (chain);

    rebuildPatternMenu();
    refreshFromProcessor();
    timerCallback();
    startTimerHz (30);
}

void ArpPage::applyExtras (const std::function<void (Settings&)>& f)
{
    auto s = processor.arpExtras();
    f (s);
    processor.setArpExtras (s);
}

void ArpPage::patternEdit (const std::function<void (Pattern&)>& f)
{
    processor.patterns.beginEdit ("Pattern edit");
    f (processor.patterns.editable());
    processor.pushPatternToEngine();
    grid.repaint();
}

void ArpPage::rebuildPatternMenu()
{
    patternBox.clear (dontSendNotification);
    patternMenuIndex.clear();
    int id = 1;
    for (auto& cat : patternCategories())
    {
        patternBox.addSectionHeading (cat);
        for (int i : processor.patterns.filter (cat, false))
        {
            const auto& pt = processor.patterns.get (i);
            patternBox.addItem (String (i + 1) + "  " + String (pt.name) + (pt.favorite ? "  *" : "") + (pt.factory ? "" : "  (user)"), id++);
            patternMenuIndex.push_back (i);
        }
    }
    // user patterns in custom categories
    for (int i = 0; i < processor.patterns.size(); ++i)
    {
        const auto& pt = processor.patterns.get (i);
        bool known = false;
        for (auto& c : patternCategories()) known = known || c == pt.category;
        if (! known) { patternBox.addItem (String (i + 1) + "  " + String (pt.name) + "  (user)", id++); patternMenuIndex.push_back (i); }
    }
    for (size_t k = 0; k < patternMenuIndex.size(); ++k)
        if (patternMenuIndex[k] == processor.patterns.current()) patternBox.setSelectedId ((int) k + 1, dontSendNotification);
}

void ArpPage::refreshFromProcessor()
{
    const auto s = processor.arpExtras();
    clock.setSelectedId ((int) s.clock + 1, dontSendNotification);
    octDir.setSelectedId ((int) s.octaveDirection + 1, dontSendNotification);
    groove.setSelectedId ((int) s.groove + 1, dontSendNotification);
    priority.setSelectedId ((int) s.priority + 1, dontSendNotification);
    routing.setSelectedId ((int) processor.routing.load() + 1, dontSendNotification);
    recMode.setSelectedId ((int) processor.recordMode + 1, dontSendNotification);
    bpm.setValue (s.internalBpm);
    humanize.setValue (s.humanizeMs);
    timing.setValue (s.timingOffsetMs);
    velVar.setValue (s.velocityVariation);
    probability.setValue (s.noteProbability * 100.0);
    transpose.setValue (s.transpose);
    repeats.setValue (s.repeats);
    keyLow.setValue (s.keyRangeLow);
    keyHigh.setValue (s.keyRangeHigh);
    rootNote.setValue (s.rootNote);
    retrig.setToggleState (s.retrigger, dontSendNotification);
    legato.setToggleState (s.legato, dontSendNotification);
    velIn.setToggleState (s.velocityFromInput, dontSendNotification);
    sustain.setToggleState (s.sustainPedalHolds, dontSendNotification);
    freeRun.setToggleState (s.playWithoutInput, dontSendNotification);
    overdub.setToggleState (processor.overdub, dontSendNotification);
    fav.setToggleState (processor.patterns.get (processor.patterns.current()).favorite, dontSendNotification);
    StringArray c;
    for (int i : processor.patterns.chain) c.add (String (i + 1));
    chain.setText (c.joinIntoString (","), false);
    rebuildPatternMenu();
    grid.repaint();
}

void ArpPage::timerCallback()
{
    grid.setPlayStep (processor.arp.currentStep());
    const auto act = processor.arp.noteActivityCounter();
    const auto s = processor.arpExtras();
    const char* clk = s.clock == ClockSource::Internal ? "INT" : s.clock == ClockSource::Host ? "HOST" : "MIDI CLK";
    const int note = processor.arp.lastNotePlayed();
    const int in = processor.arp.lastInputNote();
    auto name = [] (int n) { return n >= 0 ? MidiMessage::getMidiNoteName (n, true, true, 4) : String ("--"); };
    lcd.setText (String (processor.arp.currentBpm(), 1) + " BPM  " + clk + (processor.arp.isRunning() ? "  RUN" : "  STOP"),
                 "STEP " + String (processor.arp.currentStep() + 1) + "  IN " + name (in) + "  OUT " + name (note)
                 + (act != lastActivity ? "  *" : ""));
    lastActivity = act;
    // patterns may have been recorded into on the audio side
    if (processor.recordMode != AlphaJunoArpeggiator::RecordMode::Off) grid.repaint();
}

void ArpPage::paint (Graphics&) {}

void ArpPage::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (118);
    auto mid = r.removeFromTop (106);
    r.removeFromTop (4);
    arpPanel.setBounds (top);
    extraPanel.setBounds (mid);
    seqPanel.setBounds (r);

    // row 1: main arpeggiator controls
    auto a = arpPanel.content().translated (arpPanel.getX(), arpPanel.getY());
    auto buttons = a.removeFromLeft (92);
    const int bh = buttons.getHeight() / 3;
    onBtn.setBounds (buttons.removeFromTop (bh));
    holdBtn.setBounds (buttons.removeFromTop (bh));
    latchBtn.setBounds (buttons);
    auto lcdArea = a.removeFromRight (250);
    lcd.setBounds (lcdArea.removeFromTop (50).reduced (2));
    auto lcdBtns = lcdArea.removeFromTop (36);
    tapBtn.setBounds (lcdBtns.removeFromLeft (80));
    randomBtn.setBounds (lcdBtns.removeFromLeft (90));
    for (auto* c : std::initializer_list<Component*> { &mode, &division, &octaves, &gate, &swing, &velocity, &length, &bpm })
        c->setBounds (a.removeFromLeft (84));
    clock.setBounds (a.removeFromTop (28).reduced (4, 2));

    // row 2: extras
    auto b = extraPanel.content().translated (extraPanel.getX(), extraPanel.getY());
    auto combos = b.removeFromLeft (300);
    auto c1 = combos.removeFromTop (combos.getHeight() / 2);
    octDir.setBounds (c1.removeFromLeft (150).reduced (3, 6));
    groove.setBounds (c1.reduced (3, 6));
    priority.setBounds (combos.removeFromLeft (150).reduced (3, 6));
    routing.setBounds (combos.reduced (3, 6));
    for (auto* k : { &humanize, &timing, &velVar, &probability, &transpose, &repeats, &keyLow, &keyHigh, &rootNote })
        k->setBounds (b.removeFromLeft (66));
    auto toggles = b;
    auto t1 = toggles.removeFromTop (toggles.getHeight() / 2);
    retrig.setBounds (t1.removeFromLeft (t1.getWidth() / 3));
    legato.setBounds (t1.removeFromLeft (t1.getWidth() / 2));
    velIn.setBounds (t1);
    sustain.setBounds (toggles.removeFromLeft (toggles.getWidth() / 2));
    freeRun.setBounds (toggles);

    // sequencer
    auto s = seqPanel.content().translated (seqPanel.getX(), seqPanel.getY());
    auto bar = s.removeFromTop (30);
    patternBox.setBounds (bar.removeFromLeft (220).reduced (2, 3));
    for (auto* btn : { &fav, &saveAs, &save, &dup, &del, &imp, &exp, &rev, &rotL, &rotR, &shDn, &shUp, &clr, &undoBtn, &redoBtn })
        btn->setBounds (bar.removeFromLeft (btn == &fav ? 44 : 56));
    auto bar2 = s.removeFromBottom (28);
    recMode.setBounds (bar2.removeFromLeft (140).reduced (2, 2));
    overdub.setBounds (bar2.removeFromLeft (90));
    chain.setBounds (bar2.removeFromLeft (220).reduced (4, 3));
    panic.setBounds (bar2.removeFromRight (100));
    s.removeFromTop (2);
    grid.setBounds (s);
}
