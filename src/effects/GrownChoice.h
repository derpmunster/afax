#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace afax
{

/** A choice whose list got longer after it was released.

    Hosts save automation as a position between 0 and 1, spread evenly over the list, so a longer
    list would move every point an old project has. Here the first `before` choices keep their
    positions, and the later ones sit half way between them, from the top down. */
class GrownChoice final : public juce::AudioParameterChoice
{
public:
    GrownChoice (const juce::ParameterID& paramId, const juce::String& hostName, const juce::StringArray& list, int def, int before)
        : juce::AudioParameterChoice (paramId, hostName, list, def), first (def), steps (2 * before - 1), range (makeRange (list.size(), before))
    {
        jassert (before > 1 && list.size() > before && list.size() < 2 * before);
    }

    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }

private:
    static float positionOf (int index, int before) noexcept
    {
        const float last = (float) (before - 1);
        return index < before ? (float) index / last : (last - 0.5f - (float) (index - before)) / last;
    }

    static juce::NormalisableRange<float> makeRange (int size, int before)
    {
        return { 0.0f, (float) (size - 1),
                 [size, before] (float, float, float position)
                 {
                     int nearest = 0;
                     for (int i = 1; i < size; ++i)
                         if (std::abs (positionOf (i, before) - position) < std::abs (positionOf (nearest, before) - position))
                             nearest = i;
                     return (float) nearest;
                 },
                 [before] (float, float, float index) { return positionOf (juce::roundToInt (index), before); },
                 [] (float start, float end, float index) { return juce::jlimit (start, end, std::round (index)); } };
    }

    float getDefaultValue() const override { return range.convertTo0to1 ((float) first); }
    int getNumSteps() const override { return steps; } // every choice falls on one of these

    const int first, steps;
    const juce::NormalisableRange<float> range;
};

} // namespace afax
