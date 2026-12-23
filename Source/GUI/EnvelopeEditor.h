// Visual editor for the Alpha Juno envelope: T1 L1 T2 L2 T3 L3 T4 (attack, break,
// decay, sustain level, release). The hardware has ONE envelope that drives DCO, VCF and
// VCA (each with its own ENV mode); this editor shows exactly that structure.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AJLookAndFeel.h"
#include <optional>

class AlphaJunoProcessor;

class EnvelopeEditor : public juce::Component,
                       public juce::SettableTooltipClient,
                       private juce::AudioProcessorValueTreeState::Listener,
                       private juce::AsyncUpdater
{
public:
    explicit EnvelopeEditor (AlphaJunoProcessor&);
    ~EnvelopeEditor() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    void copyEnvelope();
    void pasteEnvelope();
    void resetEnvelope();
    bool canPaste() const { return clipboard.has_value(); }

private:
    struct Pt { float x, y; };
    std::array<Pt, 5> points() const;      // start, P1, P2, P3(sustain start), end of release
    juce::Rectangle<float> plot() const    { return getLocalBounds().toFloat().reduced (12.0f, 14.0f); }
    int pointAt (juce::Point<float>) const;
    void setParams (std::initializer_list<std::pair<int, int>> values);
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override      { repaint(); }
    int value (int id) const;

    AlphaJunoProcessor& processor;
    int dragging = -1, hover = -1;
    std::optional<std::array<int, 8>> clipboard;
};
