// Visual identity of ALPHA JUNO EDITOR: colours sampled from a photograph of the
// Roland Alpha Juno 2, black knurled rotary knobs, cream-white buttons with a discreet
// warm yellowish backlight, grey LCD display.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace palette
{
    const juce::Colour chassis     { 0xff2B2B29 };
    const juce::Colour panel       { 0xff343330 };
    const juce::Colour divider     { 0xff3F3E3B };
    const juce::Colour frame       { 0xff52514C };
    const juce::Colour frameLight  { 0xff5C5B56 };
    const juce::Colour knob        { 0xff1E1E1E };
    const juce::Colour label       { 0xffF2F0E6 };
    const juce::Colour labelDim    { 0xffA9A69C };
    const juce::Colour cream       { 0xffF7F5E3 };
    const juce::Colour creamHi     { 0xffFDF9ED };
    const juce::Colour glow        { 0xff73AEC3 };   // accent: knob arcs, step bars, envelope, highlights
    const juce::Colour backlight   { 0xffF2D27A };   // warm yellowish button backlight
    const juce::Colour lcdBg       { 0xff69665F };
    const juce::Colour lcdBgLight  { 0xff7A776E };
    const juce::Colour lcdText     { 0xff1E1E1E };
    const juce::Colour red         { 0xffE56050 };
    const juce::Colour blue        { 0xff73AEC3 };
}

namespace fonts
{
    juce::Font label (float size, bool bold = true);
    juce::Font lcd (float size);
}

class AJLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AJLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int height) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont (juce::Label&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;

    /** Glow level 0..1 stored by CreamButton in its properties ("glow"). */
    static float glowOf (juce::Button& b);
    /** Cap colour overrides: properties "accent" = "red" / "blue". */
    static void drawCreamCap (juce::Graphics& g, juce::Rectangle<float> r, float glow, bool down, juce::Colour capColour);
};
