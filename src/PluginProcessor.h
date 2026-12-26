#pragma once

#include "EffectHost.h"
#include "LastWindowSize.h"
#include "Lines.h"
#include "Movement.h"
#include "Presets.h"
#include "SetLevel.h"
#include "Stack.h"
#include "UndoHistory.h"
#include "dsp/DspCore.h"
#include "dsp/Focus.h"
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
    inline constexpr const char* gainMatch = "gain_match";
    // v0.6.0, appended after the effects.
    inline constexpr const char* trim        = "trim";
    inline constexpr const char* focus       = "focus";
    inline constexpr const char* focusLow    = "focus_low";
    inline constexpr const char* focusHigh   = "focus_high";
    inline constexpr const char* focusPart   = "focus_part";
    inline constexpr const char* focusWhen   = "focus_when";
    inline constexpr const char* focusListen = "focus_listen";
    // v1.0.0, appended after the movement tools, with the Stack Controls behind it.
    inline constexpr const char* mainOn      = "main_on";
} // namespace ParamIDs

/** Version of the saved-state format; bump when a migration is needed. */
inline constexpr int stateVersion = 1;

/** Peak levels for the editor's meters, written by the audio thread. */
struct MeterLevels
{
    std::atomic<float> inPeak[2] { 0.0f, 0.0f };
    std::atomic<float> outPeak[2] { 0.0f, 0.0f };
    std::atomic<float> chainPeak { 0.0f }; // the output once more, for its tile in the chain
};

/** The newest output samples (mono) for the editor's waveform. The audio thread writes only while
    an editor has asked for it. */
struct ScopeTap
{
    static constexpr unsigned size = 4096;
    std::array<std::atomic<float>, size> samples {};
    std::atomic<unsigned> written { 0 };
    std::atomic<bool> wanted { false };
};

class AfaxProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    AfaxProcessor();

    /** An added effect in the chain of `mainEffect`: the same engine with one effect in it. The host
        never sees it. Its Bypass is its own switch; Bypass, Delta and Level Match for all of the
        chain, and the undo history, are the main effect's. */
    AfaxProcessor (EffectId only, AfaxProcessor& mainEffect);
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
    const Movement& getMovement() const noexcept { return movement; }
    MeterLevels& getMeters() noexcept { return meters; }
    ScopeTap& getScope() noexcept { return scope; }
    UndoHistory& getUndo() noexcept { return undo; }
    Lines& getLines() noexcept { return lines; }
    PresetManager& getPresets() noexcept { return presets; }

    //==============================================================================
    // The chain (see Stack.h)
    bool isAddedEffect() const noexcept { return parent != nullptr; }
    AfaxProcessor& getMain() noexcept { return parent != nullptr ? *parent : *this; }
    Stack& getStack() noexcept { return *getMain().stack; }

    static constexpr double maxLatencySeconds = 0.05; // of one effect

    void prepareUnit (double sampleRate, int blockSize, int channels);
    void releaseUnit();
    void serviceUnit();
    bool isUnitReady() const noexcept { return unitReady; }
    void updateLatency();
    int getUnitLatency() const noexcept { return host.get (host.getActiveIndex()).getLatencySamples(); }
    double getUnitTail() const { return host.get (host.getActiveIndex()).getTailSeconds(); }

    /** The switch on the effect's tile. */
    juce::AudioParameterBool& getOnParam() const noexcept { return parent != nullptr ? *bypassParam : *mainOnParam; } // an added effect's is upside down
    bool isUnitOn() const noexcept { return getOnParam().get() != (parent != nullptr); }
    void setUnitOnQuietly (bool on) { getOnParam().setValueNotifyingHost (on == (parent != nullptr) ? 0.0f : 1.0f); }

    /** One effect with everything that belongs to its sound, for projects, stacks and copies. */
    static inline const juce::Identifier soundType { "SOUND" };
    static EffectId effectOfSound (const juce::ValueTree&); // EffectId::count when it isn't a known one
    juce::ValueTree toSound() const;
    bool fromSound (const juce::ValueTree&, bool undoable);
    /** Its versions 1-4 and its view. */
    juce::ValueTree toEditorTree() const;
    void fromEditorTree (const juce::ValueTree& parentOfIt);

    // Audio thread.
    void processUnit (juce::AudioBuffer<float>&, const juce::AudioBuffer<float>* sidechain, double bpm, double beats, bool alone) noexcept;
    bool hearsKey() const noexcept;
    bool isMoving() const noexcept { return movement.isMoving(); }
    void enterChain() noexcept;
    void flushUnit() noexcept;

    /** Resting while there is nothing to do (see Stack::runUnit). */
    struct Rest
    {
        std::atomic<bool> resting { false };
        bool quiet = false;         // nothing comes in, nobody is at the controls, and the effect itself gives nothing
        int quietFor = 0;           // for that many samples
        std::int64_t restedFor = 0; // samples
        std::uint64_t settings = 0; // what everything was set to
        double bpm = 0.0;
    } idle;
    bool settingsMoved (double bpm) noexcept;
    bool canRest() const noexcept { return ! isMoving() && (stopped || host.canRest ((int) getSelectedEffect())); }
    void rest (juce::AudioBuffer<float>&, double bpm, double beats) noexcept;
    void wakeUp() noexcept;

    /** Set Level: listens to the track, then sets the Trim parameter. Message thread. */
    SetLevel& getSetLevel() noexcept { return setLevel; }

    /** Focus and Set Level make no sense for the two effects that own the whole mix's level. */
    static bool canFocus (EffectId id) noexcept { return id != EffectId::masteri && id != EffectId::limitteri; }

    /** While the preset browser is open, Level Match runs whatever its switch says, so louder
        presets don't win. The parameter itself, and offline bounces, are left alone. */
    void setAuditioning (bool a) noexcept { auditioning.store (a); }
    bool isAuditioning() const noexcept { return auditioning.load(); }
    bool isLevelMatching() const noexcept { return gainMatchParam->get() || (auditioning.load() && ! isNonRealtime()); }

    /** Editor view mode (Simple / Advanced), saved with the session. */
    bool getUiAdvanced() const noexcept { return uiAdvanced.load(); }
    void setUiAdvanced (bool a) noexcept { uiAdvanced.store (a); }

    /** How large somebody made the window: 1 is its normal size, 0 when nobody has resized it. Saved with the project. */
    float getWindowScale() const noexcept { return windowScale.load(); }
    void setWindowScale (float s) noexcept { windowScale.store (s); }
    LastWindowSize& getLastWindowSize() noexcept { return lastWindowSize; }

    /** Current Level Match correction in dB (for the editor). */
    float getLevelMatchDb() const noexcept { return levelMatchDb.load (std::memory_order_relaxed); }

    /** Prepares the selected effect and frees unused ones. Runs on a message-thread
        timer; public so tests and offline tools can drive it directly. */
    void serviceEffects();

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (
        std::vector<std::unique_ptr<Effect>>& effects, bool forHost = true);

private:
    void timerCallback() override { serviceEffects(); }
    void findParameters();
    bool updateSwitch (int numSamples) noexcept;
    void processEffect (const ProcessContext&) noexcept;
    void splitFocus (juce::AudioBuffer<float>& main, int numSamples, int numChannels) noexcept;
    void updateLevelMatch (const juce::AudioBuffer<float>& fx, int numSamples, int numChannels);
    void stopResting() noexcept;

    AfaxProcessor* const parent = nullptr; // the main effect, for an added one
    const EffectId only = EffectId::count; // the one effect an added one has

    EffectHost host;
    juce::AudioProcessorValueTreeState state;
    Movement movement { state, host.all() };
    double songBeats = 0.0; // where the next block starts when the host doesn't say
    dsp::Meter meter;        // how the song counts right now; the main effect keeps it for the whole chain

    juce::AudioParameterChoice* effectParam = nullptr;
    juce::AudioParameterFloat* inGainParam = nullptr;
    juce::AudioParameterFloat* outGainParam = nullptr;
    juce::AudioParameterFloat* mixParam = nullptr;
    juce::AudioParameterBool* bypassParam = nullptr;
    juce::AudioParameterBool* mainOnParam = nullptr;
    juce::AudioParameterBool* deltaParam = nullptr;
    juce::AudioParameterBool* gainMatchParam = nullptr;
    juce::AudioParameterFloat* trimParam = nullptr;
    juce::AudioParameterBool* focusParam = nullptr;
    juce::AudioParameterFloat* focusLowParam = nullptr;
    juce::AudioParameterFloat* focusHighParam = nullptr;
    juce::AudioParameterChoice* focusPartParam = nullptr;
    juce::AudioParameterChoice* focusWhenParam = nullptr;
    juce::AudioParameterBool* focusListenParam = nullptr;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain, outGain;
    juce::SmoothedValue<float> mix, wetAmount, deltaAmount, blendGain;

    juce::AudioBuffer<float> dryBuffer, fadeBuffer;
    dsp::DelayLine dryDelay; // keeps the dry path aligned with effects that have latency

    // Effects with crossovers turn the phase of the sound. For Mix and Delta the dry signal turns too.
    void turnDry (bool focusing, int numSamples, int numChannels) noexcept;
    std::array<dsp::Crossover, Effect::maxCrossovers> dryTurn;
    juce::SmoothedValue<float> turnAmount;
    int turnEffect = -1, turnCount = 0; // whose crossovers it has now
    MeterLevels meters;
    ScopeTap scope;

    // Focus: the effect gets one part of the sound; the rest waits here for its latency.
    dsp::FocusSplit focusSplit;
    juce::AudioBuffer<float> restBuffer;
    dsp::DelayLine restDelay;
    juce::SmoothedValue<float> focusAmount, listenAmount;
    bool focusRunning = false;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> trimGain;
    SetLevel setLevel;
    std::atomic<bool> auditioning { false };

    // Level Match: slow power averages of the dry and processed signals.
    double matchDryPow = 0.0, matchFxPow = 0.0;
    juce::SmoothedValue<float> matchGain;
    std::atomic<float> levelMatchDb { 0.0f };
    static constexpr double matchSeconds = 1.5;

    std::vector<std::atomic<float>*> sharedParams; // all that changes the sound besides the effect's own controls

    UndoHistory undo { *this };
    Lines lines { state, undo, host.all() };
    PresetManager presets { state, undo, host.all() };
    std::atomic<bool> uiAdvanced { false };
    std::atomic<float> windowScale { 0.0f };
    LastWindowSize lastWindowSize;

    bool unitReady = false; // guarded by the stack's lock
    // Audio thread. An effect that is switched off stops working; switched on again, it starts afresh and
    // is heard once its latency has passed.
    bool alone = true, hasPlayed = false, stopped = false;
    int offFor = 0, warmUp = 0;

    std::unique_ptr<Stack> stack; // last: its effects use the undo history above
};

} // namespace afax
