#pragma once

// PaineKompura's models of six studio classics (DECISIONS.md D118). Each has its own curve, its own way of
// letting go and its own color, where the older characters share the Compressor in Dynamics.h.

#include "DspCore.h"
#include "Space.h"

namespace afax::dsp
{

enum class Classic { tubeOpto, allButtons, tubeBus, diodeBridge, consoleBus, talkbackSmash };

/** What the knobs ask for, and what a model makes of it: most of the originals had a few fixed positions. */
struct ClassicSettings
{
    float threshold = -18.0f; // dB
    float ratio = 4.0f;
    float attackMs = 10.0f, releaseMs = 120.0f;
    bool autoRelease = false;
    int tubeTime = 0;  // 0 to 5
    float link = 1.0f; // 0 = independent, 1 = fully linked
};

/** The positions of the originals. Each function gives what the model really does with a knob at `v`. */
namespace classics
{
    template <size_t n>
    float nearest (const std::array<float, n>& positions, float v) noexcept
    {
        float best = positions[0];
        for (float x : positions)
            if (std::abs (std::log (x / v)) < std::abs (std::log (best / v)))
                best = x;
        return best;
    }

    inline constexpr float limiting = 20.0f; // the end of the Ratio knob

    inline float ratio (Classic m, float v) noexcept
    {
        switch (m)
        {
            case Classic::tubeOpto:      return v < 10.0f ? 4.0f : limiting; // Compress and Limit
            case Classic::allButtons:    return 16.0f; // "somewhere between 12:1 and 20:1"
            case Classic::diodeBridge:   return nearest (std::array { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f }, v);
            case Classic::consoleBus:    return nearest (std::array { 2.0f, 4.0f, 10.0f }, v);
            case Classic::tubeBus:
            case Classic::talkbackSmash: break;
        }
        return limiting;
    }
    inline float attackMs (Classic m, float v) noexcept
    {
        switch (m)
        {
            case Classic::tubeOpto:      return 10.0f;
            case Classic::allButtons:    return juce::jlimit (0.02f, 0.8f, v);
            case Classic::diodeBridge:   return 3.0f;
            case Classic::consoleBus:    return nearest (std::array { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f }, v);
            case Classic::tubeBus:       return 0.2f; // see tubeTimes
            case Classic::talkbackSmash: break;
        }
        return 0.5f;
    }
    inline float releaseMs (Classic m, float v) noexcept
    {
        switch (m)
        {
            case Classic::allButtons:    return juce::jlimit (50.0f, 1100.0f, v);
            case Classic::diodeBridge:   return nearest (std::array { 100.0f, 400.0f, 800.0f, 1500.0f }, v);
            case Classic::consoleBus:    return nearest (std::array { 100.0f, 300.0f, 600.0f, 1200.0f }, v);
            case Classic::tubeOpto:
            case Classic::tubeBus:
            case Classic::talkbackSmash: break;
        }
        return 80.0f;
    }

    /** Which knobs the original had in some form. */
    inline bool hasRatio (Classic m) noexcept { return m == Classic::tubeOpto || m == Classic::diodeBridge || m == Classic::consoleBus; }
    inline bool hasAttack (Classic m) noexcept { return m == Classic::allButtons || m == Classic::consoleBus; }
    inline bool hasRelease (Classic m) noexcept { return hasAttack (m) || m == Classic::diodeBridge; }
    inline bool hasAutoRelease (Classic m) noexcept { return m == Classic::diodeBridge || m == Classic::consoleBus; }

    /** Attack and release of the tube bus compressor's six positions. The last two have a second and a third
        release that only longer and louder passages fill. */
    struct TubeTime { float attackMs, releaseMs, slowMs, slowestMs; };
    inline constexpr TubeTime tubeTimes[6] { { 0.2f, 300.0f, 0.0f, 0.0f }, { 0.2f, 800.0f, 0.0f, 0.0f }, { 0.4f, 2000.0f, 0.0f, 0.0f },
                                             { 0.8f, 5000.0f, 0.0f, 0.0f }, { 0.4f, 2000.0f, 10000.0f, 0.0f }, { 0.2f, 300.0f, 10000.0f, 25000.0f } };
} // namespace classics

//==============================================================================
/** The gain of the six models. The reduction lives in up to three stores that leak at their own speeds, like the
    capacitors of a release circuit. Every attack fills all of them, the quick one most. While the sound stays loud,
    what leaks out of the quick store is filled up again, a little of it into the slow ones. So a single hit is
    forgotten quickly and a loud chorus slowly, without anything having to decide which is which. */
class ClassicCompressor
{
public:
    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        settle = 1.0f - msToCoeff (10.0f, sr);
        every = std::max (1, juce::roundToInt (sr * 0.001));
        remember = 1.0f - msToCoeff (4000.0f, sr / every);
        forget = 1.0f - msToCoeff (10000.0f, sr / every);
        reset();
    }

    void reset() noexcept
    {
        stores = {};
        total = level = lagging = steady = grDb = 0.0f;
        memory = 0.0f;
        count = 0;
        fresh = true;
    }

    /** Goes on from the reduction of another compressor, so that a change of Character doesn't let the sound jump up. */
    void startFrom (Four reductionDb) noexcept
    {
        reset();
        stores[0] = total = lagging = steady = reductionDb;
    }

    /** Call once per block. */
    void setSettings (Classic m, const ClassicSettings& s) noexcept
    {
        model = m;
        link = s.link;
        const float ratio = classics::ratio (m, s.ratio);
        float attack = classics::attackMs (m, s.attackMs), quick = classics::releaseMs (m, s.releaseMs), slow = 0.0f, slowest = 0.0f, fall = 5.0f;
        to = curveOf (m, s.threshold, ratio);
        share = { 1.0f, 0.0f, 0.0f };
        mostSlow = 1.0f;
        switch (m)
        {
            case Classic::tubeOpto: // half of it back in 60 ms, the rest in 1 to 15 s: see the memory in process()
                quick = 28.0f;
                slow = slowOpto();
                share = { 0.96f, 0.04f, 0.0f };
                mostSlow = 0.42f;
                break;
            case Classic::allButtons: // quick after a hit, slower after a dense passage
                slow = quick * 5.0f;
                share = { 0.9f, 0.1f, 0.0f };
                mostSlow = 0.5f;
                fall = 0.5f;
                break;
            case Classic::tubeBus:
            {
                const auto& t = classics::tubeTimes[(size_t) juce::jlimit (0, 5, s.tubeTime)];
                attack = t.attackMs;
                quick = t.releaseMs;
                slow = t.slowMs;
                slowest = t.slowestMs;
                if (slowest > 0.0f)
                    share = { 0.9f, 0.08f, 0.02f };
                else if (slow > 0.0f)
                    share = { 0.7f, 0.3f, 0.0f };
                break;
            }
            case Classic::diodeBridge: // Auto: 40 ms at best, 800 ms after a loud passage
                if (s.autoRelease)
                {
                    quick = 40.0f;
                    slow = 800.0f;
                    share = { 0.9f, 0.1f, 0.0f };
                }
                break;
            case Classic::consoleBus: // Auto: a small and a large capacitor in a row
                fall = 2.0f;
                if (s.autoRelease)
                {
                    quick = 60.0f;
                    slow = 4000.0f;
                    share = { 0.93f, 0.07f, 0.0f };
                }
                break;
            case Classic::talkbackSmash:
                fall = 1.0f;
                break;
        }
        attackStep = 1.0f - msToCoeff (attack, sr);
        leak = { msToCoeff (quick, sr), msToCoeff (slow, sr), msToCoeff (slowest, sr) };
        fallC = msToCoeff (fall, sr);
        lagStep = 1.0f - msToCoeff (1.2f, sr);
        steadyStep = 1.0f - msToCoeff (30.0f, sr);
        if (fresh)
            now = to;
        fresh = false;
    }

    /** The reduction in dB for left and right, 0 or more, from what the detector hears on each side. */
    void process (const Run& detector, Run& reduction, int n) noexcept
    {
        const bool opto = model == Classic::tubeOpto, late = model == Classic::allButtons;
        for (size_t i = 0; i < (size_t) n; ++i)
        {
            if (++count >= every)
            {
                count = 0;
                const float heavy = std::min (1.0f, largest (max (total, swapped (total))) / 10.0f);
                memory += (heavy > memory ? remember : forget) * (heavy - memory);
                if (memory < 1.0e-4f)
                    memory = 0.0f;
            }
            if (opto && count == 0)
                leak[1] = msToCoeff (slowOpto(), sr);

            // The level: the peaks, held for a moment so that a low note doesn't ripple.
            level = max (abs (detector[i]), fallC * level);
            const Four both = max (level, swapped (level));
            Four target = reductionAt (gainToDb (link * both + (1.0f - link) * level));

            if (late)
            {
                // The bias is off: a hit comes through before the circuit wakes up, and then it bites too far.
                lagging = target + choose (target > lagging, 1.0f - lagStep, 0.0f) * (lagging - target);
                steady += steadyStep * (lagging - steady);
                target = lagging + 0.35f * max (lagging - steady, 0.0f);
            }

            Four sum = 0.0f;
            for (size_t k = 0; k < 3; ++k)
            {
                stores[k] *= leak[k];
                sum += stores[k];
            }
            const Four next = choose (target > total, total + attackStep * (target - total), max (target, sum));
            const Four fill = max (next - sum, 0.0f);
            const Four slow = min (share[1] * fill, max (mostSlow * next - stores[1], 0.0f)), slowest = share[2] * fill;
            stores[0] += fill - slow - slowest;
            stores[1] += slow;
            stores[2] += slowest;
            total = choose (next > 1.0e-3f, next, 0.0f); // a ten-thousandth of the level: nobody hears it end
            if (largest (total) <= 0.0f)
                stores = {};
            grDb = max (grDb, total);
            reduction[i] = total;
        }
    }

    /** What has to go on while the effect rests. */
    void rest (int n) noexcept
    {
        Run nothing {}, reduction;
        inRuns (n, [&] (int, int len) { process (nothing, reduction, len); });
    }
    Four getReduction() const noexcept { return total; }
    bool hasLetGo() const noexcept { return largest (total) <= 0.0f; }

    float takeGainReduction() noexcept { return louder (std::exchange (grDb, Four (0.0f))); }

    /** Rough makeup gain: a part of what a loud peak loses. How large a part, was measured on vocals, drums, bass and mixes. */
    static float autoMakeupDb (Classic m, float threshold, float ratioKnob) noexcept
    {
        const auto c = curveOf (m, threshold, classics::ratio (m, ratioKnob));
        static constexpr float part[] { 0.6f, 0.65f, 0.75f, 0.65f, 0.5f, 0.8f };
        return -part[(size_t) m] * compressorGainDb (-6.0f, c.middle, c.ratio, c.knee);
    }

private:
    float slowOpto() const noexcept { return 500.0f * std::pow (14.0f, memory); } // half a second, or seven after long and heavy use

    struct Curve { float middle, ratio, knee; };

    static Curve curveOf (Classic m, float threshold, float ratio) noexcept
    {
        switch (m)
        {
            case Classic::tubeOpto:      return ratio < 10.0f ? Curve { threshold + 3.0f, 4.0f, 12.0f } : Curve { threshold + 2.0f, 15.0f, 8.0f };
            case Classic::allButtons:    return { threshold, ratio, 1.0f };
            // Hardly 1:1 on small peaks and 20:1 on loud ones: one long bend.
            case Classic::tubeBus:       return { threshold + 10.0f, 20.0f, 22.0f };
            // The full ratio is there 10 dB above the threshold.
            case Classic::diodeBridge:   return { threshold + 4.0f, ratio, 10.0f };
            // A lower ratio starts earlier, so that turning Ratio changes the grip more than the level.
            case Classic::consoleBus:    return { threshold - (ratio < 3.0f ? 3.0f : ratio < 6.0f ? 1.5f : 0.0f), ratio, 4.0f };
            case Classic::talkbackSmash: break;
        }
        return { threshold, 50.0f, 3.0f };
    }

    /** The curve that a knob asks for is reached in a few milliseconds, because the fixed positions are far apart. */
    Four reductionAt (Four db) noexcept
    {
        const auto glide = [this] (float& from, float target)
        {
            from += settle * (target - from);
            if (std::abs (target - from) < 1.0e-3f)
                from = target;
        };
        glide (now.middle, to.middle);
        glide (now.ratio, to.ratio);
        glide (now.knee, to.knee);
        return -compressorGainDb (db, now.middle, now.ratio, now.knee);
    }

    double sr = 44100.0;
    Classic model = Classic::tubeOpto;
    float link = 1.0f, settle = 1.0f, attackStep = 1.0f, fallC = 0.0f, lagStep = 1.0f, steadyStep = 1.0f, mostSlow = 1.0f;
    float memory = 0.0f, remember = 1.0f, forget = 1.0f; // how hard the opto cell has worked in the last seconds, 0 to 1
    int count = 0, every = 48;
    bool fresh = true;
    Curve now {}, to {};
    std::array<float, 3> leak {}, share { 1.0f, 0.0f, 0.0f };
    std::array<Four, 3> stores;
    Four total, level, lagging, steady, grDb;
};

//==============================================================================
/** What the circuit of each model adds to the sound: tubes, transistors and iron. */
class ClassicColour
{
public:
    void prepare (double sampleRate) noexcept
    {
        iron.setCutoff (sampleRate, 130.0f);
        block.setCutoff (sampleRate, 4.0f);
        for (auto* g : { &drive, &perDb, &bias, &heft })
            g->prepare (sampleRate, 10.0f);
        reset();
    }
    void reset() noexcept
    {
        curve.reset();
        iron.reset();
        block.reset();
        fresh = true;
    }

    /** `x` is the compressed sound and `reduction` what was taken off it, in dB. */
    void process (Classic m, float threshold, Run& x, const Run& reduction, int n) noexcept
    {
        struct Kind { float drive, perDb, bias, heft; };
        static constexpr Kind kinds[] { { 0.45f, 0.0f, 0.22f, 0.5f },     // tubes on one side: warm, second harmonic
                                        { 0.35f, 0.045f, 0.30f, 0.0f },   // grows with the reduction
                                        { 0.55f, 0.0f, 0.0f, 1.3f },      // tubes in pairs and large transformers
                                        { 0.45f, 0.05f, 0.0f, 1.0f },     // diodes, evenly on both sides, and transformers
                                        { 0.16f, 0.0f, 0.03f, 0.0f },     // nearly clean
                                        { 0.70f, 0.05f, 0.18f, 0.0f } };
        const auto& k = kinds[(size_t) m];
        // Threshold stands for the input level where the original had an Input knob: there, more compression is more dirt.
        const float hot = m == Classic::allButtons || m == Classic::talkbackSmash ? dbToGain (std::min (40.0f, -threshold)) : 1.0f;
        if (fresh)
        {
            drive.snap (k.drive * hot);
            perDb.snap (k.perDb);
            bias.snap (k.bias);
            heft.snap (k.heft);
        }
        fresh = false;
        // Where silence lies on the curve, and how steep the curve is there. Both move only right after a change of model.
        const bool moving = ! juce::exactlyEqual (bias.now, k.bias);
        Run stills, lifts;
        curve.leanTo (bias.now);
        Four still = shapers::Tanh::at (bias.now).y, lift = 1.0f / (1.0f - still * still);

        OnePole::Both low (iron), dc (block);
        Run scale, thick;
        for (size_t i = 0; i < (size_t) n; ++i)
        {
            const Four bottom = low.lowPass (x[i]), v = bottom * 1.5f;
            // The iron is full of lows long before anything else: x / (1 + x^2) is a soft and cheap way to say so.
            thick[i] = heft.next (k.heft) * (bottom / (1.0f + v * v) - bottom) * 0.35f;
            scale[i] = drive.next (k.drive * hot) * (1.0f + perDb.next (k.perDb) * reduction[i]);
            if (moving)
            {
                still = shapers::Tanh::at (bias.next (k.bias)).y;
                lift = 1.0f / (1.0f - still * still);
            }
            stills[i] = still;
            lifts[i] = lift;
            x[i] = x[i] * scale[i] + bias.now;
        }
        curve.process (x, n);
        for (size_t i = 0; i < (size_t) n; ++i)
            x[i] = dc.highPass ((x[i] - stills[i]) * lifts[i] / scale[i] + thick[i]);
    }

private:
    Adaa<shapers::Tanh> curve;
    OnePole iron, block;
    Glide drive, perDb, bias, heft;
    bool fresh = true;
};

} // namespace afax::dsp
