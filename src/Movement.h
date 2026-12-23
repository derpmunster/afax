#pragma once

#include "dsp/DspCore.h"
#include "effects/Effect.h"
#include <vector>

namespace afax
{

/** Parameter IDs of the movement tools (v0.7.0). Frozen public contract: never rename. */
namespace ParamIDs
{
    inline constexpr const char* amount       = "amount";
    inline constexpr const char* motion       = "motion";
    inline constexpr const char* motionSource = "motion_source";
    inline constexpr const char* motionTarget = "motion_target";
    inline constexpr const char* motionDepth  = "motion_depth";
    inline constexpr const char* motionNote   = "motion_note";
    inline constexpr const char* motionShape  = "motion_shape";
    inline constexpr const char* motionSpeed  = "motion_speed";

    /** Everything Amount and Motion remember: presets, Compare and undo treat them as one set. */
    inline constexpr const char* movement[] { amount, motion, motionSource, motionTarget, motionDepth, motionNote, motionShape, motionSpeed };
} // namespace ParamIDs

/** Amount and Motion: works out what each control of the selected effect is worth right now.

    The host's parameters are never written, because that would fight automation and fill the
    undo history. Instead the effect reads a moved value for as long as something moves it
    (Effect::moveControl), and the parameter itself again afterwards.

    Amount takes the current settings from subtle (0 %) through as set (100 %) to extreme (150 %).
    Every effect has a short list of controls that carry its effect, each with the value where it
    does nothing; Amount scales the distance from there. It therefore works for every preset,
    the user's own included, and keeps working while knobs are turned.

    Motion moves one control with a tempo-synced shape, the input's level or the sidechain's. */
class Movement
{
public:
    enum Source { lfo, envelope, sidechain };
    enum Shape { sine, triangle, rising, falling, square, steps, drift };

    /** Adds the parameters. Call after every effect has registered its own. */
    static void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout&, const std::vector<std::unique_ptr<Effect>>&);

    Movement (juce::AudioProcessorValueTreeState&, std::vector<std::unique_ptr<Effect>>&);

    void prepare (double sampleRate);

    /** True while something changes within a block, so it has to be processed in short steps. */
    bool isMoving() const noexcept;
    /** Motion follows the sidechain. */
    bool listensToKey() const noexcept { return onParam->load (std::memory_order_relaxed) > 0.5f && juce::roundToInt (sourceParam->load (std::memory_order_relaxed)) == sidechain; }
    static constexpr int stepSamples = 64;

    /** Moves the controls of `effect` for the audio in `block`, just before the effect gets it. Audio thread. */
    void advance (int effect, const ProcessContext& block) noexcept;

    /** Amount turns the Mix down below 100 % on effects whose own controls can't make them subtle. */
    float getMixScale() const noexcept { return mixScale; }

    /** The control Motion moves on this effect: the chosen one, or the effect's usual one when the
        choice belongs to another effect. */
    int getTarget (int effect) const noexcept;
    bool canMove (int effect, int control) const noexcept { return effects[(size_t) effect].controls[(size_t) control].movable; }

    /** What to set motion_target to for a control (its place in the frozen FL parameter list). */
    static int targetFor (const juce::String& parameterId);
    static constexpr int maxTarget = 1023;

    /** Where a shape is at `phase` (0..1) of `cycle`, from -1 to 1. */
    static float shapeAt (int shape, double phase, juce::int64 cycle) noexcept;

private:
    /** One rule of an effect's Amount list, with values between 0 and 1 of the control's travel. */
    struct Rule
    {
        struct Condition { int control = -1; juce::uint32 mask = 0; bool others = false; };
        float neutral = 0.0f, below = 1.0f, above = 1.0f, lowest = 0.0f, highest = 1.0f;
        Condition when[2];
    };
    struct Control
    {
        std::atomic<float>* host = nullptr;
        const juce::NormalisableRange<float>* range = nullptr;
        bool movable = false;
        int target = -1; // its number in motion_target
        std::vector<Rule> rules;
        // Audio thread:
        bool moved = false;
    };
    struct Controls
    {
        Effect* effect = nullptr;
        std::vector<Control> controls;
        std::vector<Rule> mixRules;
        int usual = -1;       // what Motion moves until another control is chosen
        bool anyMoved = false;
    };

    bool applies (const Controls&, const Rule&) const noexcept;
    float follow (const juce::AudioBuffer<float>& key, int numSamples) noexcept;

    std::vector<Controls> effects;
    std::atomic<float>*amountParam, *onParam, *sourceParam, *targetParam, *depthParam, *noteParam, *shapeParam, *speedParam;

    // Audio thread:
    double sampleRate = 48000.0;
    juce::SmoothedValue<float> amount;
    float mixScale = 1.0f;
    int lastEffect = -1, moving = -1;
    float fade = 0.0f;     // Motion comes and goes over 30 ms
    float value = 0.0f;    // -1..1, smoothed
    dsp::PlayingLevel playing;
    bool started = false;  // value starts where the source is, not at 0
};

} // namespace afax
