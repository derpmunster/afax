#pragma once
#include "plugin/PluginProcessor.h"

namespace poljin {

/** PERMANENT from the first public release. FL Studio saves automation clips and links by a parameter's number. Until
    then the numbers follow the tables; for the release this becomes a written list, as ÄfÄX's fl/FlParamIds.inc, to
    which later parameters are added at the end (docs/CONTRACTS.md, "Fixed for good"). */
inline std::vector<juce::AudioProcessorParameter*> flParameterOrder (const PluginProcessor& p)
{
    const auto all = p.inOrder();
    return { all.begin(), all.end() };
}

} // namespace poljin
