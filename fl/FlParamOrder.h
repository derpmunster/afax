#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <vector>

namespace afax
{

/** FL Studio saves automation of native plugins by parameter number, not by ID. This list
    is therefore a frozen public contract: never reorder or remove a line. Add new
    parameters at the end (the [fl] unit test prints any that are missing). */
inline constexpr const char* flParamIds[] = {
#include "FlParamIds.inc"
};

/** The processor's parameters in FL order; any not in the list yet come last. */
inline std::vector<juce::AudioProcessorParameter*> flParameterOrder (const juce::AudioProcessor& processor)
{
    const auto& all = processor.getParameters();
    std::vector<juce::AudioProcessorParameter*> out;
    auto idOf = [] (juce::AudioProcessorParameter* p)
    {
        auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p);
        return withId != nullptr ? withId->paramID : juce::String();
    };

    for (const auto* id : flParamIds)
        for (auto* p : all)
            if (idOf (p) == id)
                out.push_back (p);
    for (auto* p : all)
        if (std::find (out.begin(), out.end(), p) == out.end())
            out.push_back (p);
    return out;
}

} // namespace afax
