#pragma once

#include "effects/Effect.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace afax
{

/** Global parameter IDs. Frozen public contract: never rename. */
namespace ParamIDs
{
    inline constexpr const char* effect  = "effect";
    inline constexpr const char* inGain  = "in_gain";
    inline constexpr const char* outGain = "out_gain";
    inline constexpr const char* mix     = "mix";
    inline constexpr const char* bypass  = "bypass";
} // namespace ParamIDs

/** Version of the saved-state format; bump when a migration is needed. */
inline constexpr int stateVersion = 1;

class AfaxProcessor final : public juce::AudioProcessor
{
public:
    AfaxProcessor();
    ~AfaxProcessor() override = default;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // ÄfÄX
    juce::AudioProcessorValueTreeState& getState() noexcept { return state; }
    EffectId getSelectedEffect() const noexcept;
    Effect& getEffect (EffectId id) noexcept { return *effects[(size_t) id]; }

    /** Length of the crossfade used when the user switches effect. */
    static constexpr double switchFadeSeconds = 0.03;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (
        std::vector<std::unique_ptr<Effect>>& effects);

private:
    void processWet (juce::AudioBuffer<float>& buffer);

    std::vector<std::unique_ptr<Effect>> effects;
    juce::AudioProcessorValueTreeState state;

    juce::AudioParameterChoice* effectParam = nullptr;
    juce::AudioParameterFloat* inGainParam = nullptr;
    juce::AudioParameterFloat* outGainParam = nullptr;
    juce::AudioParameterFloat* mixParam = nullptr;
    juce::AudioParameterBool* bypassParam = nullptr;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain, outGain;
    juce::SmoothedValue<float> mix, wetAmount;

    juce::AudioBuffer<float> dryBuffer, fadeBuffer;
    int activeIndex = 0;
    int fadingFromIndex = -1;
    int fadeSamplesTotal = 1;
    int fadeSamplesDone = 0;
};

} // namespace afax
