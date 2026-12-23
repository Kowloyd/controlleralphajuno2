#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "../GUI/AJLookAndFeel.h"
#include "../GUI/Controls.h"
#include "../GUI/EnvelopeEditor.h"
#include "../GUI/BottomPanels.h"
#include "../GUI/ArpPage.h"

/** Main sound-editing page: DCO, VCF, VCA, LFO / CHORUS, ENVELOPE, PERFORMANCE. */
class SoundEditorPage : public juce::Component
{
public:
    explicit SoundEditorPage (AlphaJunoProcessor&);
    void resized() override;

private:
    Knob& add (const juce::String& id, const juce::String& caption, bool large = false);
    void placeRow (std::initializer_list<juce::Component*> items, juce::Rectangle<int> area, int cellW);

    AlphaJunoProcessor& processor;
    SectionPanel dco { "DCO" }, vcf { "VCF" }, vca { "VCA" }, lfo { "LFO / CHORUS" }, env { "ENVELOPE" }, perf { "PERFORMANCE" };
    juce::OwnedArray<Knob> knobs;
    std::map<juce::String, Knob*> byId;
    ParamButton chorus, portamento, hold;
    EnvelopeEditor envelope;
    CreamButton envCopy { "COPY" }, envPaste { "PASTE" }, envReset { "RESET" },
                allOff { "ALL OFF" }, polyOn { "POLY" }, monoOn { "MONO" }, sendPatch { "SEND" };
};

class AlphaJunoEditor : public juce::AudioProcessorEditor,
                        private juce::Timer
{
public:
    explicit AlphaJunoEditor (AlphaJunoProcessor&);
    ~AlphaJunoEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    class Content : public juce::Component
    {
    public:
        explicit Content (AlphaJunoEditor& e) : owner (e) {}
        void paint (juce::Graphics&) override;
        void resized() override;
        AlphaJunoEditor& owner;
    };

    void timerCallback() override;
    void refreshDeviceLists();
    void showSettings();
    void showPage (int p);
    void renamePatch();
    void stepPreset (int delta);
    void setZoom (double z);

    AlphaJunoProcessor& processor;
    AJLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    Content content { *this };

    // header
    LcdDisplay presetLcd;
    CreamButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" }, undoBtn { "UNDO" }, redoBtn { "REDO" },
                settingsBtn { "SETTINGS" }, editorPage { "EDITOR", true }, arpPage { "ARPEGGIATOR", true },
                midiLed { "MIDI" };
    juce::ComboBox modelBox, inBox, outBox, channelBox;
    juce::String statusLine, statusMessage;
    double statusMessageTime = 0;

    SoundEditorPage soundPage;
    ArpPage arpPageComp;
    BottomSection bottom;
    juce::Array<juce::MidiDeviceInfo> inputs, outputs;

    static constexpr int kWidth = 1200, kHeight = 800;
};
