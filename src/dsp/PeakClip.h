#pragma once

#include "DspCore.h"
#include <utility>

namespace afax::dsp
{

/** Shaves the tops off short peaks, so that the limiter behind it has less to turn down.

    It takes off at most so many dB, counted from the recent peaks, and only from what sticks out
    for a moment: a clipped hit isn't heard, clipped bass is. So the threshold never goes below
    the ceiling, the level of the lows, or a level that the sound holds.

    Clipping runs at twice the sample rate, and only on the part that is taken off. A sound that
    isn't clipped passes bit for bit, `latency` samples later. */
class PeakClip
{
    static constexpr int reach = 8, size = 64;   // filter taps to each side, and samples kept
    static constexpr int idle = 2 * reach + 1;   // after this long without clipping, nothing is left to take off
public:
    static constexpr int latency = 2 * reach;

    PeakClip()
    {
        // Half-band interpolator: the value halfway between two samples (Kaiser window).
        double sum = 0.0;
        for (int k = 0; k < 2 * reach; ++k)
        {
            const double x = k - reach + 0.5, u = x / reach, px = juce::MathConstants<double>::pi * x;
            const double tap = std::sin (px) / px * bessel (5.0 * std::sqrt (1.0 - u * u));
            between[(size_t) k] = (float) tap;
            sum += tap;
        }
        for (auto& tap : between)
            tap = (float) (tap / sum);
    }

    void prepare (double sampleRate) noexcept
    {
        const auto per = [sampleRate] (float ms) { return msToCoeff (ms, sampleRate); };
        forget = per (1500.0f);
        drop = per (10.0f);
        holdFor = (int) (0.025 * sampleRate); // half a wave of 20 Hz: a steady tone holds steady
        rise = per (40.0f);
        fall = per (5.0f);
        lowsFall = per (200.0f);
        lowPass.setup (false, sampleRate, 150.0f, 2);
        reset();
    }

    void reset() noexcept
    {
        in = taken = takenBetween = {};
        lowPass.reset();
        recent = held = steady = lows = 0.0f;
        holdLeft = 0;
        at = 0;
        sinceClip = idle;
        now = deepest = 1.0f;
    }

    /** `most`: how far a peak may be shaved, as a gain (1 = not at all). It glides over the block. */
    void process (juce::AudioBuffer<float>& b, int numSamples, float ceiling, float most) noexcept
    {
        const LeftRight sound (b, b.getNumChannels());
        CutFilter::Both lowsOf (lowPass);
        const float step = (most - now) / (float) numSamples;
        for (int i = 0; i < numSamples; ++i)
        {
            now += step;
            const Four x = sound[i];
            const float peak = louder (x), low = louder (lowsOf.process (x));
            keep (in, x);
            recent = std::max (peak, forget * recent);
            if (peak >= 0.95f * held) // the samples don't hit the top of every wave
                holdLeft = holdFor;
            held = holdLeft-- > 0 ? std::max (peak, held) : std::max (peak, drop * held);
            holdLeft = std::max (0, holdLeft);
            steady = held + (held > steady ? rise : fall) * (steady - held);
            lows = std::max (low, lowsFall * lows);

            // The knee is as wide as the peaks are high over the threshold, 1.6 dB at most.
            const float threshold = std::max ({ ceiling, recent / now, lows, 1.03f * steady, 1.0e-6f });
            const bool clipping = recent > threshold && now > 1.0f;
            if (clipping && sinceClip == idle)
                taken = takenBetween = {}; // they were left as they were
            sinceClip = clipping ? 0 : std::min (idle, sinceClip + 1);

            Four y = in[back (latency)];
            if (sinceClip < idle)
            {
                // Taken off at the sample `reach` ago and halfway to the next one.
                Four onIt, after;
                if (clipping)
                {
                    const float knee = std::max (0.8f, 2.0f - recent / threshold);
                    const Four middle = in[back (reach)];
                    onIt = over (middle, threshold, knee);
                    after = over (halfway (&in[back (2 * reach - 1)]), threshold, knee);
                    deepest = std::max (deepest, louder (choose (abs (onIt) > 0.0f, middle / (middle - onIt), 1.0f)));
                }
                keep (taken, onIt);
                keep (takenBetween, after);
                y -= 0.5f * halfway (&takenBetween[back (2 * reach)], taken[back (reach)]);
            }
            sound.set (i, y);
            at = (at + 1) & (size - 1);
        }
        now = most;
    }

    /** `n` samples of silence that the effect rested through. */
    void rest (int n) noexcept { recent *= std::pow (forget, (float) n); }

    /** The most dB taken off a peak since the last call. */
    float takeReduction() noexcept { return gainToDb (std::exchange (deepest, 1.0f)); }

private:
    static double bessel (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 20; ++k)
            sum += term *= (0.5 * x / k) * (0.5 * x / k);
        return sum;
    }

    /** The last `size` samples of both sides, twice in a row, so that whatever is read lies in one piece. */
    using Past = std::array<Four, 2 * size>;
    void keep (Past& past, Four x) noexcept { past[(size_t) at] = past[(size_t) (at + size)] = x; }
    /** Where the sample before the last `samples` is. */
    size_t back (int samples) const noexcept { return (size_t) (at + size - samples); }

    /** `sum` and the value halfway between the middle two of 2 * reach samples. */
    Four halfway (const Four* first, Four sum = 0.0f) const noexcept
    {
        for (size_t k = 0; k < 2 * reach; ++k)
            sum += between[k] * first[k];
        return sum;
    }

    /** What a clipper with a rounded knee takes off `x`. */
    static Four over (Four x, float threshold, float knee) noexcept
    {
        const Four u = abs (x) / threshold;
        const Four rounded = (u - knee) * (u - knee) / (4.0f * (1.0f - knee));
        const Four off = choose (u < 2.0f - knee, rounded, u - 1.0f);
        return copySign (choose (u > knee, off * threshold, 0.0f), x);
    }

    Past in, taken, takenBetween;
    std::array<float, 2 * reach> between {};
    CutFilter lowPass;
    float forget = 0.0f, drop = 0.0f, rise = 0.0f, fall = 0.0f, lowsFall = 0.0f;
    float recent = 0.0f, held = 0.0f, steady = 0.0f, lows = 0.0f, now = 1.0f, deepest = 1.0f;
    int holdFor = 0, holdLeft = 0, at = 0, sinceClip = idle;
};

} // namespace afax::dsp
