#pragma once

#include "Effect.h"

namespace afax
{

/** Placeholder used for every slot until its real DSP lands.
    Passes audio through unchanged. */
class PassThroughEffect final : public Effect
{
public:
    using Effect::Effect;

    void prepare (const juce::dsp::ProcessSpec&) override {}
    void reset() override {}
    void process (juce::AudioBuffer<float>&) override {}
};

} // namespace afax
