#include "Controls.h"
#include "../Plugin/PluginProcessor.h"

using namespace juce;

void drawEngraved (Graphics& g, const String& text, Rectangle<int> r, Justification j, float size)
{
    g.setFont (fonts::label (size));
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawFittedText (text, r.translated (0, 1), j, 1, 0.85f);
    g.setColour (palette::label.withAlpha (0.92f));
    g.drawFittedText (text, r, j, 1, 0.85f);
}

// ======================================================================================
CreamButton::CreamButton (const String& buttonText, bool toggles) : TextButton (buttonText)
{
    setClickingTogglesState (toggles);
    getProperties().set ("glow", 0.0f);
    vblank = std::make_unique<VBlankAttachment> (this, [this] { updateGlow(); });
}

void CreamButton::snapGlow()
{
    glow = getToggleState() || forcedLit ? 1.0f : 0.0f;
    getProperties().set ("glow", glow);
    repaint();
}

void CreamButton::flash()
{
    flashUntil = Time::getMillisecondCounterHiRes() + 90.0;
}

void CreamButton::updateGlow()
{
    const bool lit = getToggleState() || forcedLit || Time::getMillisecondCounterHiRes() < flashUntil;
    const float target = lit ? 1.0f : 0.0f;
    if (std::abs (glow - target) < 0.001f) return;
    // ~120 ms fade at 60 Hz
    const float step = 1.0f / 7.0f;
    glow = target > glow ? jmin (target, glow + step) : jmax (target, glow - step);
    getProperties().set ("glow", glow);
    repaint();
}

// ======================================================================================
void LcdDisplay::setText (const String& top, const String& bottom)
{
    if (top == line1 && bottom == line2) return;
    line1 = top;
    line2 = bottom;
    repaint();
}

void LcdDisplay::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (r, 3.0f);
    auto glass = r.reduced (2.0f);
    ColourGradient grad (palette::lcdBgLight, glass.getX(), glass.getY(), palette::lcdBg, glass.getX(), glass.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (glass, 2.0f);
    // faint segment grid like a dot-matrix LCD
    g.setColour (Colours::black.withAlpha (0.04f));
    for (float x = glass.getX(); x < glass.getRight(); x += 3.0f) g.drawVerticalLine ((int) x, glass.getY(), glass.getBottom());

    auto text = glass.reduced (8.0f, 2.0f);
    g.setColour (palette::lcdText);
    if (line2.isEmpty())
    {
        g.setFont (fonts::lcd (textHeight));
        g.drawFittedText (line1, text.toNearestInt(), Justification::centredLeft, 1);
    }
    else
    {
        g.setFont (fonts::lcd (textHeight));
        g.drawFittedText (line1, text.removeFromTop (text.getHeight() * 0.55f).toNearestInt(), Justification::centredLeft, 1);
        g.setFont (fonts::lcd (textHeight * 0.65f));
        g.setColour (palette::lcdText.withAlpha (0.8f));
        g.drawFittedText (line2, text.toNearestInt(), Justification::centredLeft, 1);
    }
}

// ======================================================================================
void SectionPanel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (palette::panel);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (palette::frame);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.04f));
    g.drawLine (r.getX() + 4, r.getY() + 1, r.getRight() - 4, r.getY() + 1);

    auto strip = getLocalBounds().reduced (8, 3).removeFromTop (16);
    drawEngraved (g, title, strip, Justification::centredLeft, 11.5f);
    g.setColour (palette::divider);
    GlyphArrangement ga;
    ga.addLineOfText (fonts::label (11.5f), title, 0.0f, 0.0f);
    const int textW = (int) ga.getBoundingBox (0, -1, true).getWidth() + 14;
    g.drawHorizontalLine (strip.getCentreY(), (float) (strip.getX() + textW), (float) strip.getRight());
}

// ======================================================================================
Knob::Knob (AlphaJunoProcessor& p, const String& id, const String& cap, bool lg)
    : processor (p), paramId (id), caption (cap), large (lg)
{
    param = processor.apvts.getParameter (id);
    toneId = aj::paramIdFromKey (id.toStdString());
    knob.setSliderStyle (Slider::RotaryVerticalDrag);
    knob.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    knob.setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
    knob.setMouseDragSensitivity (large ? 220 : 170);
    knob.setVelocityBasedMode (false);
    knob.setScrollWheelEnabled (true);
    addAndMakeVisible (knob);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, id, knob);
    knob.addListener (this);
    if (param) knob.setTooltip (param->getName (64) + "  (double-click: type a value, right-click: reset, "
                                "shift+right-click or alt+click: menu with MIDI Learn)");
}

Knob::~Knob() { knob.removeListener (this); }

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (14);
    r.removeFromBottom (14);
    const int d = jmin (r.getWidth(), r.getHeight(), large ? 66 : 52);
    knob.setBounds (r.withSizeKeepingCentre (d, d));
    if (entry) entry->setBounds (getLocalBounds().removeFromBottom (18).reduced (4, 0));
}

String Knob::valueText() const
{
    if (! param) return {};
    if (toneId >= 0)
        return aj::formatValue (toneId, (int) std::lround (param->convertFrom0to1 (param->getValue())));
    return param->getCurrentValueAsText();
}

void Knob::paint (Graphics& g)
{
    drawEngraved (g, caption, getLocalBounds().removeFromTop (14));
    auto v = getLocalBounds().removeFromBottom (14).reduced (6, 0);
    g.setFont (fonts::lcd (11.0f));
    const bool active = knob.isMouseButtonDown() || knob.isMouseOverOrDragging();
    g.setColour (active ? palette::glow : palette::labelDim);
    g.drawFittedText (valueText(), v, Justification::centred, 1);
    const int cc = processor.ccForParameter (paramId);
    if (cc >= 0)
    {
        g.setColour (palette::blue.withAlpha (0.9f));
        g.setFont (fonts::label (8.5f));
        g.drawText ("CC" + String (cc), getLocalBounds().removeFromTop (26).removeFromRight (30), Justification::topRight);
    }
    if (toneId >= 0 && processor.randomizer.isLocked (toneId))
    {
        g.setColour (palette::red.withAlpha (0.9f));
        g.fillEllipse (2.0f, 16.0f, 5.0f, 5.0f);
    }
}

void Knob::sliderValueChanged (Slider*)
{
    repaint();
    if (onValueChange) onValueChange();
}

void Knob::sliderDragStarted (Slider*) { if (toneId >= 0) processor.beginGesture (toneId); }
void Knob::sliderDragEnded (Slider*)   { if (toneId >= 0) processor.endGesture (toneId); repaint(); }

void Knob::KnobSlider::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (e.mods.isShiftDown()) owner.showMenu();
        else owner.resetToDefault();
        return;
    }
    if (e.mods.isAltDown()) { owner.showMenu(); return; }
    Slider::mouseDown (e);
}

void Knob::KnobSlider::mouseDoubleClick (const MouseEvent&) { owner.showNumericEntry(); }

void Knob::resetToDefault()
{
    if (! param) return;
    if (toneId >= 0) processor.beginGesture (toneId);
    param->beginChangeGesture();
    param->setValueNotifyingHost (param->getDefaultValue());
    param->endChangeGesture();
    if (toneId >= 0) processor.endGesture (toneId);
    repaint();
}

void Knob::showNumericEntry()
{
    entry = std::make_unique<TextEditor>();
    entry->setFont (fonts::lcd (12.0f));
    entry->setJustification (Justification::centred);
    entry->setText (valueText(), false);
    entry->selectAll();
    addAndMakeVisible (*entry);
    resized();
    entry->grabKeyboardFocus();
    const SafePointer<Knob> safe (this);
    auto commit = [this, safe]
    {
        if (! entry || ! param) return;
        const auto text = entry->getText().trim();
        float v = param->getValueForText (text);
        if (toneId >= 0)
        {
            const auto& d = aj::paramDef (toneId);
            int iv = text.getIntValue();
            for (size_t i = 0; i < d.valueLabels.size(); ++i)
                if (text.equalsIgnoreCase (String (d.valueLabels[i]))) iv = d.minValue + (int) i;
            if (toneId == aj::DCO_PWM_RATE && text.startsWithIgnoreCase ("PW")) iv = 0;
            v = param->convertTo0to1 ((float) aj::clampParam (toneId, iv));
            processor.beginGesture (toneId);
        }
        param->beginChangeGesture();
        param->setValueNotifyingHost (v);
        param->endChangeGesture();
        if (toneId >= 0) processor.endGesture (toneId);
        MessageManager::callAsync ([sp = safe] { if (sp) { sp->entry.reset(); sp->repaint(); } });
    };
    entry->onReturnKey = commit;
    entry->onFocusLost = commit;
    entry->onEscapeKey = [safe] { MessageManager::callAsync ([sp = safe] { if (sp) sp->entry.reset(); }); };
}

void Knob::showMenu()
{
    PopupMenu m;
    m.addItem (1, "Reset to default");
    m.addSeparator();
    const bool learning = processor.learningParameter() == paramId;
    m.addItem (2, learning ? "MIDI Learn (waiting...)" : "MIDI Learn", true, learning);
    m.addItem (3, "Clear MIDI assignment", processor.ccForParameter (paramId) >= 0);
    if (toneId >= 0)
    {
        m.addSeparator();
        m.addItem (4, "Lock for randomizer", true, processor.randomizer.isLocked (toneId));
        m.addItem (5, "Copy value");
        m.addItem (6, "Paste value", SystemClipboard::getTextFromClipboard().containsOnly ("0123456789"));
        const auto& d = aj::paramDef (toneId);
        m.addSeparator();
        m.addSectionHeader (String ("IPR #") + String (d.id) + "  " + d.lcd + "  - sent to the Alpha Juno as SysEx");
    }
    else
        m.addSectionHeader ("Sent as a MIDI channel message / editor control");

    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [this] (int r)
    {
        if (! param) return;
        switch (r)
        {
            case 1: resetToDefault(); break;
            case 2: processor.startMidiLearn (paramId); break;
            case 3: processor.clearMidiLearn (paramId); break;
            case 4: processor.randomizer.setLocked (toneId, ! processor.randomizer.isLocked (toneId)); break;
            case 5: SystemClipboard::copyTextToClipboard (String (processor.getToneValue (toneId))); break;
            case 6:
                processor.beginGesture (toneId);
                processor.setToneValue (toneId, SystemClipboard::getTextFromClipboard().getIntValue());
                processor.endGesture (toneId);
                break;
            default: break;
        }
        repaint();
    });
}

// ======================================================================================
ParamButton::ParamButton (AlphaJunoProcessor& proc, const String& paramId, const String& buttonText)
    : CreamButton (buttonText, true)
{
    attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, paramId, *this);
}
