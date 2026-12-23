#include "EnvelopeEditor.h"
#include "Controls.h"
#include "../Plugin/PluginProcessor.h"

using namespace juce;
using namespace aj;

namespace
{
    constexpr int kEnvIds[] = { ENV_T1, ENV_L1, ENV_T2, ENV_L2, ENV_T3, ENV_L3, ENV_T4, ENV_KEY_FOLLOW };
    constexpr float kSustainWidth = 0.14f; // fraction of the plot used to show the held sustain
}

EnvelopeEditor::EnvelopeEditor (AlphaJunoProcessor& p) : processor (p)
{
    for (int id : kEnvIds) processor.apvts.addParameterListener (paramDef (id).key, this);
    for (int id : { DCO_ENV_MODE, VCF_ENV_MODE, VCA_ENV_MODE }) processor.apvts.addParameterListener (paramDef (id).key, this);
    setTooltip ("Drag the points: horizontal = time, vertical = level. The same envelope drives DCO, VCF and VCA.");
}

EnvelopeEditor::~EnvelopeEditor()
{
    for (int id : kEnvIds) processor.apvts.removeParameterListener (paramDef (id).key, this);
    for (int id : { DCO_ENV_MODE, VCF_ENV_MODE, VCA_ENV_MODE }) processor.apvts.removeParameterListener (paramDef (id).key, this);
}

int EnvelopeEditor::value (int id) const { return processor.getToneValue (id); }

std::array<EnvelopeEditor::Pt, 5> EnvelopeEditor::points() const
{
    const auto r = plot();
    // four time segments share (1 - sustain) of the width, each at most a quarter
    const float seg = r.getWidth() * (1.0f - kSustainWidth) / 4.0f;
    auto tx = [&] (int id) { return seg * (float) value (id) / 127.0f; };
    auto ly = [&] (int id) { return r.getBottom() - r.getHeight() * (float) value (id) / 127.0f; };
    std::array<Pt, 5> p;
    p[0] = { r.getX(), r.getBottom() };
    p[1] = { p[0].x + tx (ENV_T1), ly (ENV_L1) };
    p[2] = { p[1].x + tx (ENV_T2), ly (ENV_L2) };
    p[3] = { p[2].x + tx (ENV_T3), ly (ENV_L3) };
    const float susEnd = p[3].x + r.getWidth() * kSustainWidth;
    p[4] = { susEnd + tx (ENV_T4), r.getBottom() };
    return p;
}

void EnvelopeEditor::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (palette::knob);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (palette::frame);
    g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);

    const auto r = plot();
    g.setColour (palette::divider);
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * i / 4.0f), r.getX(), r.getRight());

    const auto p = points();
    Path curve;
    curve.startNewSubPath (p[0].x, p[0].y);
    auto seg = [&] (Pt a, Pt c)
    {
        // gentle exponential-looking bend: control point biased towards the target level
        curve.quadraticTo (a.x + (c.x - a.x) * 0.35f, c.y, c.x, c.y);
    };
    seg (p[0], p[1]);
    seg (p[1], p[2]);
    seg (p[2], p[3]);
    const float susEnd = p[3].x + r.getWidth() * kSustainWidth;
    curve.lineTo (susEnd, p[3].y);
    seg ({ susEnd, p[3].y }, p[4]);

    Path fill (curve);
    fill.lineTo (p[4].x, r.getBottom());
    fill.lineTo (p[0].x, r.getBottom());
    fill.closeSubPath();
    g.setColour (palette::glow.withAlpha (0.07f));
    g.fillPath (fill);
    g.setColour (palette::glow.withAlpha (0.18f));
    g.strokePath (curve, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (palette::glow.withAlpha (0.9f));
    g.strokePath (curve, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));

    // sustain region
    g.setColour (palette::labelDim.withAlpha (0.25f));
    const float dash[] = { 3.0f, 3.0f };
    g.drawDashedLine (Line<float> (p[3].x, r.getY(), p[3].x, r.getBottom()), dash, 2, 0.8f);
    g.drawDashedLine (Line<float> (susEnd, r.getY(), susEnd, r.getBottom()), dash, 2, 0.8f);
    g.setFont (fonts::label (9.0f));
    g.setColour (palette::labelDim);
    g.drawText ("KEY OFF", Rectangle<float> (susEnd - 30, r.getY() - 12, 60, 10), Justification::centred);

    const char* names[] = { "", "T1/L1", "T2/L2", "T3/L3", "T4" };
    for (int i = 1; i < 5; ++i)
    {
        const bool hot = i == dragging || i == hover;
        const float s = hot ? 9.0f : 7.0f;
        g.setColour (hot ? palette::creamHi : palette::cream);
        g.fillEllipse (p[(size_t) i].x - s / 2, p[(size_t) i].y - s / 2, s, s);
        g.setColour (palette::glow.withAlpha (hot ? 0.5f : 0.2f));
        g.drawEllipse (p[(size_t) i].x - s, p[(size_t) i].y - s, s * 2, s * 2, 1.0f);
        if (hot)
        {
            g.setColour (palette::label);
            g.setFont (fonts::lcd (10.0f));
            String t = names[i];
            if (i == 1) t << "  " << value (ENV_T1) << " / " << value (ENV_L1);
            if (i == 2) t << "  " << value (ENV_T2) << " / " << value (ENV_L2);
            if (i == 3) t << "  " << value (ENV_T3) << " / " << value (ENV_L3);
            if (i == 4) t << "  " << value (ENV_T4);
            g.drawText (t, Rectangle<float> (p[(size_t) i].x - 60, p[(size_t) i].y - 22, 120, 12), Justification::centred);
        }
    }

    // ENV mode summary
    g.setFont (fonts::label (9.0f, false));
    g.setColour (palette::labelDim);
    const String modes = String ("DCO ") + formatValue (DCO_ENV_MODE, value (DCO_ENV_MODE))
                       + "   VCF " + formatValue (VCF_ENV_MODE, value (VCF_ENV_MODE))
                       + "   VCA " + formatValue (VCA_ENV_MODE, value (VCA_ENV_MODE));
    g.drawText (modes, getLocalBounds().reduced (8, 2).removeFromBottom (11), Justification::centredRight);
}

int EnvelopeEditor::pointAt (Point<float> pos) const
{
    const auto p = points();
    int best = -1;
    float bestD = 12.0f;
    for (int i = 4; i >= 1; --i)
    {
        const float d = pos.getDistanceFrom ({ p[(size_t) i].x, p[(size_t) i].y });
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void EnvelopeEditor::mouseMove (const MouseEvent& e)
{
    const int h = pointAt (e.position);
    if (h != hover) { hover = h; repaint(); }
}

void EnvelopeEditor::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        PopupMenu m;
        m.addItem (1, "Copy envelope");
        m.addItem (2, "Paste envelope", canPaste());
        m.addItem (3, "Reset envelope");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [this] (int r)
        {
            if (r == 1) copyEnvelope();
            if (r == 2) pasteEnvelope();
            if (r == 3) resetEnvelope();
        });
        return;
    }
    dragging = pointAt (e.position);
    if (dragging < 0) return;
    processor.undo.push (processor.currentPatch(), "Envelope", "envelope-drag");
    const int timeIds[] = { 0, ENV_T1, ENV_T2, ENV_T3, ENV_T4 };
    const int levelIds[] = { 0, ENV_L1, ENV_L2, ENV_L3, -1 };
    processor.toneParam (timeIds[dragging])->beginChangeGesture();
    if (levelIds[dragging] >= 0) processor.toneParam (levelIds[dragging])->beginChangeGesture();
}

void EnvelopeEditor::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    const auto r = plot();
    const auto p = points();
    const float seg = r.getWidth() * (1.0f - kSustainWidth) / 4.0f;
    const float prevX = dragging == 4 ? p[3].x + r.getWidth() * kSustainWidth : p[(size_t) dragging - 1].x;
    const int t = jlimit (0, 127, (int) std::lround ((e.position.x - prevX) / seg * 127.0f));
    const int l = jlimit (0, 127, (int) std::lround ((r.getBottom() - e.position.y) / r.getHeight() * 127.0f));

    auto set = [this] (int id, int v)
    {
        auto* prm = processor.toneParam (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v));
    };
    switch (dragging)
    {
        case 1: set (ENV_T1, t); set (ENV_L1, l); break;
        case 2: set (ENV_T2, t); set (ENV_L2, l); break;
        case 3: set (ENV_T3, t); set (ENV_L3, l); break;
        case 4: set (ENV_T4, t); break;
        default: break;
    }
    repaint();
}

void EnvelopeEditor::mouseUp (const MouseEvent&)
{
    if (dragging < 0) return;
    const int timeIds[] = { 0, ENV_T1, ENV_T2, ENV_T3, ENV_T4 };
    const int levelIds[] = { 0, ENV_L1, ENV_L2, ENV_L3, -1 };
    processor.toneParam (timeIds[dragging])->endChangeGesture();
    if (levelIds[dragging] >= 0) processor.toneParam (levelIds[dragging])->endChangeGesture();
    processor.undo.endGesture();
    dragging = -1;
    repaint();
}

void EnvelopeEditor::setParams (std::initializer_list<std::pair<int, int>> values)
{
    processor.undo.push (processor.currentPatch(), "Envelope");
    for (auto& [id, v] : values) processor.setToneValue (id, v);
    repaint();
}

void EnvelopeEditor::copyEnvelope()
{
    std::array<int, 8> c {};
    for (size_t i = 0; i < 8; ++i) c[i] = value (kEnvIds[i]);
    clipboard = c;
}

void EnvelopeEditor::pasteEnvelope()
{
    if (! clipboard) return;
    const auto& c = *clipboard;
    setParams ({ { ENV_T1, c[0] }, { ENV_L1, c[1] }, { ENV_T2, c[2] }, { ENV_L2, c[3] },
                 { ENV_T3, c[4] }, { ENV_L3, c[5] }, { ENV_T4, c[6] }, { ENV_KEY_FOLLOW, c[7] } });
}

void EnvelopeEditor::resetEnvelope()
{
    const auto i = Patch::initPatch();
    setParams ({ { ENV_T1, i.get (ENV_T1) }, { ENV_L1, i.get (ENV_L1) }, { ENV_T2, i.get (ENV_T2) }, { ENV_L2, i.get (ENV_L2) },
                 { ENV_T3, i.get (ENV_T3) }, { ENV_L3, i.get (ENV_L3) }, { ENV_T4, i.get (ENV_T4) }, { ENV_KEY_FOLLOW, i.get (ENV_KEY_FOLLOW) } });
}
