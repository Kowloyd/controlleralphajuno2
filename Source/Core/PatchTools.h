// Random sound generator, undo/redo history and A/B comparison.
#pragma once

#include "Patch.h"
#include <bitset>
#include <cstdint>
#include <deque>
#include <optional>
#include <random>
#include <string>

namespace aj
{

// --------------------------------------------------------------------------------------
class Randomizer
{
public:
    enum class Intensity { Subtle, Moderate, Experimental, Extreme };
    enum class Target { All, DCO, VCF, VCA, LFO, Envelopes, Performance };

    explicit Randomizer (uint64_t seed = std::random_device{}()) : rng (seed) {}

    void setLocked (int paramId, bool locked) { locks.set ((size_t) paramId, locked); }
    bool isLocked (int paramId) const         { return locks.test ((size_t) paramId); }
    void clearLocks()                         { locks.reset(); }

    /** Returns a new patch. Every value stays within the documented hardware range.
        "Subtle"/"Moderate" vary the current patch; "Experimental"/"Extreme" generate
        new values, with "Experimental" keeping the result playable (audible level,
        filter not closed, sane envelope). */
    Patch randomize (const Patch& current, Target target, Intensity intensity);

    static bool paramInTarget (int id, Target t);

private:
    int jitter (int id, int v, double amount);
    std::mt19937_64 rng;
    std::bitset<NUM_TONE_PARAMS> locks;
};

// --------------------------------------------------------------------------------------
class UndoHistory
{
public:
    explicit UndoHistory (size_t depth = 200) : maxDepth (depth) {}

    /** Record the state *before* a change. Consecutive changes with the same
        coalesce key (e.g. one knob drag) within one gesture are merged. */
    void push (const Patch& before, const std::string& description, const std::string& coalesceKey = {});
    void endGesture() { lastKey.clear(); }

    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    std::optional<Patch> undo (const Patch& current);
    std::optional<Patch> redo (const Patch& current);
    std::string undoDescription() const { return canUndo() ? undoStack.back().second : std::string(); }
    std::string redoDescription() const { return canRedo() ? redoStack.back().second : std::string(); }
    void clear() { undoStack.clear(); redoStack.clear(); lastKey.clear(); }

private:
    size_t maxDepth;
    std::deque<std::pair<Patch, std::string>> undoStack, redoStack;
    std::string lastKey;
};

// --------------------------------------------------------------------------------------
class ABCompare
{
public:
    enum class Slot { A, B };

    ABCompare() { a = b = Patch::initPatch(); }

    Slot active() const { return current; }
    /** Store the edited patch into the active slot (call on every edit). */
    void storeActive (const Patch& p) { (current == Slot::A ? a : b) = p; }
    /** Switch the active slot; returns the patch to load into the editor and hardware. */
    const Patch& select (Slot s) { current = s; return get (s); }
    const Patch& get (Slot s) const { return s == Slot::A ? a : b; }
    void copyAtoB() { b = a; }
    void copyBtoA() { a = b; }
    /** Snapshot taken when entering compare, used by Restore. */
    void snapshot() { snapA = a; snapB = b; }
    void restore()  { if (snapA) a = *snapA; if (snapB) b = *snapB; }
    bool differs() const { return a != b; }

private:
    Slot current = Slot::A;
    Patch a, b;
    std::optional<Patch> snapA, snapB;
};

} // namespace aj
