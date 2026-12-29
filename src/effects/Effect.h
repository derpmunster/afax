#pragma once

#include "EffectRegistry.h"
#include "dsp/Meter.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace afax
{

/** Audio handed to an effect for one block. */
struct ProcessContext
{
    juce::AudioBuffer<float>& main;                // in-place: input in, output out
    const juce::AudioBuffer<float>* sidechain;     // nullptr when the host has no key input connected
    double bpm = 120.0;                            // host tempo (120 when unknown)
    bool nonRealtime = false;                      // offline render: blocking and allocating are fine
    double beats = 0.0;                            // song position of the first sample, in quarter notes; runs on when the host is stopped
    dsp::Meter meter {};                           // how the song counts, and whether it plays

    /** The same moment with other audio in it. */
    ProcessContext with (juce::AudioBuffer<float>& otherMain) const { return { otherMain, sidechain, bpm, nonRealtime, beats, meter }; }
};

/** A control shown in the editor. Simple controls appear by default; the rest
    appear when the user opens Advanced. */
struct ParamSpec
{
    juce::String id;
    juce::String label;
    bool simple = false;
    juce::String group; // Advanced view shows each group as its own row
    juce::String help;  // one plain-words sentence: the tooltip, and the manual's text
};

/** Long-term tonal balance in 1/3-octave bands (Maisteri): the output, the genre's
    target range and an optional reference track, each in dB relative to its own
    100 Hz - 10 kHz average. */
struct TonalBalance
{
    static constexpr int numBands = 29; // 31.5 Hz .. 20 kHz
    static float bandFrequency (int band) noexcept { return 1000.0f * std::pow (2.0f, (float) (band - 15) / 3.0f); }
    std::array<float, numBands> master {}, targetLow {}, targetHigh {}, reference {};
    bool haveMaster = false, haveTarget = false, haveReference = false;
    juce::String targetName;
};

/** One moment of a compressor's history: the level it listened to, and how far it turned
    the sound down (dB, positive). */
struct GainMoment
{
    float levelDb = -100.0f, reductionDb = 0.0f;
};

/** Interface every ÄfÄX effect implements.

    Lifecycle (see DECISIONS.md D4):
    - Construction must be cheap: no buffers, FFTs or tables. All effects are
      constructed with the plugin, but only the selected one is ever prepared.
    - prepare() allocates everything the effect needs. Called on the message thread
      (or inline during offline rendering), never concurrently with process().
    - release() frees that memory again. Called on the message thread after the
      effect has been switched away from.
    - process() runs on the audio thread: no allocation, locks, I/O or exceptions.

    Parameters are registered once, up front, with IDs that start with
    "<effect key>." and never change after a public release. */
class Effect
{
public:
    explicit Effect (EffectId idIn) : id (idIn) {}
    virtual ~Effect() = default;

    EffectId getId() const noexcept { return id; }
    const EffectInfo& getInfo() const noexcept { return getEffectInfo (id); }

    /** Add this effect's parameters to its own group (shown as a folder in hosts). */
    virtual void addParameters (juce::AudioProcessorParameterGroup&) {}

    /** Bind to parameters after the value tree exists (cache raw pointers here). */
    virtual void attach (juce::AudioProcessorValueTreeState&) {}

    virtual void prepare (const juce::dsp::ProcessSpec& spec) = 0;
    virtual void release() {}
    virtual void reset() = 0;
    virtual void process (const ProcessContext& context) = 0;

    /** Controls for the editor, in display order. */
    virtual const std::vector<ParamSpec>& getUiParams() const
    {
        static const std::vector<ParamSpec> noParams;
        return noParams;
    }

    /** Current gain reduction in dB (positive number), for dynamics effects. Any thread. */
    virtual bool hasGainReductionMeter() const { return false; }
    virtual float getGainReductionDb() const { return 0.0f; }
    /** Per-band gain reduction, for effects that work in bands (0 = one meter for everything). */
    virtual int getNumGainReductionBands() const { return 0; }
    virtual float getBandGainReductionDb (int /*band*/) const { return 0.0f; }
    virtual juce::String getGainReductionBandName (int /*band*/) const { return {}; }

    /** Optional scrolling history of the gain reduction. Copies the newest `num` moments,
        oldest first, and returns how many have been recorded in total. Message thread. */
    static constexpr int gainMomentsPerSecond = 100;
    virtual bool hasGainHistory() const { return false; }
    virtual unsigned readGainHistory (GainMoment* /*dest*/, int /*num*/) const { return 0; }
    /** True when the history is that of a gate: it shows who got in, not how far the sound was turned down. */
    virtual bool isGate() const { return false; }

    /** The note that comes in and the note that goes out right now, in Hz; 0 for none. Any thread. */
    virtual std::pair<float, float> getNotes() const { return {}; }

    /** What Mix has to add at `mix` (0..1) for the blend to be as loud as the sound itself. Two halves of one
        sound make a whole one; half a sound and half of another one are 3 dB short of it. Audio thread. */
    virtual float getBlendGain (float /*mix*/) const noexcept { return 1.0f; }

    /** Short live readout for the status line (e.g. "-9.8 LUFS"). Message thread. */
    virtual juce::String getStatusText() const { return {}; }

    /** Optional live gauge position 0..1 for a needle in the readout (below 0: no gauge),
        and a warning flag that lights the lamp harder. Message thread. */
    virtual float getGaugePosition() const { return -1.0f; }
    virtual bool isWarning() const { return false; }

    /** Frequency response in dB for a curve display (message thread; reads parameters only). */
    virtual bool hasResponseCurve() const { return false; }
    virtual float getResponseDb (float /*freqHz*/) const { return 0.0f; }

    /** What the editor shows for a control where that isn't simply its parameter: for a switch 1 or 0, for a menu the
        number of an entry, or `none` for none of them. Message thread. */
    static constexpr int itself = -2, none = -1;
    virtual int getShown (const juce::String& /*controlId*/) const { return itself; }

    /** Somebody picked `value` for a menu or a switch in the editor. Where other controls go with it, the effect sets all of
        them with `set` and returns true; otherwise the editor sets that one control. Message thread. */
    using SetControl = std::function<void (const juce::String& controlId, float plainValue)>;
    virtual bool pick (const juce::String& /*controlId*/, int /*value*/, const SetControl& /*set*/) { return false; }

    /** Called ~20 times a second on the message thread while this effect is active.
        Effects may set their own parameters here (e.g. an assistant applying results). */
    virtual void messageThreadTick (juce::AudioProcessorValueTreeState&) {}

    /** Optional live spectrum feed for the editor. The audio thread writes only while
        the editor has asked for it; readAnalyser (message thread) copies the latest
        samples and returns how many it copied (0 when the effect is not prepared). */
    virtual bool getTonalBalance (TonalBalance&) const { return false; }

    virtual bool hasAnalyser() const { return false; }
    virtual void setAnalyserActive (bool) {}
    virtual int readAnalyser (float* /*dest*/, int /*num*/, double& /*sampleRate*/) { return 0; }
    /** The same moment before the effect, for a before/after display (0: not offered). */
    virtual int readAnalyserBefore (float* /*dest*/, int /*num*/, double& /*sampleRate*/) { return 0; }

    /** Movement (Amount and Motion): the audio thread can stand in for what a control is set
        to, without touching the parameter the host automates. Controls are numbered in the
        order they were registered. */
    virtual int getNumControls() const noexcept { return 0; }
    virtual const juce::String& getControlId (int /*control*/) const { static const juce::String noId; return noId; }
    virtual void moveControl (int /*control*/, float /*plainValue*/) noexcept {}
    virtual void releaseControl (int /*control*/) noexcept {}
    /** What the effect hears from a control. False when that is the parameter itself, because nothing moves it. Any thread. */
    virtual bool getMovedValue (int /*control*/, float& /*plainValue*/) const noexcept { return false; }

    /** What the effect makes of a control: the moved value, or the position that a knob stands for. False when that is
        what the parameter says. Any thread. */
    virtual bool getWorkingValue (int control, float& plainValue) const noexcept { return getMovedValue (control, plainValue); }
    /** False while another control has put this one out of use. Any thread. */
    virtual bool usesControl (int /*control*/) const noexcept { return true; }

    virtual bool usesSidechain() const { return false; }

    /** Crossovers inside the effect turn the phase of everything that goes through them. This gives
        their frequencies, so that the dry signal can turn the same way and Mix doesn't thin the
        sound. Returns how many there are. Audio thread. */
    static constexpr int maxCrossovers = 2;
    virtual int getCrossovers (float* /*hz*/) const noexcept { return 0; }

    /** Fixes that would change how a project sounds are left out of projects, versions and presets
        saved before them. Loading a factory preset brings them in. This is whose sound an effect has:
        that of before v1.0.0, that of v1.0.0, or its own. */
    enum class Sound { beforeV1, v1, latest };
    void setSound (Sound s) noexcept
    {
        if (s == Sound::beforeV1 && ! changedInV1())
            s = Sound::v1;
        if (s == Sound::v1 && ! changedSinceV1())
            s = Sound::latest;
        whoseSound.store (s);
    }
    Sound getSound() const noexcept { return whoseSound.load (std::memory_order_relaxed); }
    bool isFromBeforeV1() const noexcept { return getSound() == Sound::beforeV1; }
    bool isFromV1() const noexcept { return getSound() != Sound::latest; } // or from before it
    virtual bool changedInV1() const noexcept { return false; }
    virtual bool changedSinceV1() const noexcept { return false; }

    virtual int getLatencySamples() const { return 0; }
    virtual double getTailSeconds() const { return 0.0; }

    /** Resting (DECISIONS.md D101): once nothing has come in or gone out for a few seconds, process() isn't called any
        more until a sound comes in or somebody touches a control. By then everything an effect remembers has faded, or
        it says here that it needs more time, like a compressor that hasn't quite let go yet. Audio thread. */
    virtual bool canRest() const noexcept { return true; }
    /** Takes the place of process() meanwhile. Sweeps, random numbers and all else that runs on a clock go on, to be
        exactly where they would have been without the rest. There is only silence in `main`. Audio thread. */
    virtual void rest (const ProcessContext&) noexcept {}
    /** Another number whenever one of its controls has moved. */
    virtual std::uint64_t getControlsState() const noexcept { return 0; }

private:
    EffectId id;
    std::atomic<Sound> whoseSound { Sound::latest };
};

/** Builds one (unprepared) instance of each effect, in EffectId order. */
std::vector<std::unique_ptr<Effect>> createAllEffects();

/** The same list with only one effect in it and nothing in the other places, for an added
    effect in the chain (see Stack.h). */
std::vector<std::unique_ptr<Effect>> createOneEffect (EffectId);

} // namespace afax
