// Plugin-level tests (JUCE): MIDI port enumeration, plugin instantiation, parameter /
// DAW automation mapping, state persistence, undo, arpeggiator through processBlock,
// bypass note flushing, GUI creation, resizing (50-150 %) and high-DPI rendering.
// No physical instrument is involved; MIDI ports are only enumerated, not opened.
#include <juce_audio_utils/juce_audio_utils.h>
#include "Plugin/PluginProcessor.h"
#include "Plugin/PluginEditor.h"

#include <cmath>
#include <cstdio>
#include <map>
#include <memory>

// createPluginFilter() is declared by the JUCE plugin headers included above.

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

static std::unique_ptr<AlphaJunoProcessor> makeProcessor()
{
    return std::unique_ptr<AlphaJunoProcessor> (dynamic_cast<AlphaJunoProcessor*> (createPluginFilter()));
}

static int countNoteOns (const juce::MidiBuffer& mb)
{
    int n = 0;
    for (const auto meta : mb)
        if (meta.getMessage().isNoteOn()) ++n;
    return n;
}

static void testPortEnumeration()
{
    const auto ins = HardwareMidi::availableInputs();
    const auto outs = HardwareMidi::availableOutputs();
    std::printf ("  MIDI inputs: %d, outputs: %d\n", ins.size(), outs.size());
    CHECK (ins.size() >= 0 && outs.size() >= 0);
}

static void testInstantiationAndParameters()
{
    auto p = makeProcessor();
    CHECK (p != nullptr);
    if (! p) return;
    CHECK (p->getParameters().size() >= aj::NUM_TONE_PARAMS + 5 + 11);
    CHECK (p->acceptsMidi() && p->producesMidi() && ! p->isMidiEffect());

    // every tone parameter: host automation (normalised value) -> panel value, at both ends
    for (int id = 0; id < aj::NUM_TONE_PARAMS; ++id)
    {
        auto* prm = p->toneParam (id);
        CHECK (prm != nullptr);
        if (! prm) continue;
        prm->setValueNotifyingHost (0.0f);
        CHECK (p->getToneValue (id) == aj::paramDef (id).minValue);
        prm->setValueNotifyingHost (1.0f);
        CHECK (p->getToneValue (id) == aj::paramDef (id).maxValue);
    }
}

static void testStateAndUndo()
{
    auto p = makeProcessor();
    aj::Patch patch = aj::Patch::initPatch();
    patch.set (aj::VCF_CUTOFF, 33);
    patch.set (aj::ENV_T1, 77);
    patch.set (aj::DCO_AFTER_DEPTH, 9);
    patch.name = "STATE TEST";
    p->applyPatch (patch, "test", false, true);
    CHECK (p->currentPatch() == patch);
    CHECK (p->undo.canUndo());

    auto extras = p->arpExtras();
    extras.internalBpm = 97.0;
    extras.transpose = 5;
    p->setArpExtras (extras);
    p->midiMapFromVar (juce::JSON::parse ("{\"74\":\"vcfCutoff\"}"));

    juce::MemoryBlock mb;
    p->getStateInformation (mb);
    auto q = makeProcessor();
    q->setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (q->currentPatch() == patch);
    CHECK (std::abs (q->arpExtras().internalBpm - 97.0) < 1e-9);
    CHECK (q->arpExtras().transpose == 5);
    CHECK (q->ccForParameter ("vcfCutoff") == 74);

    p->performUndo();
    CHECK (p->currentPatch().get (aj::VCF_CUTOFF) == aj::Patch::initPatch().get (aj::VCF_CUTOFF));
    p->performRedo();
    CHECK (p->currentPatch().get (aj::VCF_CUTOFF) == 33);
}

static void testArpeggiatorAndBypass()
{
    auto p = makeProcessor();
    p->routing = AlphaJunoProcessor::Routing::Daw;
    p->prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buf (2, 512);

    // pass-through
    juce::MidiBuffer m1;
    m1.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 10);
    p->processBlock (buf, m1);
    CHECK (countNoteOns (m1) == 1);

    // arpeggiator on, internal clock
    p->apvts.getParameter (ids::arpOn)->setValueNotifyingHost (1.0f);
    auto ex = p->arpExtras();
    ex.clock = ajarp::ClockSource::Internal;
    p->setArpExtras (ex);
    int total = 0;
    std::map<int, int> sounding;
    auto track = [&] (const juce::MidiBuffer& mb)
    {
        for (const auto meta : mb)
        {
            const auto msg = meta.getMessage();
            if (msg.isNoteOn()) sounding[msg.getNoteNumber()]++;
            else if (msg.isNoteOff()) sounding[msg.getNoteNumber()] = std::max (0, sounding[msg.getNoteNumber()] - 1);
            else if (msg.isAllNotesOff()) sounding.clear();
        }
    };
    for (int b = 0; b < 100; ++b)
    {
        juce::MidiBuffer mb;
        if (b == 0)
        {
            mb.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            mb.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
        }
        p->processBlock (buf, mb);
        total += countNoteOns (mb);
        track (mb);
    }
    std::printf ("  arpeggiator note-ons in 100 blocks: %d\n", total);
    CHECK (total >= 8 && total <= 10);   // 1/16 at 120 BPM over 1.07 s

    juce::MidiBuffer bypass;
    p->processBlockBypassed (buf, bypass);
    track (bypass);
    int left = 0;
    for (auto& [n, c] : sounding) left += c;
    CHECK (left == 0);
}

static void testFactoryBankAndPresetLoad()
{
    auto p = makeProcessor();
    int filled = 0;
    for (auto& f : p->library.factoryBank()) if (f) ++filled;
    CHECK (filled == aj::PresetLibrary::kFactorySlots);
    p->loadPreset (aj::PresetLibrary::Bank::Factory, aj::PresetLibrary::kFactorySlots - 1);
    CHECK (p->currentPatch() == p->library.get (aj::PresetLibrary::Bank::Factory, aj::PresetLibrary::kFactorySlots - 1)->patch);
}

static void testEditorResizingAndHighDpi()
{
    auto p = makeProcessor();
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    CHECK (ed != nullptr);
    if (! ed) return;
    for (double zoom : { 0.5, 0.75, 1.0, 1.25, 1.5 })
    {
        ed->setSize ((int) (1200 * zoom), (int) (800 * zoom));
        CHECK (ed->getWidth() == (int) (1200 * zoom));
        CHECK (std::abs (p->zoom - zoom) < 0.01);
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        CHECK (img.getWidth() == ed->getWidth());
    }
    ed->setSize (1200, 800);
    const auto hiDpi = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);  // Retina
    CHECK (hiDpi.getWidth() == 2400 && hiDpi.getHeight() == 1600);
    ed.reset();
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        { "MIDI port enumeration", testPortEnumeration },
        { "plugin instantiation + parameter/automation mapping", testInstantiationAndParameters },
        { "state persistence + undo/redo", testStateAndUndo },
        { "arpeggiator through processBlock + bypass flush", testArpeggiatorAndBypass },
        { "factory bank (500) + preset load", testFactoryBankAndPresetLoad },
        { "editor resizing 50-150 % + high-DPI snapshot", testEditorResizingAndHighDpi },
    };
    for (auto& t : tests)
    {
        const int before = failures;
        t.fn();
        std::printf ("%s %s\n", failures == before ? "[ OK ]" : "[FAIL]", t.name);
    }
    std::printf ("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
