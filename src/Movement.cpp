#include "Movement.h"
#include "../fl/FlParamOrder.h"
#include "effects/ControlHelp.h"
#include "effects/EffectBase.h"

namespace afax
{

namespace
{
    /** One control Amount works on. `neutral` is the value (as shown on the knob) where it does
        nothing. `below` and `above` say how much of the change it takes under and over 100 %.
        Above 100 % it never goes past `limit`, so feedback can't run away. */
    struct AmountRule
    {
        const char* control;
        float neutral;
        float below = 1.0f, above = 1.0f;
        float limit = std::numeric_limits<float>::max();
        struct When { const char* control = nullptr; juce::uint32 choices = 0; bool others = false; } when = {}, andWhen = {}; // only with one of these choices set, or only with any other
    };

    constexpr juce::uint32 choice (std::initializer_list<int> items)
    {
        juce::uint32 mask = 0;
        for (int i : items)
            mask |= juce::uint32 (1) << i;
        return mask;
    }

    const std::vector<AmountRule>& amountRules (EffectId id)
    {
        using R = std::vector<AmountRule>;
        static const auto all = []
        {
            std::array<R, (size_t) numEffects> t;
            auto& eq = t[(size_t) EffectId::iikuu];
            static const char* const bands[][4] {
                { "b1gain", "b1dynrange", "b1freq", "b1type" }, { "b2gain", "b2dynrange", "b2freq", "b2type" },
                { "b3gain", "b3dynrange", "b3freq", "b3type" }, { "b4gain", "b4dynrange", "b4freq", "b4type" },
                { "b5gain", "b5dynrange", "b5freq", "b5type" }, { "b6gain", "b6dynrange", "b6freq", "b6type" },
                { "b7gain", "b7dynrange", "b7freq", "b7type" }, { "b8gain", "b8dynrange", "b8freq", "b8type" } };
            for (const auto& b : bands)
            {
                eq.push_back ({ b[0], 0.0f, 1.0f, 0.7f });
                eq.push_back ({ b[1], 0.0f });
                eq.push_back ({ b[2], 20.0f, 1.0f, 0.1f, 20000.0f, { b[3], choice ({ 3 }) } }); // a low cut opens downwards
                eq.push_back ({ b[2], 20000.0f, 1.0f, 0.1f, 20.0f, { b[3], choice ({ 4 }) } }); // a high cut upwards
            }
            eq.push_back ({ "makeroom", 0.0f });
            eq.push_back ({ "tame", 0.0f });

            t[(size_t) EffectId::moltibandi] = R { { "lowamount", 0.0f }, { "midamount", 0.0f }, { "highamount", 0.0f }, { "upward", 0.0f }, { "density", 0.0f },
                                                   { "lowgain", 0.0f, 1.0f, 0.5f }, { "midgain", 0.0f, 1.0f, 0.5f }, { "highgain", 0.0f, 1.0f, 0.5f } };
            t[(size_t) EffectId::masteri] = R { { "loudness", 0.0f, 0.8f, 0.4f }, { "glue", 0.0f }, { "warmth", 0.0f }, { "tone", 0.0f }, { "bass", 0.0f }, { "air", 0.0f },
                                                { "width", 100.0f }, { "b1gain", 0.0f }, { "b2gain", 0.0f }, { "b3gain", 0.0f }, { "b4gain", 0.0f } };
            t[(size_t) EffectId::presoori] = R { { "threshold", 0.0f, 0.0f, 0.3f }, { "punch", 0.0f, 0.0f, 1.0f }, { "saturation", 0.0f, 0.0f, 1.0f },
                                                 { "mix", 0.0f, 1.0f, 0.0f } }; // less is blended, because a higher threshold would need another Gain
            t[(size_t) EffectId::diilei] = R { { "level", 0.0f, 1.0f, 0.6f }, { "feedback", 0.0f, 0.7f, 0.7f, 92.0f }, { "smear", 0.0f }, { "pitchamt", 0.0f, 0.5f, 0.5f } };
            t[(size_t) EffectId::riiverbi] = R { { "level", 0.0f, 1.0f, 0.3f }, { "decay", 0.2f, 0.4f, 0.3f }, { "bloom", 0.0f }, { "shimmer", 0.0f } };
            t[(size_t) EffectId::flainsari] = R { { "depth", 0.0f, 0.8f, 1.0f }, { "feedback", 0.0f, 1.0f, 1.0f, 90.0f }, { "mix", 0.0f } };
            t[(size_t) EffectId::feisseri] = R { { "depth", 0.0f, 0.8f, 1.0f }, { "feedback", 0.0f, 1.0f, 1.0f, 90.0f }, { "mix", 0.0f }, { "follow", 0.0f }, { "sharp", 0.0f, 0.5f, 0.5f } };
            t[(size_t) EffectId::dissari] = R { { "drive", 0.0f, 1.0f, 0.85f }, { "bias", 0.0f }, { "tone", 0.0f, 0.5f, 0.3f },
                                                { "mix", 0.0f, 0.6f, 0.0f, 100.0f, { "cabinet", choice ({ 0 }) }, { "cleanlow", choice ({ 20 }) } } }; // no dry guitar beside a cabinet, or beside lows that a crossover turned (20 Hz is off)
            t[(size_t) EffectId::bittikrassari] = R { { "bits", 16.0f, 1.0f, 0.6f }, { "rate", 48000.0f, 1.0f, 0.5f }, { "noise", 0.0f }, { "wobble", 0.0f }, { "glitch", 0.0f }, { "jitter", 0.0f },
                                                      { "mix", 0.0f, 0.8f, 0.0f, 100.0f, { "beat", choice ({ 1, 2, 3, 4 }) } } }; // a stutter can only be mixed in
            t[(size_t) EffectId::nakkimuki] = R { { "fat", 0.0f }, { "grease", 0.0f }, { "lard", 0.0f }, { "subnote", 0.0f } };
            t[(size_t) EffectId::limitteri] = R { { "gain", 0.0f, 1.0f, 0.6f }, { "clip", 0.0f } };
            t[(size_t) EffectId::diiassari] = R { { "threshold", 0.0f, 0.6f, 0.4f }, { "range", 0.0f }, { "harsh", 0.0f } };
            t[(size_t) EffectId::chorus] = R { { "depth", 0.0f, 0.7f }, { "level", 0.0f, 1.0f, 0.6f, 100.0f, { "killdry", choice ({ 0 }) } }, { "feedback", 0.0f, 1.0f, 1.0f, 70.0f }, { "timing", 0.0f, 0.5f, 0.5f } };
            t[(size_t) EffectId::loyly] = R { { "warmth", 0.0f }, { "worn", 0.0f }, { "grain", 0.0f }, { "wobble", 0.0f }, { "crackle", 0.0f } };
            const AmountRule::When single { "routing", choice ({ 0 }) }, lowPass { "type", choice ({ 0, 1, 4, 5, 6, 8 }) }, highPass { "type", choice ({ 3, 7, 11 }) };
            t[(size_t) EffectId::suodatin] = R { { "cutoff", 20000.0f, 1.0f, 0.3f, 20.0f, lowPass, single }, { "cutoff", 20.0f, 1.0f, 0.3f, 20000.0f, highPass, single },
                                                 { "resonance", 0.0f, 0.6f, 0.6f, 92.0f }, { "drive", 0.0f }, { "envamount", 0.0f }, { "lfodepth", 0.0f }, { "seqamount", 0.0f }, { "formant", 0.0f, 0.5f, 0.3f },
                                                 { "mix", 0.0f, 1.0f, 0.0f, 100.0f, { "type", ~(lowPass.choices | highPass.choices) } },
                                                 { "mix", 0.0f, 1.0f, 0.0f, 100.0f, { "type", lowPass.choices | highPass.choices }, { "routing", ~single.choices } } };
            // A fifth has to stay a fifth, so what changes the note is blended with the sound itself.
            const AmountRule::When ownNote { "pitch", choice ({ 0 }) }, otherNote { "pitch", choice ({ 0 }), true };
            constexpr float any = std::numeric_limits<float>::max();
            t[(size_t) EffectId::peikko] = R { { "formant", 0.0f, 1.0f, 0.6f, any, ownNote }, { "formant", 0.0f, 0.0f, 0.6f, any, otherNote }, { "scatter", 0.0f }, { "spread", 0.0f },
                                               { "grain", 10.0f, 0.6f, 0.4f, any, { "mode", choice ({ 0 }) } },
                                               { "mix", 0.0f, 1.0f, 0.0f, 100.0f, otherNote }, { "mix", 0.0f, 1.0f, 0.0f, 100.0f, { "freeze", choice ({ 1 }) } },
                                               { "mix", 0.0f, 1.0f, 0.0f, 100.0f, { "melody", choice ({ 1, 2 }) }, { "mode", choice ({ 0 }) } },
                                               { "mix", 0.0f, 1.0f, 0.0f, 100.0f, { "repeat", choice ({ 1, 2, 3, 4 }) } } }; // a repeat can only be mixed in
            t[(size_t) EffectId::takakontti] = R { { "boost", 0.0f }, { "presence", 0.0f, 1.0f, 0.6f }, { "even", 0.0f }, { "level", 0.0f } };
            t[(size_t) EffectId::viritys] = R { { "correct", 0.0f, 1.0f, 0.0f }, { "mumble", 0.0f }, { "vibrato", 0.0f }, { "formant", 0.0f, 1.0f, 0.3f } };
            t[(size_t) EffectId::tuiske] = R { { "air", 0.0f }, { "presence", 0.0f }, { "body", 0.0f }, { "lows", 0.0f }, { "crush", 0.0f }, { "level", 0.0f } };
            t[(size_t) EffectId::portsari] = R { { "range", 0.0f }, { "tail", 0.0f } };
            // A step down has to stay a step down, so Pitch is left alone.
            t[(size_t) EffectId::hanuri] = R { { "detune", 0.0f }, { "level", 0.0f, 1.0f, 0.6f, 100.0f, { "killdry", choice ({ 0 }) } }, { "mix", 0.0f, 1.0f, 0.0f, 100.0f, { "killdry", choice ({ 1 }) } },
                                               { "feedback", 0.0f, 0.7f, 0.7f, 92.0f }, { "age", 0.0f } };
            t[(size_t) EffectId::majakka] = R { { "depth", 0.0f }, { "level", 0.0f } };
            t[(size_t) EffectId::hella] = R { { "low", 0.0f }, { "lowcut", 0.0f }, { "mid", 0.0f }, { "high", 0.0f }, { "highcut", 0.0f }, { "drive", 0.0f }, { "level", 0.0f } };
            return t;
        }();
        return all[(size_t) id];
    }

    /** What Motion moves until something else is chosen: the control most worth moving. */
    const char* usualTarget (EffectId id)
    {
        switch (id)
        {
            case EffectId::iikuu:         return "b3gain";
            case EffectId::moltibandi:    return "midgain";
            case EffectId::masteri:       return "width";
            case EffectId::presoori:      return "threshold";
            case EffectId::diilei:        return "level";
            case EffectId::riiverbi:      return "level";
            case EffectId::flainsari:     return "feedback";
            case EffectId::feisseri:      return "centre";
            case EffectId::dissari:       return "drive";
            case EffectId::bittikrassari: return "rate";
            case EffectId::nakkimuki:     return "fat";
            case EffectId::limitteri:     return "gain";
            case EffectId::diiassari:     return "threshold";
            case EffectId::chorus:        return "depth";
            case EffectId::loyly:         return "warmth";
            case EffectId::suodatin:      return "cutoff";
            case EffectId::peikko:        return "formant";
            case EffectId::takakontti:    return "boost";
            case EffectId::viritys:       return "formant";
            case EffectId::tuiske:        return "air";
            case EffectId::portsari:      return "range";
            case EffectId::hanuri:        return "detune";
            case EffectId::majakka:       return "rate";
            case EffectId::hella:         return "mid";
            case EffectId::count:         break;
        }
        return "";
    }

    /** These change the plugin's latency, which has to stand still while the song plays. */
    bool isFixed (const juce::String& id) { return id.endsWith (".lookahead"); }

} // namespace

//==============================================================================
int Movement::targetFor (const juce::String& id)
{
    for (int i = 0; i < (int) std::size (flParamIds); ++i)
        if (id == flParamIds[i])
            return i;
    return 0;
}

void Movement::addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const std::vector<std::unique_ptr<Effect>>& all)
{
    using namespace juce;
    using Unit = EffectBase::Unit;
    auto withUnit = [] (Unit u)
    {
        return AudioParameterFloatAttributes()
            .withStringFromValueFunction ([u] (float v, int) { return EffectBase::format (v, u); })
            .withValueFromStringFunction ([u] (const String& t) { return EffectBase::parse (t, u, 0.0f); });
    };

    // Hosts show the chosen control by name.
    StringArray names;
    for (const auto* id : flParamIds)
    {
        String name ("Usual control");
        for (const auto& e : all)
        {
            if (e == nullptr)
                continue;
            for (const auto& spec : e->getUiParams())
                if (spec.id == id)
                    name = String::fromUTF8 (e->getInfo().displayName.data(), (int) e->getInfo().displayName.size()) + " " + spec.label;
        }
        names.add (name);
    }

    auto g = std::make_unique<AudioProcessorParameterGroup> ("movement", "Amount and Motion", "|");
    g->addChild (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::amount, 3 }, "Amount", NormalisableRange<float> { 0.0f, 150.0f }, 100.0f, withUnit (Unit::percent)));
    g->addChild (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::motion, 3 }, "Motion", false));
    g->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::motionSource, 3 }, "Motion Source", StringArray { "Shape", "Input Level", "Sidechain" }, 0));
    g->addChild (std::make_unique<AudioParameterInt> (ParameterID { ParamIDs::motionTarget, 3 }, "Motion Control", 0, maxTarget, 0,
                                                      AudioParameterIntAttributes()
                                                          .withStringFromValueFunction ([names] (int v, int) { return v < names.size() ? names[v] : names[0]; })
                                                          .withValueFromStringFunction ([names] (const String& t) { return jmax (0, names.indexOf (t)); })));
    g->addChild (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::motionDepth, 3 }, "Motion Depth", NormalisableRange<float> { -100.0f, 100.0f }, 40.0f, withUnit (Unit::percent)));
    g->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::motionNote, 3 }, "Motion Length", noteDivisionNames(), 12));
    g->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::motionShape, 3 }, "Motion Shape",
                                                         StringArray { "Sine", "Triangle", "Rising", "Falling", "Square", "Steps", "Drift" }, 0));
    NormalisableRange<float> ms { 10.0f, 2000.0f };
    ms.setSkewForCentre (150.0f);
    g->addChild (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::motionSpeed, 3 }, "Motion Speed", ms, 150.0f, withUnit (Unit::ms)));
    layout.add (std::move (g));
}

Movement::Movement (juce::AudioProcessorValueTreeState& state, std::vector<std::unique_ptr<Effect>>& all)
{
    amountParam = state.getRawParameterValue (ParamIDs::amount);
    onParam = state.getRawParameterValue (ParamIDs::motion);
    sourceParam = state.getRawParameterValue (ParamIDs::motionSource);
    targetParam = state.getRawParameterValue (ParamIDs::motionTarget);
    depthParam = state.getRawParameterValue (ParamIDs::motionDepth);
    noteParam = state.getRawParameterValue (ParamIDs::motionNote);
    shapeParam = state.getRawParameterValue (ParamIDs::motionShape);
    speedParam = state.getRawParameterValue (ParamIDs::motionSpeed);

    for (auto& e : all)
    {
        Controls fx;
        if (e == nullptr) // an added effect in the chain has only its own
        {
            effects.push_back (std::move (fx));
            continue;
        }
        fx.effect = e.get();
        const auto prefix = juce::String (e->getInfo().key.data(), e->getInfo().key.size()) + ".";
        auto find = [&e, &prefix] (const char* name)
        {
            for (int i = 0; i < e->getNumControls(); ++i)
                if (e->getControlId (i) == prefix + name)
                    return i;
            return -1;
        };
        for (int i = 0; i < e->getNumControls(); ++i)
        {
            Control c;
            const auto& id = e->getControlId (i);
            auto* param = state.getParameter (id);
            c.host = state.getRawParameterValue (id);
            c.range = &param->getNormalisableRange();
            c.movable = dynamic_cast<juce::AudioParameterFloat*> (param) != nullptr && ! isFixed (id);
            c.target = targetFor (id);
            fx.controls.push_back (std::move (c));
        }
        for (const auto& r : amountRules (e->getId()))
        {
            const bool isMix = juce::StringRef (r.control) == juce::StringRef ("mix");
            const int at = isMix ? -1 : find (r.control);
            jassert (isMix || at >= 0);
            const auto& range = isMix ? state.getParameter ("mix")->getNormalisableRange() : *fx.controls[(size_t) at].range;
            Rule rule;
            rule.neutral = range.convertTo0to1 (r.neutral);
            rule.below = r.below;
            rule.above = r.above;
            if (r.limit < std::numeric_limits<float>::max())
            {
                // Both ways for controls that go both ways (Feedback), otherwise away from the neutral value.
                const bool both = range.start < 0.0f;
                if (both || r.limit < r.neutral)
                    rule.lowest = range.convertTo0to1 (juce::jmax (range.start, both ? -r.limit : r.limit));
                if (both || r.limit > r.neutral)
                    rule.highest = range.convertTo0to1 (juce::jmin (range.end, r.limit));
            }
            int k = 0;
            for (const auto& w : { r.when, r.andWhen })
            {
                if (w.control != nullptr)
                    rule.when[k] = { find (w.control), w.choices, w.others };
                ++k;
            }
            (isMix ? fx.mixRules : fx.controls[(size_t) at].rules).push_back (rule);
        }
        fx.usual = find (usualTarget (e->getId()));
        jassert (fx.usual >= 0 && fx.controls[(size_t) fx.usual].movable);
        effects.push_back (std::move (fx));
    }
}

void Movement::prepare (double sr)
{
    sampleRate = sr;
    amount.reset (sr, 0.05);
    amount.setCurrentAndTargetValue (amountParam->load() / 100.0f);
    lastEffect = moving = -1;
    fade = value = 0.0f;
    playing.reset();
    started = false;
}

int Movement::getTarget (int effect) const noexcept
{
    const auto& fx = effects[(size_t) effect];
    const int wanted = juce::roundToInt (targetParam->load (std::memory_order_relaxed));
    if (wanted > 0)
        for (int i = 0; i < (int) fx.controls.size(); ++i)
            if (fx.controls[(size_t) i].target == wanted && fx.controls[(size_t) i].movable)
                return i;
    return fx.usual;
}

bool Movement::isMoving() const noexcept
{
    return onParam->load (std::memory_order_relaxed) > 0.5f || fade > 0.0f || amount.isSmoothing()
        || ! juce::exactlyEqual (amount.getTargetValue(), amountParam->load (std::memory_order_relaxed) / 100.0f);
}

bool Movement::applies (const Controls& fx, const Rule& r) const noexcept
{
    for (const auto& w : r.when)
        if (w.control >= 0)
        {
            const int now = juce::roundToInt (fx.controls[(size_t) w.control].host->load (std::memory_order_relaxed));
            const bool listed = now >= 0 && now <= 31 && (w.mask >> now & 1u) != 0;
            if (listed == w.others)
                return false;
        }
    return true;
}

float Movement::shapeAt (int shape, double phase, juce::int64 cycle) noexcept
{
    const float x = (float) phase;
    switch (shape)
    {
        case sine:     return std::sin (juce::MathConstants<float>::twoPi * x);
        case triangle: return x < 0.25f ? 4.0f * x : x < 0.75f ? 2.0f - 4.0f * x : 4.0f * x - 4.0f;
        case rising:   return 2.0f * x - 1.0f;
        case falling:  return 1.0f - 2.0f * x;
        case square:   return x < 0.5f ? 1.0f : -1.0f;
        case steps:    return dsp::randomAt (cycle);
        case drift:    return dsp::driftAt ((double) cycle + phase);
        default: break;
    }
    return 0.0f;
}

float Movement::follow (const juce::AudioBuffer<float>& key, int n) noexcept
{
    float peak = 0.0f;
    for (int ch = 0; ch < key.getNumChannels(); ++ch)
        peak = juce::jmax (peak, key.getMagnitude (ch, 0, n));
    return playing.update (peak, n, speedParam->load (std::memory_order_relaxed), sampleRate);
}

void Movement::advance (int index, const ProcessContext& block) noexcept
{
    const int n = block.main.getNumSamples();
    auto& fx = effects[(size_t) index];
    if (index != lastEffect)
    {
        lastEffect = index;
        moving = -1;
        fade = 0.0f;
    }

    // Amount: 0 % leaves a fifth of the effect, 100 % is the setting itself.
    amount.setTargetValue (amountParam->load (std::memory_order_relaxed) / 100.0f);
    const float a = amount.isSmoothing() ? amount.skip (n) : amount.getTargetValue();
    const bool scaling = ! juce::exactlyEqual (a, 1.0f);
    auto scaled = [a] (const Rule& r, float v)
    {
        const float k = 1.0f + (a < 1.0f ? 0.8f * r.below : r.above) * (a - 1.0f);
        const float to = r.neutral + k * (v - r.neutral);
        return a < 1.0f ? to : juce::jlimit (juce::jmin (r.lowest, v), juce::jmax (r.highest, v), to);
    };

    // Motion: a new control waits until the old one is back where it belongs.
    const bool on = onParam->load (std::memory_order_relaxed) > 0.5f;
    const int wanted = on ? getTarget (index) : -1;
    const float fadeStep = (float) ((double) n / (0.03 * sampleRate));
    if (moving != wanted)
        fade = juce::jmax (0.0f, fade - fadeStep);
    if (moving != wanted && fade <= 0.0f)
        moving = wanted;
    if (moving >= 0 && moving == wanted)
        fade = juce::jmin (1.0f, fade + fadeStep);
    if (moving >= 0)
    {
        const int source = juce::roundToInt (sourceParam->load (std::memory_order_relaxed));
        const float depth = depthParam->load (std::memory_order_relaxed) / 100.0f;
        float now = 0.0f;
        if (source == lfo)
        {
            const double length = noteDivisionBeats (juce::roundToInt (noteParam->load (std::memory_order_relaxed)));
            const double at = (block.beats + n * block.bpm / (60.0 * sampleRate)) / length;
            const double cycle = std::floor (at);
            now = 0.5f * depth * shapeAt (juce::roundToInt (shapeParam->load (std::memory_order_relaxed)), at - cycle, (juce::int64) cycle);
        }
        else if (source == envelope)
            now = depth * follow (block.main, n);
        else if (block.sidechain != nullptr)
            now = depth * follow (*block.sidechain, n);
        value += (now - value) * (started ? 1.0f - (float) std::exp (-(double) n / (0.004 * sampleRate)) : 1.0f);
        started = true;
    }
    else
        started = false;

    if (! scaling && moving < 0 && ! fx.anyMoved)
    {
        mixScale = 1.0f;
        return;
    }

    fx.anyMoved = false;
    for (int i = 0; i < (int) fx.controls.size(); ++i)
    {
        auto& c = fx.controls[(size_t) i];
        const Rule* rule = nullptr;
        if (scaling)
            for (const auto& r : c.rules)
                if (applies (fx, r))
                {
                    rule = &r;
                    break;
                }
        if (rule == nullptr && i != moving)
        {
            if (c.moved)
                fx.effect->releaseControl (i);
            c.moved = false;
            continue;
        }
        float v = c.range->convertTo0to1 (c.host->load (std::memory_order_relaxed));
        if (rule != nullptr)
            v = scaled (*rule, v);
        if (i == moving)
            v += fade * value;
        fx.effect->moveControl (i, c.range->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, v)));
        c.moved = fx.anyMoved = true;
    }

    mixScale = 1.0f;
    if (scaling && a < 1.0f)
        for (const auto& r : fx.mixRules)
            if (applies (fx, r))
                mixScale = scaled (r, 1.0f);
}

} // namespace afax
