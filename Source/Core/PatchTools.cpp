#include "PatchTools.h"
#include <algorithm>
#include <cmath>

namespace aj
{

bool Randomizer::paramInTarget (int id, Target t)
{
    const auto s = paramDef (id).section;
    switch (t)
    {
        case Target::All:         return true;
        case Target::DCO:         return s == Section::DCO && id != BENDER_RANGE;
        case Target::VCF:         return s == Section::VCF;
        case Target::VCA:         return s == Section::VCA;
        case Target::LFO:         return s == Section::LFO;
        case Target::Envelopes:   return s == Section::ENV || id == DCO_ENV_MODE || id == VCF_ENV_MODE || id == VCA_ENV_MODE;
        case Target::Performance: return s == Section::CHORUS || id == BENDER_RANGE
                                      || id == DCO_AFTER_DEPTH || id == VCF_AFTER_DEPTH || id == VCA_AFTER_DEPTH;
    }
    return false;
}

int Randomizer::jitter (int id, int v, double amount)
{
    const auto& d = paramDef (id);
    const int range = d.maxValue - d.minValue;
    if (d.resolution == Resolution::Enum)
    {
        std::uniform_real_distribution<double> u (0, 1);
        if (u (rng) < amount)
            return std::uniform_int_distribution<int> (d.minValue, d.maxValue) (rng);
        return v;
    }
    std::normal_distribution<double> n (0.0, amount * range * 0.5);
    return clampParam (id, (int) std::lround (v + n (rng)));
}

Patch Randomizer::randomize (const Patch& current, Target target, Intensity intensity)
{
    Patch p = current;
    const double amount = intensity == Intensity::Subtle ? 0.08 : intensity == Intensity::Moderate ? 0.25 : 1.0;
    const bool fresh = intensity == Intensity::Experimental || intensity == Intensity::Extreme;

    for (int id = 0; id < NUM_TONE_PARAMS; ++id)
    {
        if (isLocked (id) || ! paramInTarget (id, target)) continue;
        const auto& d = paramDef (id);
        int v = fresh ? std::uniform_int_distribution<int> (d.minValue, d.maxValue) (rng)
                      : jitter (id, current.get (id), amount);
        p.set (id, v);
    }

    if (intensity != Intensity::Extreme)
    {
        // Keep the result audible and playable (only touches unlocked, targeted params).
        auto fix = [&] (int id, int lo, int hi)
        {
            if (! isLocked (id) && paramInTarget (id, target))
                p.set (id, std::clamp (p.get (id), lo, hi));
        };
        fix (VCA_LEVEL, 70, 127);
        fix (VCF_CUTOFF, 25, 127);
        fix (ENV_T4, 0, 100);
        fix (ENV_T1, 0, 110);
        fix (DCO_NOISE_LEVEL, 0, intensity == Intensity::Experimental ? 3 : 1);
        fix (VCF_RESONANCE, 0, intensity == Intensity::Experimental ? 115 : 90);
        // at least one audible oscillator source
        if (p.get (DCO_WAVE_PULSE) == 0 && p.get (DCO_WAVE_SAW) == 0 && p.get (DCO_SUB_LEVEL) == 0 && p.get (DCO_NOISE_LEVEL) == 0)
        {
            if (! isLocked (DCO_WAVE_SAW) && paramInTarget (DCO_WAVE_SAW, target)) p.set (DCO_WAVE_SAW, 1);
            else if (! isLocked (DCO_SUB_LEVEL) && paramInTarget (DCO_SUB_LEVEL, target)) p.set (DCO_SUB_LEVEL, 2);
        }
        // envelope must reach a level, otherwise VCA ENV mode yields silence
        if (p.get (VCA_ENV_MODE) % 2 == 0 && p.get (ENV_L1) < 40 && ! isLocked (ENV_L1) && paramInTarget (ENV_L1, target))
            p.set (ENV_L1, 100);
    }
    return p;
}

// --------------------------------------------------------------------------------------
void UndoHistory::push (const Patch& before, const std::string& description, const std::string& coalesceKey)
{
    if (! coalesceKey.empty() && coalesceKey == lastKey && ! undoStack.empty())
        return; // same gesture: keep the oldest "before" state
    undoStack.emplace_back (before, description);
    while (undoStack.size() > maxDepth) undoStack.pop_front();
    redoStack.clear();
    lastKey = coalesceKey;
}

std::optional<Patch> UndoHistory::undo (const Patch& current)
{
    if (undoStack.empty()) return std::nullopt;
    auto [p, desc] = undoStack.back();
    undoStack.pop_back();
    redoStack.emplace_back (current, desc);
    lastKey.clear();
    return p;
}

std::optional<Patch> UndoHistory::redo (const Patch& current)
{
    if (redoStack.empty()) return std::nullopt;
    auto [p, desc] = redoStack.back();
    redoStack.pop_back();
    undoStack.emplace_back (current, desc);
    lastKey.clear();
    return p;
}

} // namespace aj
