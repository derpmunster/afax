#pragma once
#include "BoardKeeper.h"
#include "Boards.h"
#include "OwnCabinet.h"
#include "OwnCapture.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cstdint>
#include <vector>

namespace poljin {

/** Poljin in a host. All of its sound is the Engine's; this passes on parameters, saves, and bypasses. */
class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor();

    void prepareToPlay (double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypass_; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return board_.tailSeconds(); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState& parameters() noexcept { return parameters_; }
    BoardKeeper& board() noexcept { return board_; }
    Boards& boards() noexcept { return boards_; }
    OwnCabinet& ownCabinet() noexcept { return ownCabinet_; }
    OwnCapture& ownAmp() noexcept { return ownAmp_; }
    ui::GuitarModel& guitar() noexcept { return ears_; }
    /** Every parameter in the order in which FL Studio knows them. */
    std::vector<juce::RangedAudioParameter*> inOrder() const;

private:
    /** What the window reads. The engine and both tuners are members and stay where they are for as long as this plugin lives, which is
        longer than its window does; a new sample rate prepares them again in place. So the window needs no lock and no pointer
        that can go stale, only the atomics inside. */
    struct Ears final : ui::GuitarModel
    {
        explicit Ears (PluginProcessor& own) : p (own) {}
        Tuner::Reading tuner() const noexcept override { return p.asleepReads_.load() ? p.asleepTuner_.read() : p.engine_.tuner().read(); }
        InputStep& inputStep() noexcept override { return p.engine_.inputStep(); }
        std::uint32_t blocks() const noexcept override { return p.blocks_.load(); }
        bool isApp() const noexcept override { return p.wrapperType == wrapperType_Standalone; }
        PluginProcessor& p;
    };
    void listenAsleep (float* l, float* r, int n) noexcept;
    void passParameters() noexcept;
    void play (float* l, float* r, int n, const Transport&) noexcept;

    Engine engine_;
    EngineKeeper keeper_ { engine_ };
    juce::AudioProcessorValueTreeState parameters_;
    BoardKeeper board_;
    Boards boards_ { board_, ownCabinet_, ownAmp_ };
    OwnCabinet ownCabinet_;
    OwnCapture ownAmp_;
    std::array<juce::RangedAudioParameter*, static_cast<std::size_t> (kNumParams)> own_ {};
    std::vector<juce::RangedAudioParameter*> pedals_;
    juce::RangedAudioParameter* bypass_ = nullptr;

    // Bypass: what came in, as late as the engine is.
    std::vector<float> lateL_, lateR_, spareL_, spareR_, mono_;
    std::size_t lateAt_ = 0;
    float through_ = 1, throughStep_ = 1; ///< 1 is the engine, 0 the untouched sound
    // Bypassed, the engine hears nothing, and the tuner reads all the same (P19).
    Tuner asleepTuner_;
    std::atomic<bool> asleepReads_ { false };
    std::atomic<std::uint32_t> blocks_ { 0 };
    Ears ears_ { *this };
    bool empty_ = false;                  ///< nothing of before the bypass is left in the engine

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};

} // namespace poljin
