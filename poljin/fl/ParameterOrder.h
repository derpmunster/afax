#pragma once
#include "plugin/PluginProcessor.h"
#include <map>
#include <vector>

namespace poljin {

/** FL Studio saves automation clips and links by a parameter's number. PERMANENT from the first public release: later parameters are
    added at the end, wherever their pedal stands in the tables (docs/CONTRACTS.md, "Fixed for good"). A test says which are missing. */
inline constexpr const char* flParameterIds[] {
#include "ParameterIds.inc"
};

inline std::vector<juce::AudioProcessorParameter*> flParameterOrder (const PluginProcessor& p)
{
    std::map<juce::String, juce::AudioProcessorParameter*> named;
    for (auto* one : p.inOrder()) named[one->paramID] = one;
    std::vector<juce::AudioProcessorParameter*> all;
    for (const auto* id : flParameterIds)
        if (const auto at = named.find (id); at != named.end()) all.push_back (at->second);
    return all;
}

} // namespace poljin
