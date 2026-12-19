#pragma once

#include "EffectHost.h"
#include "dsp/DspCore.h"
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
    inline constexpr const char* delta   = "delta";
} // namespace ParamIDs

/** Version of the saved-state format; bump when a migration is needed. */
inline constexpr int stateVersion = 1;

/** Peak levels for the editor's meters, written by the audio thread. */
struct MeterLevels
{
    std::atomic<float> inPeak[2] { 0.0f, 0.0f };
    std::atomic<float> outPeak[2] { 0.0f, 0.0f };
};

class AfaxProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    AfaxProcessor();
    ~AfaxProcessor() override;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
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
    EffectId getActiveEffect() const noexcept { return static_cast<EffectId> (host.getActiveIndex()); }
    EffectHost& getEffectHost() noexcept { return host; }
    MeterLevels& getMeters() noexcept { return meters; }

    /** Prepares the selected effect and frees unused ones. Runs on a message-thread
        timer; public so tests and offline tools can drive it directly. */
    void serviceEffects();

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (
        std::vector<std::unique_ptr<Effect>>& effects);

private:
    void timerCallback() override { serviceEffects(); }
    void processChunk (juce::AudioBuffer<float>& main, const juce::AudioBuffer<float>* sidechain, double bpm);

    EffectHost host;
    juce::AudioProcessorValueTreeState state;

    juce::AudioParameterChoice* effectParam = nullptr;
    juce::AudioParameterFloat* inGainParam = nullptr;
    juce::AudioParameterFloat* outGainParam = nullptr;
    juce::AudioParameterFloat* mixParam = nullptr;
    juce::AudioParameterBool* bypassParam = nullptr;
    juce::AudioParameterBool* deltaParam = nullptr;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain, outGain;
    juce::SmoothedValue<float> mix, wetAmount, deltaAmount;

    juce::AudioBuffer<float> dryBuffer, fadeBuffer;
    dsp::DelayLine dryDelay; // keeps the dry path aligned with effects that have latency
    MeterLevels meters;
};

} // namespace afax
