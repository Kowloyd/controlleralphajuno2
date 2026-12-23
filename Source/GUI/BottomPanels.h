// Bottom section: Preset Browser, Random Generator, A/B Comparison, MIDI Monitor,
// Hardware Synchronization.
#pragma once

#include "Controls.h"
#include "Core/PresetLibrary.h"

class AlphaJunoProcessor;

// --------------------------------------------------------------------------------------
class PresetBrowserPanel : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowserPanel (AlphaJunoProcessor&);
    ~PresetBrowserPanel() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();

private:
    int getNumRows() override { return (int) entries.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override {}
    const aj::PresetLibrary::Entry* selected() const;
    std::vector<aj::PresetLibrary::Entry> selection() const;

    void doLoad();
    void doSaveNew();
    void doOverwrite();
    void doRename();
    void doDuplicate();
    void doDelete();
    void doFavorite();
    void doCategory();
    void doTags();
    void doImport();
    void doExport();
    void doExportBank();

    AlphaJunoProcessor& processor;
    juce::TextEditor search;
    juce::ComboBox category, bank, sort;
    CreamButton favOnly { "FAV", true }, recent { "RECENT", true };
    juce::ListBox list;
    CreamButton load { "LOAD" }, saveNew { "SAVE NEW" }, overwrite { "OVERWRITE" }, rename { "RENAME" },
                duplicate { "DUPLICATE" }, remove { "DELETE" }, favorite { "FAVORITE" }, setCat { "CATEGORY" },
                tags { "TAGS" }, importBtn { "IMPORT" }, exportBtn { "EXPORT" }, exportBank { "EXPORT BANK" };
    std::vector<aj::PresetLibrary::Entry> entries;
    std::unique_ptr<juce::FileChooser> chooser;
};

// --------------------------------------------------------------------------------------
class RandomPanel : public juce::Component
{
public:
    explicit RandomPanel (AlphaJunoProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refreshLocks();

private:
    AlphaJunoProcessor& processor;
    juce::OwnedArray<CreamButton> targets;
    juce::ComboBox intensity;
    CreamButton generate { "RANDOMIZE" }, undoBtn { "UNDO" }, redoBtn { "REDO" }, clearLocks { "CLEAR LOCKS" };
    juce::OwnedArray<CreamButton> locks;
    int target = 0;
};

// --------------------------------------------------------------------------------------
class ABPanel : public juce::Component, private juce::Timer
{
public:
    explicit ABPanel (AlphaJunoProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    AlphaJunoProcessor& processor;
    CreamButton a { "A", true }, b { "B", true }, aToB { "COPY A > B" }, bToA { "COPY B > A" },
                compare { "COMPARE", true }, restore { "RESTORE" }, saveA { "SAVE A" }, saveB { "SAVE B" };
    LcdDisplay lcd;
};

// --------------------------------------------------------------------------------------
class MidiMonitorPanel : public juce::Component, private juce::Timer
{
public:
    explicit MidiMonitorPanel (AlphaJunoProcessor&);
    void resized() override;

private:
    void timerCallback() override;
    AlphaJunoProcessor& processor;
    juce::TextEditor text;
    CreamButton pause { "PAUSE", true }, clear { "CLEAR" }, hex { "HEX", true }, sensing { "ACT. SENSE", true };
    juce::StringArray lines;
};

// --------------------------------------------------------------------------------------
class SyncPanel : public juce::Component, private juce::Timer
{
public:
    explicit SyncPanel (AlphaJunoProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    AlphaJunoProcessor& processor;
    CreamButton sendPatch { "SEND PATCH" }, syncHw { "SYNC HARDWARE" }, syncSw { "SYNC SOFTWARE" },
                compareBtn { "COMPARE" }, manual { "MANUAL SYNC", true }, autoLoad { "AUTO ON LOAD", true },
                acceptHw { "ACCEPT HW EDITS", true }, importBank { "IMPORT BANK" }, saveBank { "SAVE BANK .SYX" },
                prepareBank { "OFFER BANK" }, allOff { "ALL NOTES OFF" }, polyOn { "POLY ON" },
                localOn { "LOCAL ON", true };
    juce::ComboBox program;
    aj::InstrumentModel shownModel = aj::InstrumentModel::AlphaJuno2;
    juce::TextEditor info;
    juce::String capabilities;
    juce::String stateText;
    std::unique_ptr<juce::FileChooser> chooser;
};

// --------------------------------------------------------------------------------------
class BottomSection : public juce::Component
{
public:
    explicit BottomSection (AlphaJunoProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void show (int index);
    PresetBrowserPanel presets;
    RandomPanel random;

private:
    ABPanel abPanel;
    MidiMonitorPanel monitor;
    SyncPanel syncPanel;
    juce::OwnedArray<CreamButton> tabs;
    int current = 0;
};
