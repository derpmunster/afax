#pragma once

#include "EffectRegistry.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace afax
{

/** Interface every ÄfÄX effect implements.

    Rules for implementations:
    - process() is called on the audio thread: no allocation, locks, I/O or exceptions.
    - Parameters are registered once, up front, by addParameters(), with IDs that
      start with "<effect key>." and never change after a public release.
    - Only the selected effect is processed; the others receive no calls besides
      prepare()/reset(), so an idle effect uses no CPU. */
class Effect
{
public:
    explicit Effect (EffectId idIn) : id (idIn) {}
    virtual ~Effect() = default;

    EffectId getId() const noexcept { return id; }
    const EffectInfo& getInfo() const noexcept { return getEffectInfo (id); }

    /** Add this effect's parameters to the layout. Called once, before construction
        of the AudioProcessorValueTreeState. */
    virtual void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout&) {}

    /** Bind to parameters after the value tree exists (cache raw pointers here). */
    virtual void attach (juce::AudioProcessorValueTreeState&) {}

    virtual void prepare (const juce::dsp::ProcessSpec& spec) = 0;
    virtual void reset() = 0;
    virtual void process (juce::AudioBuffer<float>& buffer) = 0;

    virtual int getLatencySamples() const { return 0; }
    virtual double getTailSeconds() const { return 0.0; }

private:
    EffectId id;
};

/** Builds one instance of each effect, in EffectId order. */
std::vector<std::unique_ptr<Effect>> createAllEffects();

} // namespace afax
