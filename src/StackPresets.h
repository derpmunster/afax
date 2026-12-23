#pragma once

#include "effects/EffectRegistry.h"
#include <utility>
#include <vector>

namespace afax
{

/** One effect of a ready-made stack: a factory preset of that effect, and what to change in it.
    The names in `changes` are the ones factory presets use, plus "in_gain" and "out_gain". */
struct StackStep
{
    EffectId effect;
    const char* preset;
    std::vector<std::pair<const char*, float>> changes = {};
};

/** A ready-made stack, named "<Category>: <name>" with a category from presetCategories().
    `source` is what it is made for: the dry loop that tools/PresetCheck.cpp plays through it. */
struct StackPreset
{
    const char* name;
    const char* source;
    std::vector<StackStep> steps;
    const char* freeLevel = nullptr; // why its level may differ from the input's, if it may
};

const std::vector<StackPreset>& getStackPresets();

} // namespace afax
