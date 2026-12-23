// Reusable controls: Knob (rotary, attached to a parameter), CreamButton (backlit),
// LcdDisplay, SectionPanel.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AJLookAndFeel.h"

class AlphaJunoProcessor;

// --------------------------------------------------------------------------------------
/** Backlit cream-white button. The glow fades in 80-150 ms. */
class CreamButton : public juce::TextButton
{
public:
    explicit CreamButton (const juce::String& buttonText = {}, bool toggles = false);
    /** Jump straight to the lit/unlit level (no fade), e.g. before taking a snapshot. */
    void snapGlow();
    void setAccent (const juce::String& a)        { getProperties().set ("accent", a); repaint(); }
    /** Momentary light without toggle state (e.g. MIDI activity). */
    void flash();
    void setLit (bool b)                          { forcedLit = b; }

private:
    void updateGlow();
    std::unique_ptr<juce::VBlankAttachment> vblank;
    float glow = 0.0f;
    double flashUntil = 0.0;
    bool forcedLit = false;
};

// --------------------------------------------------------------------------------------
class LcdDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setText (const juce::String& top, const juce::String& bottom = {});
    void paint (juce::Graphics&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }
    std::function<void()> onDoubleClick;
    float textHeight = 18.0f;

private:
    juce::String line1, line2;
};

// --------------------------------------------------------------------------------------
class SectionPanel : public juce::Component
{
public:
    explicit SectionPanel (const juce::String& t) : title (t) { setInterceptsMouseClicks (false, true); }
    void paint (juce::Graphics&) override;
    juce::Rectangle<int> content() const          { return getLocalBounds().reduced (6).withTrimmedTop (18); }
    juce::String title;
};

// --------------------------------------------------------------------------------------
/** Rotary knob with engraved caption and value readout, attached to an APVTS parameter.
    Double-click: numeric entry. Right-click: reset to default.
    Shift + right-click: context menu (MIDI learn, lock, copy/paste, reset). */
class Knob : public juce::Component, private juce::Slider::Listener
{
public:
    Knob (AlphaJunoProcessor& proc, const juce::String& paramId, const juce::String& caption, bool large = false);
    ~Knob() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider& slider()                        { return knob; }
    /** Tone parameter index (0..35) or -1 for other parameters. */
    int toneId = -1;
    std::function<void()> onValueChange;

private:
    class KnobSlider : public juce::Slider
    {
    public:
        explicit KnobSlider (Knob& o) : owner (o) {}
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        Knob& owner;
    };

    void sliderValueChanged (juce::Slider*) override;
    void sliderDragStarted (juce::Slider*) override;
    void sliderDragEnded (juce::Slider*) override;
    void showMenu();
    void showNumericEntry();
    void resetToDefault();
    juce::String valueText() const;

    AlphaJunoProcessor& processor;
    juce::String paramId, caption;
    juce::RangedAudioParameter* param = nullptr;
    KnobSlider knob { *this };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    std::unique_ptr<juce::TextEditor> entry;
    bool large;
};

// --------------------------------------------------------------------------------------
/** Cream button attached to a boolean parameter. */
class ParamButton : public CreamButton
{
public:
    ParamButton (AlphaJunoProcessor& proc, const juce::String& paramId, const juce::String& text);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

/** Engraved caption above a control. */
void drawEngraved (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r,
                   juce::Justification j = juce::Justification::centred, float size = 10.5f);
