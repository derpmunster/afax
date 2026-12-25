#pragma once

#include "UndoHistory.h"
#include "dsp/DspCore.h"
#include "effects/Effect.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <memory>
#include <vector>

namespace afax
{

class AfaxProcessor;
class Stack;
struct StackPreset;

/** One of the host parameters that automate the controls of added effects ("Stack Control 1").
    While it is assigned, it takes the name and the text of the control it moves, and the two
    follow each other. Its ID and range never change, so automation stays valid. */
class StackControl final : public juce::AudioParameterFloat,
                           private juce::AudioProcessorParameter::Listener
{
public:
    explicit StackControl (int number);
    ~StackControl() override;

    static juce::String idOf (int number) { return "stack_control_" + juce::String (number); }

    juce::String getName (int maximumLength) const override;
    juce::String getText (float normalised, int maximumLength) const override;
    float getValueForText (const juce::String&) const override;

    /** Message thread, or while a session loads. */
    void assign (std::shared_ptr<AfaxProcessor> unit, const juce::String& paramId, bool takeItsValue);
    void clear();

    std::shared_ptr<AfaxProcessor> getUnit() const;
    juce::RangedAudioParameter* getTarget() const;
    juce::String getTargetId() const;

    /** Passes a change made by the host on to the control. Any thread. */
    void passOn (juce::RangedAudioParameter& target) noexcept;

private:
    void parameterValueChanged (int, float) override;
    void parameterGestureChanged (int, bool starting) override;

    const int number;
    mutable juce::SpinLock lock; // hosts ask for names from any thread; the audio thread never takes it
    std::weak_ptr<AfaxProcessor> unit;
    juce::RangedAudioParameter* target = nullptr; // valid while `unit` is
    juce::String targetId, targetName;
    std::atomic<float> passed { 0.0f }; // the value both sides have
    std::atomic<bool> passing { false }; // the host's value is on its way to the control
};

/** The chain: up to eight effects in one instance, in the order the sound goes through them.

    The *main* effect is the AfaxProcessor the host knows, with all its parameters. Every added
    effect is a slim AfaxProcessor of its own that holds one effect only, so both run the same
    code. With only the main effect in the chain, the sound goes straight through it.

    Threads: the message thread builds a Chain, prepares its effects and leaves it in `pending`.
    The audio thread takes it at a block edge, fades out what is about to change, switches at
    silence, fades in again and leaves the old Chain in `retired`. Only the message thread frees
    anything. `lock` guards the wanted layout between the message thread and hosts that prepare
    or restore a session on another one; the audio thread never takes it. */
class Stack
{
public:
    static constexpr int maxUnits = 8, numControls = 32;
    using Unit = std::shared_ptr<AfaxProcessor>;
    using Layout = std::vector<Unit>;

    explicit Stack (AfaxProcessor& mainEffect);
    ~Stack();

    static void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout&);

    //==============================================================================
    // Editing, message thread. Everything here is one undo step.
    bool add (EffectId, int at = maxUnits);
    bool remove (int index);
    bool move (int from, int to);
    bool replace (int index, EffectId);
    bool duplicate (int index);
    void setOn (int index, bool);

    /** Replaces the whole chain. */
    bool load (const StackPreset&);
    bool loadFile (const juce::File&);
    bool saveFile (const juce::String& name);
    std::vector<juce::File> getUserFiles() const;
    juce::File getUserFolder() const { return userFolder; }
    void setUserFolder (const juce::File& f) { userFolder = f; }

    Layout getLayout() const;
    int size() const;
    bool isOn (int index) const;
    EffectId getEffect (int index) const;

    /** Which effect the editor shows. */
    int getSelected() const;
    void select (int index);

    /** Goes up whenever the chain or the choice changes. */
    unsigned getVersion() const noexcept { return version.load(); }

    //==============================================================================
    // Automation of added effects.
    int controlFor (const AfaxProcessor& unit, const juce::String& paramId) const; // -1: none
    int automate (const Unit&, const juce::String& paramId);                       // -1: all in use
    void stopAutomating (int control);
    int getFreeControl() const; // the one automate() would take; -1: all in use
    StackControl& getControl (int i) { return *controls[(size_t) i]; }

    //==============================================================================
    void prepare (double sampleRate, int blockSize, int channels);
    void release();
    void service();
    int getLatencySamples() const;
    double getTailSeconds() const;
    void process (juce::AudioBuffer<float>& main, const juce::AudioBuffer<float>* sidechain, double bpm, double beats) noexcept;
    /** Audio stopped, or on the audio thread: silences every tail. */
    void flush() noexcept;

    /** What Level Match does to the whole chain; only while it has more than the main effect. */
    float getLevelMatchDb() const noexcept { return matchDb.load (std::memory_order_relaxed); }
    bool isOnlyMain() const;

    /** Effects that are resting right now (tests and tools). */
    int getNumResting() const;
    /** With `false`, effects that would rest go on working in silence, to compare the two. */
    void setRestingAllowed (bool b) noexcept { restingAllowed.store (b); }

    static constexpr double fadeSeconds = 0.008, restSeconds = 5.0;
    static constexpr float silence = 1.0e-7f; // what an effect may still give when it goes to rest

    //==============================================================================
    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);
    static inline const juce::Identifier treeType { "STACK" };

private:
    /** What the audio thread plays. */
    struct Chain
    {
        Layout owned;
        std::vector<AfaxProcessor*> units;
        struct Link { StackControl* control; juce::RangedAudioParameter* target; };
        std::vector<Link> links;
        dsp::DelayLine dry, key; // for more than the main effect only
        juce::AudioBuffer<float> dryBuffer, keyBuffer;
    };
    class LayoutAction;
    enum class Fade { none, out, in };

    Unit makeUnit (EffectId);
    void perform (Layout, const juce::String& name, int newSelection);
    void setLayout (const Layout&, int newSelection);
    void publish();
    std::unique_ptr<Chain> makeChain (const Layout&);
    void discard (Chain*);
    bool contains (const Layout& l, const AfaxProcessor* p) const;
    void resetShared (AfaxProcessor&);
    bool loadSounds (const std::vector<std::pair<juce::ValueTree, bool>>&, const juce::String& name);

    // Audio thread:
    void takePending() noexcept;
    void processPart (juce::AudioBuffer<float>&, const juce::AudioBuffer<float>* key, double bpm, double beats) noexcept;
    void runUnit (AfaxProcessor&, juce::AudioBuffer<float>&, const juce::AudioBuffer<float>* key, double bpm, double beats, bool alone) noexcept;

    AfaxProcessor& mainEffect;
    Unit mainUnit; // points at mainEffect, owns nothing
    std::array<StackControl*, (size_t) numControls> controls {};
    juce::AudioParameterBool *bypassParam, *deltaParam, *matchParam;
    juce::File userFolder;

    juce::CriticalSection lock;
    Layout wanted;
    int selected = 0;
    std::atomic<unsigned> version { 0 };
    std::atomic<bool> forgetSteps { false }; // a session was loaded: the undo steps belong to another chain
    Layout leaving;                          // freed on the message thread only
    bool prepared = false;
    double rate = 48000.0;
    int block = 512, channels = 2;

    std::vector<std::unique_ptr<Chain>> chains; // every one that exists
    std::atomic<Chain*> pending { nullptr }, retired { nullptr };

    // Audio thread:
    Chain *current = nullptr, *next = nullptr;
    Fade fade = Fade::none;
    int fadeLeft = 0, fadeLength = 1, gateFrom = 0;
    juce::SmoothedValue<float> wetAmount, deltaAmount, matchGain;
    double matchDryPow = 0.0, matchFxPow = 0.0;
    std::atomic<float> matchDb { 0.0f };
    std::atomic<bool> restingAllowed { true };
};

} // namespace afax
