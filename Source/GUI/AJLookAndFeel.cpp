#include "AJLookAndFeel.h"

using namespace juce;

namespace fonts
{
    Font label (float size, bool bold)
    {
        return Font (FontOptions (size, bold ? Font::bold : Font::plain)).withExtraKerningFactor (0.06f);
    }

    Font lcd (float size)
    {
        return Font (FontOptions (Font::getDefaultMonospacedFontName(), size, Font::bold));
    }
}

AJLookAndFeel::AJLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, palette::chassis);
    setColour (Label::textColourId, palette::label);
    setColour (Slider::textBoxTextColourId, palette::label);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (ComboBox::backgroundColourId, palette::knob);
    setColour (ComboBox::textColourId, palette::label);
    setColour (ComboBox::outlineColourId, palette::frame);
    setColour (ComboBox::arrowColourId, palette::labelDim);
    setColour (PopupMenu::backgroundColourId, palette::panel);
    setColour (PopupMenu::textColourId, palette::label);
    setColour (PopupMenu::highlightedBackgroundColourId, palette::glow.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, palette::creamHi);
    setColour (TextEditor::backgroundColourId, palette::knob);
    setColour (TextEditor::textColourId, palette::label);
    setColour (TextEditor::outlineColourId, palette::frame);
    setColour (TextEditor::focusedOutlineColourId, palette::glow.withAlpha (0.6f));
    setColour (TextEditor::highlightColourId, palette::glow.withAlpha (0.3f));
    setColour (CaretComponent::caretColourId, palette::glow);
    setColour (ListBox::backgroundColourId, palette::knob);
    setColour (ListBox::outlineColourId, palette::frame);
    setColour (ScrollBar::thumbColourId, palette::frameLight);
    setColour (TooltipWindow::backgroundColourId, palette::panel);
    setColour (TooltipWindow::textColourId, palette::label);
    setColour (TooltipWindow::outlineColourId, palette::frame);
    setColour (AlertWindow::backgroundColourId, palette::panel);
    setColour (AlertWindow::textColourId, palette::label);
    setColour (AlertWindow::outlineColourId, palette::frame);
    setColour (ToggleButton::textColourId, palette::label);
    setColour (ToggleButton::tickColourId, palette::glow);
    setColour (ToggleButton::tickDisabledColourId, palette::labelDim);
}

// --------------------------------------------------------------------------------------
void AJLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                      float a0, float a1, Slider& s)
{
    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float outer = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float arcR = outer - 1.5f;
    const float r = outer - 6.0f;              // knob cap radius
    const float angle = a0 + pos * (a1 - a0);
    const bool enabled = s.isEnabled();

    // value arc: track + lit part with a soft warm halo
    Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
    g.setColour (palette::divider.brighter (0.15f));
    g.strokePath (track, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));

    if (pos > 0.0f && enabled)
    {
        Path lit;
        lit.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, angle, true);
        g.setColour (palette::glow.withAlpha (0.14f));
        g.strokePath (lit, PathStrokeType (6.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (palette::glow.withAlpha (0.85f));
        g.strokePath (lit, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // drop shadow
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - r, c.y - r + 2.0f, r * 2.0f, r * 2.0f);

    // knurled rim
    g.setColour (palette::knob);
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    const int teeth = jlimit (24, 60, (int) (r * 2.2f));
    for (int i = 0; i < teeth; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / (float) teeth;
        const Point<float> p1 = c.getPointOnCircumference (r - 0.5f, a);
        const Point<float> p2 = c.getPointOnCircumference (r - 3.2f, a);
        g.setColour ((i & 1) ? Colour (0xff111111) : Colour (0xff2E2E2C));
        g.drawLine ({ p1, p2 }, 1.1f);
    }

    // slightly concave top: subtle, inverted shading
    const float top = r - 3.6f;
    ColourGradient concave (Colour (0xff141414), c.x, c.y - top, Colour (0xff272726), c.x, c.y + top, false);
    g.setGradientFill (concave);
    g.fillEllipse (c.x - top, c.y - top, top * 2.0f, top * 2.0f);
    g.setColour (Colour (0xff0C0C0C));
    g.drawEllipse (c.x - top, c.y - top, top * 2.0f, top * 2.0f, 0.8f);

    // position line
    const Point<float> i1 = c.getPointOnCircumference (top * 0.30f, angle);
    const Point<float> i2 = c.getPointOnCircumference (top * 0.92f, angle);
    g.setColour ((enabled ? palette::label : palette::labelDim).withAlpha (0.95f));
    g.drawLine ({ i1, i2 }, jmax (1.6f, r * 0.08f));

    // stepped (detented) knobs show tick marks for their positions
    const double interval = s.getInterval();
    const double range = s.getMaximum() - s.getMinimum();
    if (interval > 0 && range / interval <= 12.0)
    {
        const int steps = (int) std::lround (range / interval);
        for (int i = 0; i <= steps; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / (float) jmax (1, steps);
            g.setColour (palette::labelDim.withAlpha (0.8f));
            g.fillEllipse (Rectangle<float> (2.0f, 2.0f).withCentre (c.getPointOnCircumference (arcR + 3.5f, a)));
        }
    }
}

// --------------------------------------------------------------------------------------
float AJLookAndFeel::glowOf (Button& b)
{
    if (b.getProperties().contains ("glow")) return (float) b.getProperties()["glow"];
    return b.getToggleState() ? 1.0f : 0.0f;
}

void AJLookAndFeel::drawCreamCap (Graphics& g, Rectangle<float> r, float glow, bool down, Colour cap)
{
    // warm yellowish backlight: clearly visible halo, ~15 % when off, ~90 % when on
    const float intensity = jmap (glow, 0.0f, 1.0f, 0.15f, 0.90f);
    for (int i = 5; i >= 1; --i)
    {
        g.setColour (palette::backlight.withAlpha (intensity * 0.34f * (6 - i) / 5.0f));
        g.fillRoundedRectangle (r.expanded ((float) i * 1.05f), 3.0f + (float) i);
    }

    auto capR = down ? r.translated (0.0f, 1.0f) : r;
    auto base = down ? cap.darker (0.08f) : cap;
    // light shining through the cap warms it
    base = base.interpolatedWith (palette::backlight, glow * 0.32f);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), 2.5f);
    g.setColour (base);
    g.fillRoundedRectangle (capR, 2.5f);

    // inner glow along the cap edges when lit
    if (glow > 0.01f)
    {
        ColourGradient inner (palette::backlight.withAlpha (0.0f), capR.getCentreX(), capR.getCentreY(),
                              palette::backlight.withAlpha (0.45f * glow), capR.getX(), capR.getY(), true);
        g.setGradientFill (inner);
        g.fillRoundedRectangle (capR, 2.5f);
    }

    g.setColour (Colours::white.withAlpha (0.35f));
    g.drawLine (capR.getX() + 2.0f, capR.getY() + 0.8f, capR.getRight() - 2.0f, capR.getY() + 0.8f, 0.8f);
    g.setColour (glow > 0.01f ? palette::backlight.withAlpha (0.35f + 0.4f * glow) : Colours::black.withAlpha (0.18f));
    g.drawRoundedRectangle (capR, 2.5f, glow > 0.01f ? 1.2f : 0.8f);
}

void AJLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (5.0f);   // room for the halo
    Colour cap = palette::cream;
    const auto accent = b.getProperties()["accent"].toString();
    if (accent == "red") cap = palette::red;
    if (accent == "blue") cap = palette::blue;
    if (! b.isEnabled()) cap = cap.withMultipliedSaturation (0.3f).darker (0.4f);
    if (over && ! down) cap = cap.brighter (0.03f);
    drawCreamCap (g, r, b.isEnabled() ? glowOf (b) : 0.0f, down, cap);
}

void AJLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    auto r = b.getLocalBounds().reduced (6, 4);
    if (down) r.translate (0, 1);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.isEnabled() ? palette::chassis : palette::labelDim);
    g.drawFittedText (b.getButtonText(), r, Justification::centred, 1, 0.8f);
}

Font AJLookAndFeel::getTextButtonFont (TextButton&, int h)
{
    return fonts::label (jlimit (9.0f, 12.5f, (float) h * 0.42f));
}

// --------------------------------------------------------------------------------------
void AJLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (palette::knob);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (box.hasKeyboardFocus (true) ? palette::glow.withAlpha (0.5f) : palette::frame);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    Path arrow;
    const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (palette::labelDim);
    g.fillPath (arrow);
}

Font AJLookAndFeel::getComboBoxFont (ComboBox&)       { return fonts::label (12.0f, false); }
Font AJLookAndFeel::getPopupMenuFont()                 { return fonts::label (13.0f, false); }
Font AJLookAndFeel::getLabelFont (Label& l)            { return l.getFont(); }

void AJLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void AJLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                      Slider::SliderStyle style, Slider& s)
{
    // used only for small horizontal value bars (step editor); knobs are the main controls
    if (style != Slider::LinearBar && style != Slider::LinearBarVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    g.setColour (palette::knob);
    g.fillRect (r);
    g.setColour (palette::glow.withAlpha (0.55f));
    if (style == Slider::LinearBar) g.fillRect (r.withRight (pos));
    else g.fillRect (r.withTop (pos));
}

void AJLookAndFeel::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    g.fillAll (palette::panel);
    g.setColour (palette::frame);
    g.drawRect (0, 0, w, h);
    g.setColour (palette::label);
    g.setFont (fonts::label (12.0f, false));
    g.drawFittedText (text, Rectangle<int> (w, h).reduced (6, 3), Justification::centredLeft, 4);
}
