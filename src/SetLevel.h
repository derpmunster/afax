#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>

namespace afax
{

/** Listens to a track and works out the trim that brings it to the level the presets are
    made for, without lifting its peaks above -3 dBFS (hats and claps get there first). The audio thread measures 100 ms windows and skips silence; the message thread
    turns them into one number. Pauses and quiet tails don't count, so a sparse vocal and a
    constant pad end up equally loud while they play. */
class SetLevel
{
public:
    static constexpr float referenceDb = -18.0f; // dBFS RMS
    static constexpr float highestPeakDb = -3.0f;
    static constexpr float maxTrimDb = 24.0f;

    void prepare (double sampleRate) noexcept { windowSamples = std::max (1, (int) (sampleRate * 0.1)); }

    /** Message thread. */
    void start() noexcept
    {
        running.store (false);
        filled.store (0);
        idleTicks = 0;
        lastFilled = 0;
        restart.store (true);
        running.store (true);
    }
    void cancel() noexcept { running.store (false); }
    bool isRunning() const noexcept { return running.load(); }
    float getProgress() const noexcept { return (float) filled.load() / (float) numWindows; }

    /** Audio thread: `ch` channels of the signal the effect will get, before any gain. */
    void add (const float* const* data, int numChannels, int numSamples) noexcept
    {
        if (! running.load (std::memory_order_acquire) || numChannels <= 0)
            return;
        if (restart.exchange (false))
        {
            sum = 0.0;
            count = 0;
            loudest = 0.0f;
        }
        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                sum += (double) data[ch][i] * data[ch][i];
                loudest = std::max (loudest, std::abs (data[ch][i]));
            }
            if (++count < windowSamples)
                continue;
            const float power = (float) (sum / ((double) count * numChannels));
            sum = 0.0;
            count = 0;
            const int k = filled.load (std::memory_order_relaxed);
            if (power > 1.0e-5f && k < numWindows) // above -50 dBFS
            {
                windows[(size_t) k].store (power, std::memory_order_relaxed);
                peak.store (loudest, std::memory_order_relaxed);
                filled.store (k + 1, std::memory_order_release);
            }
        }
    }

    /** Message thread, about 20 times a second. True once, when the answer is ready. */
    bool finished (float& trimDb) noexcept
    {
        if (! running.load())
            return false;
        const int k = filled.load (std::memory_order_acquire);
        idleTicks = k == lastFilled ? idleTicks + 1 : 0;
        lastFilled = k;
        // Four seconds of sound, or what there was when playback stopped (half a second at least).
        if (k < numWindows && ! (k >= 5 && idleTicks > 30))
            return false;
        running.store (false);
        const float peakDb = 20.0f * std::log10 (std::max (1.0e-6f, peak.load()));
        trimDb = juce::jlimit (-maxTrimDb, maxTrimDb, std::min (referenceDb - gatedDb (k), highestPeakDb - peakDb));
        return true;
    }

private:
    float gatedDb (int k) const noexcept
    {
        double mean = 0.0;
        for (int i = 0; i < k; ++i)
            mean += windows[(size_t) i].load();
        mean /= k;
        double loud = 0.0;
        int n = 0;
        for (int i = 0; i < k; ++i)
            if (windows[(size_t) i].load() > mean * 0.1) // within 10 dB of the average
            {
                loud += windows[(size_t) i].load();
                ++n;
            }
        return (float) (10.0 * std::log10 (loud / std::max (1, n) + 1.0e-12));
    }

    static constexpr int numWindows = 40;
    std::array<std::atomic<float>, (size_t) numWindows> windows {};
    std::atomic<int> filled { 0 };
    std::atomic<float> peak { 0.0f };
    std::atomic<bool> running { false }, restart { false };
    int windowSamples = 4800;
    // Audio thread.
    double sum = 0.0;
    int count = 0;
    float loudest = 0.0f;
    // Message thread.
    int idleTicks = 0, lastFilled = 0;
};

} // namespace afax
