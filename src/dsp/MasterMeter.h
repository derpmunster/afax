#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** The figures a finished master is judged by: its loudness now and over the whole song, its range
    (EBU Tech 3342), its highest true peak, and how alike left and right are.

    A new playback after two seconds of silence starts the figures afresh. get() and restart() work
    from any thread, the rest belongs to the audio thread. */
class MasterMeter
{
public:
    struct Figures
    {
        float momentary = -70.0f, shortTerm = -70.0f, integrated = -70.0f, range = 0.0f, truePeak = -100.0f, correlation = 0.0f;
        bool haveRange = false;

        /** How far the highest peak stands above the loudness; 0 until there is something to measure. */
        float peakToLoudness() const noexcept { return integrated > -69.0f && truePeak > -99.0f ? truePeak - integrated : 0.0f; }
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        loudness.prepare (sr);
        reset();
    }

    void reset() noexcept
    {
        startAfresh();
        for (auto& t : peaks)
            t.reset();
        products = 0.0f;
        silent = 0;
        restartWanted = false;
    }

    /** Measures `b`. `inputPeak` is the highest sample that went into the effect: silence is judged by
        it, because dither keeps the output from ever being silent. */
    void process (const juce::AudioBuffer<float>& b, int numSamples, float inputPeak) noexcept
    {
        begin (numSamples, inputPeak);
        loudness.process (b, numSamples);

        const float* const l = b.getReadPointer (0);
        const float* const r = b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0);
        inRuns (numSamples, [&] (int start, int n)
        {
            float found[longestRun];
            float highestNow = highest; // only what is higher still matters
            for (int side = 0; side < 2; ++side)
            {
                peaks[(size_t) side].process ((side == 0 ? l : r) + start, n, highest, found);
                highestNow = std::max (highestNow, *std::max_element (found, found + n));
            }
            highest = highestNow;
        });
        if (highest > 1.0e-6f)
            truePeak.store (gainToDb (highest));

        const float slow = msToCoeff (averaged, sr);
        for (int i = 0; i < numSamples; ++i)
        {
            const Four x = Four (l[i], l[i], r[i]) * Four (r[i], l[i], r[i]);
            products = x + slow * (products - x);
        }
        finish (numSamples);
    }

    /** `n` samples of silence that the effect rested through. */
    void rest (int n) noexcept
    {
        begin (n, 0.0f);
        loudness.rest (n);
        products = std::pow (msToCoeff (averaged, sr), (float) n) * products;
        finish (n);
    }

    /** Starts measuring afresh with the next block. */
    void restart() noexcept { restartWanted = true; }

    Figures get() const noexcept
    {
        return { momentary.load(), shortTerm.load(), integrated.load(), range.load(), truePeak.load(), correlation.load(), haveRange.load() };
    }

private:
    static constexpr int bins = LoudnessMeter::histBins;
    static constexpr float averaged = 300.0f; // ms

    /** A block comes in: does it begin a new playback? */
    void begin (int numSamples, float inputPeak) noexcept
    {
        const auto twoSeconds = (int) (sr * 2.0);
        const bool started = inputPeak >= 1.0e-5f && silent > twoSeconds;
        silent = inputPeak < 1.0e-5f ? std::min (silent, twoSeconds) + numSamples : 0;
        if (restartWanted.exchange (false) || started)
            startAfresh();
    }

    /** It has been measured: tells the figures. */
    void finish (int numSamples) noexcept
    {
        momentary.store (loudness.momentary);
        shortTerm.store (loudness.shortTerm);
        integrated.store (loudness.integrated);
        float each[4];
        products.store (each);
        const float both = std::sqrt (each[1] * each[2]);
        correlation.store (both > 1.0e-9f ? juce::jlimit (-1.0f, 1.0f, each[0] / both) : 0.0f);

        // Range: the short-term loudness every 100 ms, once there are three seconds of it.
        sinceStep += numSamples;
        const int step = (int) (sr * 0.1);
        while (sinceStep >= step)
        {
            sinceStep -= step;
            if (++steps < 30 || loudness.shortTerm <= -70.0f)
                continue;
            ++histogram[(size_t) juce::jlimit (0, bins - 1, (int) ((loudness.shortTerm + 70.0f) * 10.0f))];
            if (++counted % 10 == 0)
                updateRange();
        }
    }

    void startAfresh() noexcept
    {
        loudness.reset();
        histogram.fill (0);
        counted = steps = sinceStep = 0;
        momentary = shortTerm = integrated = -70.0f;
        truePeak = -100.0f;
        highest = 0.0f;
        range = correlation = 0.0f;
        haveRange = false;
    }

    /** From the 10th to the 95th percentile of what is no more than 20 LU under the average. */
    void updateRange() noexcept
    {
        const auto& power = LoudnessMeter::binPowers();
        double sum = 0.0;
        long count = 0;
        for (int i = 0; i < bins; ++i)
        {
            sum += histogram[(size_t) i] * power[(size_t) i];
            count += histogram[(size_t) i];
        }
        if (count < 10)
            return;
        const double gate = -0.691 + 10.0 * std::log10 (sum / (double) count) - 20.0;
        const int start = juce::jlimit (0, bins - 1, (int) ((gate + 70.0) * 10.0));
        long gated = 0;
        for (int i = start; i < bins; ++i)
            gated += histogram[(size_t) i];
        if (gated < 10)
            return;
        auto percentile = [&] (double q)
        {
            long seen = 0;
            const long want = (long) std::ceil (q * (double) gated);
            for (int i = start; i < bins; ++i)
            {
                seen += histogram[(size_t) i];
                if (seen >= want)
                    return ((float) i + 0.5f) / 10.0f - 70.0f;
            }
            return 10.0f;
        };
        range.store (std::max (0.0f, percentile (0.95) - percentile (0.10)));
        haveRange.store (true);
    }

    double sr = 44100.0;
    LoudnessMeter loudness;
    std::array<TruePeakDetector, 2> peaks;
    Four products; // left times right, left squared, right squared, on average
    float highest = 0.0f; // true peak since the start
    std::array<int, (size_t) bins> histogram {};
    int counted = 0, steps = 0, sinceStep = 0, silent = 0;

    std::atomic<float> momentary { -70.0f }, shortTerm { -70.0f }, integrated { -70.0f }, range { 0.0f }, truePeak { -100.0f }, correlation { 0.0f };
    std::atomic<bool> haveRange { false }, restartWanted { false };
};

} // namespace afax::dsp
