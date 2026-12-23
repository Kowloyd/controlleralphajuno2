// ARPEGGIATOR page: arpeggiator controls, 16/32-step sequencer grid, pattern library.
#pragma once

#include "Controls.h"
#include "Arp/ArpTypes.h"

class AlphaJunoProcessor;

/** Rotary control for a non-automatable arpeggiator setting (stored in the state). */
class ValueKnob : public juce::Component
{
public:
    ValueKnob (const juce::String& caption, double min, double max, double step,
               std::function<juce::String (double)> toText = {});
    void resized() override;
    void paint (juce::Graphics&) override;
    void setValue (double v)                       { slider.setValue (v, juce::dontSendNotification); repaint(); }
    double getValue() const                        { return slider.getValue(); }
    std::function<void (double)> onChange;

private:
    juce::Slider slider;
    juce::String caption;
    std::function<juce::String (double)> toText;
};

class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepGrid (AlphaJunoProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void setPlayStep (int s)                       { if (s != playStep) { playStep = s; repaint(); } }

private:
    enum Lane { OnLane, VelocityLane, NoteLane, FlagLane, None };
    Lane laneAt (int y) const;
    int stepAt (int x) const;
    int length() const;
    juce::Rectangle<int> laneBounds (Lane) const;
    void edit (const std::function<void (ajarp::Step&)>& f, int step, bool newUndo);
    void stepMenu (int step);

    AlphaJunoProcessor& processor;
    int playStep = -1;
    int dragStep = -1;
    Lane dragLane = None;
    int dragStartNote = 0, dragStartY = 0;
    bool dragOnValue = true;
};

class ArpPage : public juce::Component, private juce::Timer
{
public:
    explicit ArpPage (AlphaJunoProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refreshFromProcessor();

private:
    void timerCallback() override;
    void rebuildPatternMenu();
    void applyExtras (const std::function<void (ajarp::Settings&)>& f);
    void patternEdit (const std::function<void (ajarp::Pattern&)>& f);

    AlphaJunoProcessor& processor;
    SectionPanel arpPanel { "ARPEGGIATOR" }, extraPanel { "TIMING / NOTES / ROUTING" }, seqPanel { "STEP SEQUENCER" };

    ParamButton onBtn, holdBtn, latchBtn;
    Knob mode, division, octaves, gate, swing, velocity, length;
    ValueKnob bpm { "BPM", 20, 300, 0.5, [] (double v) { return juce::String (v, 1); } };
    CreamButton tapBtn { "TAP" }, randomBtn { "RANDOM" };
    juce::ComboBox clock, octDir, groove, priority, routing, recMode;
    ValueKnob humanize { "HUMANIZE", 0, 30, 0.5, [] (double v) { return juce::String (v, 1) + "ms"; } };
    ValueKnob timing { "OFFSET", -50, 50, 0.5, [] (double v) { return juce::String (v, 1) + "ms"; } };
    ValueKnob velVar { "VEL VAR", 0, 64, 1 };
    ValueKnob probability { "PROB", 0, 100, 1, [] (double v) { return juce::String ((int) v) + "%"; } };
    ValueKnob transpose { "TRANSP", -24, 24, 1 };
    ValueKnob repeats { "REPEAT", 1, 8, 1 };
    ValueKnob keyLow { "KEY LO", 0, 127, 1, [] (double v) { return juce::MidiMessage::getMidiNoteName ((int) v, true, true, 4); } };
    ValueKnob keyHigh { "KEY HI", 0, 127, 1, [] (double v) { return juce::MidiMessage::getMidiNoteName ((int) v, true, true, 4); } };
    ValueKnob rootNote { "ROOT", 0, 127, 1, [] (double v) { return juce::MidiMessage::getMidiNoteName ((int) v, true, true, 4); } };
    CreamButton retrig { "RETRIG", true }, legato { "LEGATO", true }, velIn { "VEL IN", true },
                sustain { "PEDAL=HOLD", true }, freeRun { "FREE RUN", true }, overdub { "OVERDUB", true };

    juce::ComboBox patternBox;
    CreamButton fav { "FAV", true }, saveAs { "SAVE AS" }, save { "SAVE" }, dup { "DUP" }, del { "DEL" },
                imp { "IMPORT" }, exp { "EXPORT" }, rev { "REV" }, rotL { "ROT <" }, rotR { "ROT >" },
                shDn { "SHIFT -" }, shUp { "SHIFT +" }, clr { "CLEAR" }, undoBtn { "UNDO" }, redoBtn { "REDO" },
                panic { "ALL OFF" };
    juce::TextEditor chain;
    LcdDisplay lcd;
    StepGrid grid;
    std::unique_ptr<juce::FileChooser> chooser;
    uint32_t lastActivity = 0;
    std::vector<int> patternMenuIndex;
};
