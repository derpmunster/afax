#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** A choice whose list got longer after it was released.

    Hosts save automation as a position between 0 and 1, spread evenly over the list, so a longer
    list would move every point an old project has. Here the first `before` choices keep their
    positions, and the later ones sit between them, from the top down: half way, or at every third
    or quarter of the way when there are more new ones than gaps. */
class GrownChoice final : public juce::AudioParameterChoice
{
public:
    GrownChoice (const juce::ParameterID& paramId, const juce::String& hostName, const juce::StringArray& list, int def, int before)
        : juce::AudioParameterChoice (paramId, hostName, list, def), first (def), steps ((before - 1) * partsOf (list.size(), before) + 1), range (makeRange (list.size(), before))
    {
        jassert (before > 1 && list.size() > before);
    }

    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }

private:
    /** Into how many parts each gap between two old choices is cut. */
    static int partsOf (int size, int before) noexcept { return 1 + (size - before + before - 2) / (before - 1); }

    static float positionOf (int index, int before, int parts) noexcept
    {
        const float last = (float) (before - 1);
        if (index < before)
            return (float) index / last;
        const int late = index - before, round = late / (before - 1), gap = late % (before - 1);
        return (last - (float) (round + 1) / (float) parts - (float) gap) / last;
    }

    static juce::NormalisableRange<float> makeRange (int size, int before)
    {
        const int parts = partsOf (size, before);
        return { 0.0f, (float) (size - 1),
                 [size, before, parts] (float, float, float position)
                 {
                     int nearest = 0;
                     for (int i = 1; i < size; ++i)
                         if (std::abs (positionOf (i, before, parts) - position) < std::abs (positionOf (nearest, before, parts) - position))
                             nearest = i;
                     return (float) nearest;
                 },
                 [before, parts] (float, float, float index) { return positionOf (juce::roundToInt (index), before, parts); },
                 [] (float start, float end, float index) { return juce::jlimit (start, end, std::round (index)); } };
    }

    float getDefaultValue() const override { return range.convertTo0to1 ((float) first); }
    int getNumSteps() const override { return steps; } // every choice falls on one of these

    const int first, steps;
    const juce::NormalisableRange<float> range;
};

} // namespace afax
