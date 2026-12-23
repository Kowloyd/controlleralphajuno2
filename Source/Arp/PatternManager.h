// Pattern library for the arpeggiator / step sequencer: 100 original factory patterns,
// user patterns, favourites, categories, JSON import/export, duplication, randomisation
// and undo/redo of pattern edits.
#pragma once

#include "ArpTypes.h"
#include "../Core/Json.h"
#include <algorithm>
#include <deque>
#include <filesystem>
#include <optional>

namespace ajarp
{

aj::json::Value patternToJson (const Pattern& p);
Pattern patternFromJson (const aj::json::Value& v);
aj::json::Value settingsToJson (const Settings& s);
Settings settingsFromJson (const aj::json::Value& v);

/** The 100 factory patterns (10 per category), programmed algorithmically for this project. */
std::vector<Pattern> makeFactoryPatterns();

class PatternManager
{
public:
    PatternManager();

    const std::vector<Pattern>& patterns() const   { return all; }
    int size() const                               { return (int) all.size(); }
    const Pattern& get (int i) const               { return all[(size_t) std::clamp (i, 0, size() - 1)]; }

    int  current() const                           { return currentIndex; }
    void select (int i);
    Pattern& editable()                            { return work; }
    const Pattern& working() const                 { return work; }

    /** Call before editing `editable()`, so the change can be undone. */
    void beginEdit (const std::string& description);
    bool undo();
    bool redo();
    bool canUndo() const                           { return ! undoStack.empty(); }
    bool canRedo() const                           { return ! redoStack.empty(); }

    int  saveWorkingAsNew (const std::string& name, const std::string& category);
    bool overwriteCurrent();                       // user patterns only
    int  duplicate (int i);
    bool remove (int i);                           // user patterns only
    void setFavorite (int i, bool f)               { if (i >= 0 && i < size()) all[(size_t) i].favorite = f; }
    std::vector<int> filter (const std::string& category, bool favoritesOnly) const;

    bool saveUserPatterns (const std::filesystem::path& file) const;
    bool loadUserPatterns (const std::filesystem::path& file);
    static bool exportPattern (const Pattern& p, const std::filesystem::path& file);
    static std::optional<Pattern> importPattern (const std::filesystem::path& file);
    int  addImported (const Pattern& p);

    // chain (pattern indices)
    std::vector<int> chain;

private:
    std::vector<Pattern> all;
    int currentIndex = 0;
    Pattern work;
    std::deque<Pattern> undoStack, redoStack;
};

} // namespace ajarp
