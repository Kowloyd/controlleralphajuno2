#include "BottomPanels.h"
#include "../Plugin/PluginProcessor.h"

using namespace juce;
using namespace aj;

namespace
{
    void askText (const String& title, const String& message, const String& initial, std::function<void (String)> done)
    {
        auto* w = new AlertWindow (title, message, MessageBoxIconType::NoIcon);
        w->addTextEditor ("value", initial);
        w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([w, done] (int r)
        {
            if (r == 1) done (w->getTextEditorContents ("value"));
        }), true);
    }

    String programName (int p, InstrumentModel model)
    {
        const bool upper = p >= 64;
        const int n = p % 64;
        const String group = model == InstrumentModel::MKS50 ? (upper ? "PATCH B " : "PATCH A ")
                                                             : (upper ? "PRESET " : "MEMORY ");
        return group + String (n / 8 + 1) + String (n % 8 + 1);
    }

    void layoutButtonGrid (juce::Array<Component*> buttons, Rectangle<int> area, int cols, int rowH)
    {
        const int w = area.getWidth() / cols;
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setBounds (area.getX() + (i % cols) * w, area.getY() + (i / cols) * rowH, w, rowH);
    }
}

// ======================================================================================
// Preset browser
PresetBrowserPanel::PresetBrowserPanel (AlphaJunoProcessor& p) : processor (p)
{
    search.setTextToShowWhenEmpty ("Search name, tag, category...", palette::labelDim);
    search.onTextChange = [this] { refresh(); };
    addAndMakeVisible (search);

    category.addItem ("All categories", 1);
    int id = 2;
    for (auto& c : processor.library.allCategories()) category.addItem (c, id++);
    category.setSelectedId (1, dontSendNotification);
    category.onChange = [this] { refresh(); };
    bank.addItemList ({ "All banks", "Factory", "User", "Files" }, 1);
    bank.setSelectedId (1, dontSendNotification);
    bank.onChange = [this] { refresh(); };
    sort.addItemList ({ "Sort: Name", "Sort: Category", "Sort: Date", "Sort: Recent" }, 1);
    sort.setSelectedId (1, dontSendNotification);
    sort.onChange = [this] { refresh(); };
    for (auto* c : { &category, &bank, &sort }) addAndMakeVisible (c);
    favOnly.onClick = [this] { refresh(); };
    recent.onClick = [this] { refresh(); };
    addAndMakeVisible (favOnly);
    addAndMakeVisible (recent);

    list.setModel (this);
    list.setRowHeight (19);
    list.setMultipleSelectionEnabled (true);
    list.setColour (ListBox::backgroundColourId, palette::knob);
    addAndMakeVisible (list);

    load.onClick = [this] { doLoad(); };
    saveNew.onClick = [this] { doSaveNew(); };
    overwrite.onClick = [this] { doOverwrite(); };
    rename.onClick = [this] { doRename(); };
    duplicate.onClick = [this] { doDuplicate(); };
    remove.onClick = [this] { doDelete(); };
    favorite.onClick = [this] { doFavorite(); };
    setCat.onClick = [this] { doCategory(); };
    tags.onClick = [this] { doTags(); };
    importBtn.onClick = [this] { doImport(); };
    exportBtn.onClick = [this] { doExport(); };
    exportBank.onClick = [this] { doExportBank(); };
    saveNew.setAccent ("red");
    for (auto* b : { &load, &saveNew, &overwrite, &rename, &duplicate, &remove, &favorite, &setCat, &tags, &importBtn, &exportBtn, &exportBank })
        addAndMakeVisible (b);
    exportBank.setTooltip ("Export up to 64 selected presets as a Bulk Dump .syx (16 BLD messages)");
    importBtn.setTooltip ("Import .ajpreset or .syx (APR, Bulk Dump and handshake DAT data)");
    processor.library.onChange = [safe = SafePointer<PresetBrowserPanel> (this)]
    {
        MessageManager::callAsync ([sp = safe] { if (sp) sp->refresh(); });
    };
    refresh();
}

PresetBrowserPanel::~PresetBrowserPanel()
{
    processor.library.onChange = nullptr;
    list.setModel (nullptr);
}

void PresetBrowserPanel::paint (Graphics&) {}

void PresetBrowserPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    auto right = r.removeFromRight (330);
    auto top = r.removeFromTop (26);
    search.setBounds (top.removeFromLeft (top.getWidth() - 470).reduced (0, 2));
    top.removeFromLeft (6);
    category.setBounds (top.removeFromLeft (130).reduced (2));
    bank.setBounds (top.removeFromLeft (100).reduced (2));
    sort.setBounds (top.removeFromLeft (110).reduced (2));
    favOnly.setBounds (top.removeFromLeft (60));
    recent.setBounds (top.removeFromLeft (70));
    r.removeFromTop (4);
    list.setBounds (r);
    right.removeFromLeft (8);
    layoutButtonGrid ({ &load, &saveNew, &overwrite, &rename, &duplicate, &remove, &favorite, &setCat, &tags, &importBtn, &exportBtn, &exportBank },
                      right, 3, 30);
}

void PresetBrowserPanel::refresh()
{
    PresetLibrary::Query q;
    q.text = search.getText().toStdString();
    if (category.getSelectedId() > 1) q.category = category.getText().toStdString();
    if (bank.getSelectedId() > 1) q.bank = (PresetLibrary::Bank) (bank.getSelectedId() - 2);
    q.favoritesOnly = favOnly.getToggleState();
    q.sort = (PresetLibrary::SortBy) (sort.getSelectedId() - 1);
    q.descending = q.sort == PresetLibrary::SortBy::Created || q.sort == PresetLibrary::SortBy::LastUsed;
    entries = recent.getToggleState() ? processor.library.recentlyUsed (50) : processor.library.search (q);
    list.updateContent();
    list.repaint();
}

void PresetBrowserPanel::paintListBoxItem (int row, Graphics& g, int w, int h, bool sel)
{
    if (row < 0 || row >= (int) entries.size()) return;
    const auto& e = entries[(size_t) row];
    if (sel) { g.setColour (palette::glow.withAlpha (0.18f)); g.fillRect (0, 0, w, h); }
    const bool loaded = processor.loadedPreset.bank == e.bank && processor.loadedPreset.slot == e.slot;
    g.setFont (fonts::lcd (12.0f));
    g.setColour (loaded ? palette::glow : palette::label);
    const char* b = e.bank == PresetLibrary::Bank::Factory ? "F" : e.bank == PresetLibrary::Bank::User ? "U" : "X";
    g.drawText (String (b) + String (e.slot + 1).paddedLeft ('0', 3), 6, 0, 46, h, Justification::centredLeft);
    g.drawText (String (e.preset->patch.name), 56, 0, 120, h, Justification::centredLeft);
    g.setFont (fonts::label (11.0f, false));
    g.setColour (palette::labelDim);
    g.drawText (e.preset->category, 180, 0, 110, h, Justification::centredLeft);
    StringArray t;
    for (auto& s : e.preset->tags) t.add (s);
    g.drawText (t.joinIntoString (", "), 292, 0, w - 330, h, Justification::centredLeft);
    if (e.preset->favorite)
    {
        g.setColour (palette::glow);
        g.drawText ("FAV", w - 36, 0, 30, h, Justification::centredRight);
    }
}

void PresetBrowserPanel::listBoxItemDoubleClicked (int, const MouseEvent&) { doLoad(); }

const PresetLibrary::Entry* PresetBrowserPanel::selected() const
{
    const int r = list.getSelectedRow();
    return r >= 0 && r < (int) entries.size() ? &entries[(size_t) r] : nullptr;
}

std::vector<PresetLibrary::Entry> PresetBrowserPanel::selection() const
{
    std::vector<PresetLibrary::Entry> out;
    const auto rows = list.getSelectedRows();
    for (int i = 0; i < rows.size(); ++i)
        if (rows[i] >= 0 && rows[i] < (int) entries.size()) out.push_back (entries[(size_t) rows[i]]);
    return out;
}

void PresetBrowserPanel::doLoad()
{
    if (auto* e = selected()) { processor.loadPreset (e->bank, e->slot); list.repaint(); }
}

void PresetBrowserPanel::doSaveNew()
{
    askText ("Save preset", "Tone name (10 characters, A-Z a-z 0-9 space -):", processor.currentName, [this] (String n)
    {
        processor.setPatchName (n);
        PopupMenu m;
        int id = 1;
        const auto cats = processor.library.allCategories();
        for (auto& c : cats) m.addItem (id++, c);
        m.addItem (1000, "New category...");
        m.showMenuAsync (PopupMenu::Options(), [this, cats] (int r)
        {
            if (r == 1000)
                askText ("New category", "Category name:", {}, [this] (String c)
                {
                    processor.library.addCustomCategory (c.toStdString());
                    processor.saveCurrentAsUserPreset (c);
                });
            else if (r > 0)
                processor.saveCurrentAsUserPreset (cats[(size_t) r - 1]);
        });
    });
}

void PresetBrowserPanel::doOverwrite()
{
    auto* e = selected();
    if (! e || e->bank != PresetLibrary::Bank::User) { processor.status ("Select a user preset to overwrite"); return; }
    const auto old = *e->preset;
    Preset p = old;
    p.patch = processor.currentPatch();
    p.originalSysex = AlphaJunoProtocol::buildAPR (processor.midiChannel(), p.patch, true);
    processor.library.saveToUser (p, e->slot);
    processor.saveLibrary();
}

void PresetBrowserPanel::doRename()
{
    auto* e = selected();
    if (! e || e->bank == PresetLibrary::Bank::Factory) { processor.status ("Factory presets cannot be renamed - duplicate first"); return; }
    const auto bankId = e->bank;
    const int slot = e->slot;
    askText ("Rename", "New name (10 characters):", String (e->preset->patch.name).trimEnd(), [this, bankId, slot] (String n)
    {
        processor.library.rename (bankId, slot, n.toStdString());
        processor.saveLibrary();
    });
}

void PresetBrowserPanel::doDuplicate()
{
    if (auto* e = selected())
    {
        const int s = processor.library.duplicate (e->bank, e->slot);
        processor.status (s >= 0 ? "Duplicated to user slot " + String (s + 1) : String ("User bank is full"));
        processor.saveLibrary();
    }
}

void PresetBrowserPanel::doDelete()
{
    auto sel = selection();
    if (sel.empty()) return;
    std::vector<std::pair<PresetLibrary::Bank, int>> victims;
    for (auto& e : sel) if (e.bank != PresetLibrary::Bank::Factory) victims.emplace_back (e.bank, e.slot);
    if (victims.empty()) { processor.status ("Factory presets cannot be deleted"); return; }
    auto options = MessageBoxOptions().withIconType (MessageBoxIconType::QuestionIcon)
                                      .withTitle ("Delete presets")
                                      .withMessage ("Delete " + String ((int) victims.size()) + " preset(s)?")
                                      .withButton ("Delete")
                                      .withButton ("Cancel");
    AlertWindow::showAsync (options, [sp = SafePointer<PresetBrowserPanel> (this), victims] (int r)
        {
            if (! sp) return;
            auto& proc = sp->processor;
            if (r != 1) return;
            // delete from highest file index first so indices stay valid
            auto v = victims;
            std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.second > b.second; });
            for (auto& [b, s] : v) proc.library.remove (b, s);
            proc.saveLibrary();
        });
}

void PresetBrowserPanel::doFavorite()
{
    for (auto& e : selection())
        processor.library.setFavorite (e.bank, e.slot, ! e.preset->favorite);
    processor.saveLibrary();
}

void PresetBrowserPanel::doCategory()
{
    auto sel = selection();
    if (sel.empty()) return;
    PopupMenu m;
    int id = 1;
    const auto cats = processor.library.allCategories();
    for (auto& c : cats) m.addItem (id++, c);
    m.addItem (1000, "New category...");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&setCat), [this, sel, cats] (int r)
    {
        auto apply = [this, sel] (const std::string& c)
        {
            for (auto& e : sel) processor.library.setCategory (e.bank, e.slot, c);
            processor.saveLibrary();
        };
        if (r == 1000)
            askText ("New category", "Category name:", {}, [this, apply] (String c)
            {
                processor.library.addCustomCategory (c.toStdString());
                apply (c.toStdString());
            });
        else if (r > 0)
            apply (cats[(size_t) r - 1]);
    });
}

void PresetBrowserPanel::doTags()
{
    auto* e = selected();
    if (! e || e->bank == PresetLibrary::Bank::Factory) { processor.status ("Tags can be edited on user presets"); return; }
    StringArray t;
    for (auto& s : e->preset->tags) t.add (s);
    const auto b = e->bank;
    const int slot = e->slot;
    askText ("Tags", "Comma-separated tags:", t.joinIntoString (", "), [this, b, slot] (String s)
    {
        std::vector<std::string> v;
        for (auto& x : StringArray::fromTokens (s, ",", "")) if (x.trim().isNotEmpty()) v.push_back (x.trim().toStdString());
        processor.library.setTags (b, slot, v);
        processor.saveLibrary();
    });
}

void PresetBrowserPanel::doImport()
{
    chooser = std::make_unique<FileChooser> ("Import presets", File(), "*.ajpreset;*.syx;*.SYX");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectMultipleItems | FileBrowserComponent::canSelectFiles,
        [this] (const FileChooser& fc)
        {
            int total = 0;
            String report;
            for (auto& f : fc.getResults())
            {
                if (f.hasFileExtension ("ajpreset"))
                {
                    if (auto p = PresetLibrary::importPresetFile (f.getFullPathName().toStdString()))
                        if (processor.library.saveToUser (*p) >= 0) ++total;
                }
                else if (auto bytes = PresetLibrary::readBytes (f.getFullPathName().toStdString()))
                {
                    std::string rep;
                    total += processor.library.importSyxToUser (*bytes, &rep);
                    report = rep;
                }
            }
            processor.saveLibrary();
            processor.status ("Imported " + String (total) + " presets. " + report);
        });
}

void PresetBrowserPanel::doExport()
{
    auto sel = selection();
    if (sel.empty()) { processor.status ("Select presets to export"); return; }
    chooser = std::make_unique<FileChooser> ("Export", File(), "*.ajpreset;*.syx");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting,
        [this, sel] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == File()) return;
            if (f.hasFileExtension ("syx"))
            {
                std::vector<Preset> v;
                for (auto& e : sel) v.push_back (*e.preset);
                PresetLibrary::writeBytes (f.getFullPathName().toStdString(), syx::exportAsAPR (v, processor.midiChannel()));
            }
            else if (sel.size() == 1)
                PresetLibrary::exportPresetFile (*sel[0].preset, f.withFileExtension ("ajpreset").getFullPathName().toStdString());
            else
            {
                auto dir = f.getParentDirectory();
                for (auto& e : sel)
                    PresetLibrary::exportPresetFile (*e.preset, dir.getNonexistentChildFile (String (e.preset->patch.name).trim(), ".ajpreset").getFullPathName().toStdString());
            }
            processor.status ("Exported " + String ((int) sel.size()) + " presets");
        });
}

void PresetBrowserPanel::doExportBank()
{
    auto sel = selection();
    if (sel.empty()) { processor.status ("Select up to 64 presets"); return; }
    std::vector<Patch> bankTones;
    for (auto& e : sel) if (bankTones.size() < 64) bankTones.push_back (e.preset->patch);
    while (bankTones.size() < 64) bankTones.push_back (Patch::initPatch());
    chooser = std::make_unique<FileChooser> ("Export bank as Bulk Dump", File(), "*.syx");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting,
        [this, bankTones] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == File()) return;
            PresetLibrary::writeBytes (f.withFileExtension ("syx").getFullPathName().toStdString(), processor.exportBankAsBulk (bankTones));
            processor.status ("Bank exported (16 Bulk Dump messages)");
        });
}

// ======================================================================================
// Random generator
RandomPanel::RandomPanel (AlphaJunoProcessor& p) : processor (p)
{
    const char* names[] = { "ALL", "DCO", "VCF", "VCA", "LFO", "ENV", "PERF" };
    for (int i = 0; i < 7; ++i)
    {
        auto* b = targets.add (new CreamButton (names[i], true));
        b->setRadioGroupId (4711);
        b->setToggleState (i == 0, dontSendNotification);
        b->onClick = [this, i] { target = i; };
        addAndMakeVisible (b);
    }
    intensity.addItemList ({ "Subtle", "Moderate", "Experimental", "Extreme" }, 1);
    intensity.setSelectedId (2, dontSendNotification);
    addAndMakeVisible (intensity);

    generate.setAccent ("red");
    generate.onClick = [this]
    {
        processor.randomize ((Randomizer::Target) target, (Randomizer::Intensity) (intensity.getSelectedId() - 1));
    };
    undoBtn.onClick = [this] { processor.performUndo(); };
    redoBtn.onClick = [this] { processor.performRedo(); };
    clearLocks.onClick = [this] { processor.randomizer.clearLocks(); refreshLocks(); };
    for (auto* b : { &generate, &undoBtn, &redoBtn, &clearLocks }) addAndMakeVisible (b);

    for (int id = 0; id < NUM_TONE_PARAMS; ++id)
    {
        auto* b = locks.add (new CreamButton (paramDef (id).lcd, true));
        b->setTooltip (String ("Lock ") + paramDef (id).name + " (protect from randomization)");
        b->onClick = [this, id, b] { processor.randomizer.setLocked (id, b->getToggleState()); };
        addAndMakeVisible (b);
    }
    refreshLocks();
}

void RandomPanel::refreshLocks()
{
    for (int id = 0; id < NUM_TONE_PARAMS; ++id)
        locks[id]->setToggleState (processor.randomizer.isLocked (id), dontSendNotification);
}

void RandomPanel::paint (Graphics& g)
{
    auto r = getLocalBounds().reduced (6);
    drawEngraved (g, "TARGET", r.removeFromTop (14), Justification::centredLeft);
    auto lockArea = getLocalBounds().reduced (6).withTrimmedLeft (420);
    drawEngraved (g, "PARAMETER LOCKS", lockArea.removeFromTop (14), Justification::centredLeft);
}

void RandomPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    auto left = r.removeFromLeft (410);
    left.removeFromTop (16);
    auto row = left.removeFromTop (30);
    for (auto* b : targets) b->setBounds (row.removeFromLeft (58));
    left.removeFromTop (8);
    auto row2 = left.removeFromTop (30);
    intensity.setBounds (row2.removeFromLeft (150).reduced (2, 3));
    row2.removeFromLeft (6);
    generate.setBounds (row2.removeFromLeft (130));
    left.removeFromTop (8);
    auto row3 = left.removeFromTop (30);
    undoBtn.setBounds (row3.removeFromLeft (90));
    redoBtn.setBounds (row3.removeFromLeft (90));
    clearLocks.setBounds (row3.removeFromLeft (120));

    r.removeFromLeft (10);
    r.removeFromTop (16);
    juce::Array<Component*> lockButtons;
    for (auto* b : locks) lockButtons.add (b);
    layoutButtonGrid (lockButtons, r, 9, 25);
}

// ======================================================================================
// A/B
ABPanel::ABPanel (AlphaJunoProcessor& p) : processor (p)
{
    a.setRadioGroupId (815);
    b.setRadioGroupId (815);
    a.setToggleState (processor.ab.active() == ABCompare::Slot::A, dontSendNotification);
    b.setToggleState (processor.ab.active() == ABCompare::Slot::B, dontSendNotification);
    a.onClick = [this] { processor.selectAB (ABCompare::Slot::A); };
    b.onClick = [this] { processor.selectAB (ABCompare::Slot::B); };
    aToB.onClick = [this] { processor.ab.storeActive (processor.currentPatch()); processor.ab.copyAtoB(); if (processor.ab.active() == ABCompare::Slot::B) processor.selectAB (ABCompare::Slot::B); };
    bToA.onClick = [this] { processor.ab.storeActive (processor.currentPatch()); processor.ab.copyBtoA(); if (processor.ab.active() == ABCompare::Slot::A) processor.selectAB (ABCompare::Slot::A); };
    compare.onClick = [this]
    {
        if (compare.getToggleState()) { processor.ab.storeActive (processor.currentPatch()); processor.ab.snapshot(); processor.status ("Compare: snapshot of A and B taken"); }
    };
    restore.onClick = [this]
    {
        processor.ab.restore();
        processor.selectAB (processor.ab.active());
        compare.setToggleState (false, dontSendNotification);
    };
    saveA.onClick = [this]
    {
        processor.ab.storeActive (processor.currentPatch());
        Preset pr; pr.patch = processor.ab.get (ABCompare::Slot::A); pr.tags = { "A/B" };
        const int s = processor.library.saveToUser (pr);
        processor.saveLibrary();
        processor.status (s >= 0 ? "A saved to user slot " + String (s + 1) : String ("User bank is full"));
    };
    saveB.onClick = [this]
    {
        processor.ab.storeActive (processor.currentPatch());
        Preset pr; pr.patch = processor.ab.get (ABCompare::Slot::B); pr.tags = { "A/B" };
        const int s = processor.library.saveToUser (pr);
        processor.saveLibrary();
        processor.status (s >= 0 ? "B saved to user slot " + String (s + 1) : String ("User bank is full"));
    };
    for (auto* c : { &a, &b, &aToB, &bToA, &compare, &restore, &saveA, &saveB }) addAndMakeVisible (c);
    lcd.textHeight = 16.0f;
    addAndMakeVisible (lcd);
    startTimerHz (8);
}

void ABPanel::paint (Graphics& g)
{
    drawEngraved (g, "A/B COMPARISON - switching transmits the selected patch to the hardware",
                  getLocalBounds().reduced (6).removeFromTop (14), Justification::centredLeft);
}

void ABPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (18);
    auto big = r.removeFromLeft (200);
    a.setBounds (big.removeFromLeft (100).withHeight (70));
    b.setBounds (big.removeFromLeft (100).withHeight (70));
    r.removeFromLeft (10);
    auto row = r.removeFromTop (34);
    for (auto* c : { &aToB, &bToA, &compare, &restore }) c->setBounds (row.removeFromLeft (120));
    auto row2 = r.removeFromTop (34);
    for (auto* c : { &saveA, &saveB }) c->setBounds (row2.removeFromLeft (120));
    r.removeFromTop (8);
    lcd.setBounds (r.removeFromTop (52).withWidth (480));
}

void ABPanel::timerCallback()
{
    a.setToggleState (processor.ab.active() == ABCompare::Slot::A, dontSendNotification);
    b.setToggleState (processor.ab.active() == ABCompare::Slot::B, dontSendNotification);
    const auto& pa = processor.ab.get (ABCompare::Slot::A);
    const auto& pb = processor.ab.get (ABCompare::Slot::B);
    int diff = 0;
    for (int id = 0; id < NUM_TONE_PARAMS; ++id) if (pa.get (id) != pb.get (id)) ++diff;
    lcd.setText ("A " + String (pa.name) + "   B " + String (pb.name),
                 diff == 0 ? String ("A and B are identical") : String (diff) + " parameters differ");
}

// ======================================================================================
// MIDI monitor
MidiMonitorPanel::MidiMonitorPanel (AlphaJunoProcessor& p) : processor (p)
{
    text.setMultiLine (true);
    text.setReadOnly (true);
    text.setScrollbarsShown (true);
    text.setFont (fonts::lcd (11.5f));
    text.setColour (TextEditor::backgroundColourId, palette::knob);
    addAndMakeVisible (text);
    clear.onClick = [this] { lines.clear(); text.clear(); };
    sensing.onClick = [this] { processor.hardware.setLogActiveSensing (sensing.getToggleState()); };
    for (auto* b : { &pause, &clear, &hex, &sensing }) addAndMakeVisible (b);
    startTimerHz (10);
}

void MidiMonitorPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    auto right = r.removeFromRight (120);
    for (auto* b : { &pause, &clear, &hex, &sensing }) b->setBounds (right.removeFromTop (32));
    text.setBounds (r);
}

void MidiMonitorPanel::timerCallback()
{
    auto entries = processor.hardware.popLog();
    if (pause.getToggleState() || entries.empty()) return;
    for (auto& e : entries)
    {
        String l = String (e.timeMs * 0.001, 3).paddedLeft (' ', 10) + (e.outgoing ? "  OUT > " : "  IN  < ") + e.text;
        if (hex.getToggleState()) l << "   [" << e.hex << "]";
        lines.add (l);
    }
    while (lines.size() > 400) lines.remove (0);
    text.setText (lines.joinIntoString ("\n"), false);
    text.moveCaretToEnd();
}

// ======================================================================================
// Hardware synchronization
SyncPanel::SyncPanel (AlphaJunoProcessor& p) : processor (p)
{
    shownModel = processor.model;
    for (int i = 0; i < 128; ++i) program.addItem (programName (i, shownModel), i + 1);
    program.setSelectedId (1, dontSendNotification);
    program.setTooltip ("Tone to request with SYNC SOFTWARE (program change; the unit answers with APR when MIDI EXCL is on)");
    addAndMakeVisible (program);

    sendPatch.setAccent ("red");
    sendPatch.onClick = [this] { processor.sendCurrentPatch(); };
    syncHw.onClick = [this] { processor.synchronizeHardware(); };
    syncSw.onClick = [this] { processor.synchronizeSoftware (program.getSelectedId() - 1); };
    compareBtn.onClick = [this]
    {
        info.setText ("HARDWARE / SOFTWARE COMPARISON\n" + processor.compareHardwareAndSoftware().joinIntoString ("\n")
                      + "\n\n" + capabilities, false);
    };
    manual.setToggleState (! processor.liveTransmit.load(), dontSendNotification);
    manual.onClick = [this] { processor.liveTransmit = ! manual.getToggleState(); };
    manual.setTooltip ("On: edits are not transmitted live; use SEND PATCH. Off: every edit is sent as IPR.");
    autoLoad.setToggleState (processor.autoSyncOnLoad, dontSendNotification);
    autoLoad.onClick = [this] { processor.autoSyncOnLoad = autoLoad.getToggleState(); };
    autoLoad.setTooltip ("Send the patch to the hardware when the DAW project is opened");
    acceptHw.setToggleState (processor.acceptHardwareEdits, dontSendNotification);
    acceptHw.onClick = [this] { processor.acceptHardwareEdits = acceptHw.getToggleState(); };
    acceptHw.setTooltip ("Apply APR/IPR messages received from the Alpha Juno (needs MIDI EXCL on)");
    importBank.onClick = [this]
    {
        if (processor.lastReceivedBank.empty()) { processor.status ("No bank received yet"); return; }
        processor.status ("Imported " + String (processor.importReceivedBankToUser()) + " tones into the user bank");
    };
    saveBank.onClick = [this]
    {
        if (processor.lastReceivedBank.empty()) { processor.status ("No bank received yet"); return; }
        chooser = std::make_unique<FileChooser> ("Save received bank", File(), "*.syx");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& fc)
        {
            if (fc.getResult() != File())
                PresetLibrary::writeBytes (fc.getResult().withFileExtension ("syx").getFullPathName().toStdString(),
                                           processor.exportBankAsBulk (processor.lastReceivedBank));
        });
    };
    prepareBank.setTooltip ("Offer user slots 1-64 to the hardware. Then start BULK LOAD (handshake) on the Alpha Juno.");
    prepareBank.onClick = [this]
    {
        std::vector<Patch> bank64;
        for (int i = 0; i < 64; ++i)
        {
            auto* pr = processor.library.get (PresetLibrary::Bank::User, i);
            bank64.push_back (pr ? pr->patch : Patch::initPatch());
        }
        processor.setBankForHardwareLoad (bank64);
        processor.status ("User slots 1-64 ready. Start DATA TRANSFER > BULK LOAD (MIDI) on the Alpha Juno.");
    };
    allOff.onClick = [this] { processor.sendAllNotesOff(); };
    polyOn.onClick = [this] { processor.sendPolyOn(); };
    localOn.setToggleState (true, dontSendNotification);
    localOn.onClick = [this] { processor.sendLocal (localOn.getToggleState()); };

    for (auto* b : { &sendPatch, &syncHw, &syncSw, &compareBtn, &manual, &autoLoad, &acceptHw, &importBank, &saveBank,
                     &prepareBank, &allOff, &polyOn, &localOn })
        addAndMakeVisible (b);

    info.setMultiLine (true);
    info.setReadOnly (true);
    info.setFont (fonts::label (11.5f, false));
    capabilities =
        "Communication capabilities (JU-2 MIDI Implementation 1986):\n"
        "- 36 tone parameters: sent as IPR (live). Received as IPR when the panel is edited (MIDI EXCL on).\n"
        "- Whole tone: sent as APR without name (the form the unit receives). Received as APR with name on tone change.\n"
        "- Tone names can only be written to the unit via a bank transfer (Bulk Load handshake).\n"
        "- Banks: Bulk Dump (BLD) and handshake dump are received; a bank is sent when the unit requests it (BULK LOAD).\n"
        "- Performance: CC 1, 5, 7, 64, 65, 122 (local), 123 (all notes off), 126 (mono on), 127 (poly on) are sent; no feedback.\n"
        "- Key mode: only POLY ON / MONO ON (= MONO with chord memory on the JU-2). The panel's MIDI functions are not reachable.\n"
        "- MKS-50: same tone layer (level 1). Its patch (level 2) and chord memory (level 3) data are not edited.\n"
        "\nPer parameter                       send            receive (from the hardware)\n";
    for (auto& d : toneParams())
        capabilities << "IPR " << String (d.id).paddedLeft ('0', 2) << "  " << String (d.name).paddedRight (' ', 28)
                     << "  IPR / APR       IPR (panel edit), APR (tone select)\n";
    for (auto* perf : { "Portamento on/off  CC 65", "Portamento time    CC 5", "Hold               CC 64",
                        "Modulation         CC 1", "Main volume        CC 7", "Poly / Mono        CC 127 / 126",
                        "Local on/off       CC 122", "All notes off      CC 123", "Program change     0-127" })
        capabilities << "       " << String (perf).paddedRight (' ', 28) << "  channel msg     none (no feedback)\n";
    info.setFont (fonts::lcd (11.0f));
    info.setText (capabilities, false);
    addAndMakeVisible (info);
    startTimerHz (4);
}

void SyncPanel::paint (Graphics& g)
{
    auto r = getLocalBounds().reduced (6);
    drawEngraved (g, "SYNC STATE: " + stateText, r.removeFromTop (14), Justification::centredLeft);
}

void SyncPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    r.removeFromTop (16);
    auto left = r.removeFromLeft (520);
    juce::Array<Component*> grid { &sendPatch, &syncHw, &syncSw, &compareBtn,
                                   &manual, &autoLoad, &acceptHw, &allOff,
                                   &importBank, &saveBank, &prepareBank, &polyOn };
    layoutButtonGrid (grid, left.removeFromTop (96), 4, 32);
    left.removeFromTop (6);
    auto row = left.removeFromTop (28);
    program.setBounds (row.removeFromLeft (180).reduced (2));
    localOn.setBounds (row.removeFromLeft (110));
    r.removeFromLeft (8);
    info.setBounds (r);
}

void SyncPanel::timerCallback()
{
    if (shownModel != processor.model)
    {
        shownModel = processor.model;
        const int sel = program.getSelectedId();
        program.clear (dontSendNotification);
        for (int i = 0; i < 128; ++i) program.addItem (programName (i, shownModel), i + 1);
        program.setSelectedId (sel > 0 ? sel : 1, dontSendNotification);
    }
    using S = AlphaJunoProcessor::SyncState;
    String s;
    switch (processor.syncState())
    {
        case S::Unknown:         s = "UNKNOWN - hardware state not confirmed (press SEND PATCH)"; break;
        case S::InSync:          s = "IN SYNC (last patch sent to / received from the hardware)"; break;
        case S::SoftwareChanged: s = processor.liveTransmit.load() ? "LIVE - edits transmitted as IPR" : "SOFTWARE CHANGED - not yet sent (manual sync)"; break;
        case S::HardwareChanged: s = "HARDWARE CHANGED - edits received but not applied"; break;
    }
    const auto hs = processor.handshake.state();
    if (processor.handshake.isActive())
        s << "   |   HANDSHAKE " << (hs == HandshakeSession::State::Receiving ? "RECEIVING " : "SENDING ")
          << processor.handshake.blocksSent() << "/16";
    if (s != stateText) { stateText = s; repaint(); }
}

// ======================================================================================
BottomSection::BottomSection (AlphaJunoProcessor& p)
    : presets (p), random (p), abPanel (p), monitor (p), syncPanel (p)
{
    const char* names[] = { "PRESETS", "RANDOM", "A / B", "MIDI MONITOR", "SYNC" };
    for (int i = 0; i < 5; ++i)
    {
        auto* b = tabs.add (new CreamButton (names[i], true));
        b->setRadioGroupId (90210);
        b->onClick = [this, i] { show (i); };
        addAndMakeVisible (b);
    }
    for (auto* c : std::initializer_list<Component*> { &presets, &random, &abPanel, &monitor, &syncPanel })
        addChildComponent (c);
    show (0);
}

void BottomSection::show (int index)
{
    current = index;
    Component* panels[] = { &presets, &random, &abPanel, &monitor, &syncPanel };
    for (int i = 0; i < 5; ++i)
    {
        panels[i]->setVisible (i == index);
        tabs[i]->setToggleState (i == index, dontSendNotification);
    }
    if (index == 1) random.refreshLocks();
}

void BottomSection::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (palette::panel);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (palette::frame);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void BottomSection::resized()
{
    auto r = getLocalBounds().reduced (6, 4);
    auto tabRow = r.removeFromTop (28);
    for (auto* t : tabs) t->setBounds (tabRow.removeFromLeft (130));
    for (auto* c : std::initializer_list<Component*> { &presets, &random, &abPanel, &monitor, &syncPanel })
        c->setBounds (r);
}
