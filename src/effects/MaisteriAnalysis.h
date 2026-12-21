#pragma once

// Maisteri's listening tools: 1/3-octave band analysis, genre target curves and the
// audio-to-message-thread sample rings they read from. Message-thread code only, except
// SampleRing::push, which the audio thread calls.

#include "Effect.h"
#include <atomic>
#include <vector>

namespace afax::maisteri
{

/** Single-writer ring: the audio thread pushes, the message thread copies the latest
    samples. A copy may race with a push and see a few new samples mixed in; for analysis
    that is harmless. */
class SampleRing
{
public:
    void allocate (int size) { data.assign ((size_t) size, 0.0f); write.store (0); }
    void release() { data.clear(); data.shrink_to_fit(); }
    bool isAllocated() const noexcept { return ! data.empty(); }

    void push (float x) noexcept
    {
        const int w = write.load (std::memory_order_relaxed);
        data[(size_t) w] = x;
        write.store ((w + 1) % (int) data.size(), std::memory_order_release);
    }

    /** Copies the newest `num` samples, oldest first. */
    void copyLatest (float* dest, int num) const noexcept
    {
        const int size = (int) data.size();
        const int w = write.load (std::memory_order_acquire);
        for (int i = 0; i < num; ++i)
            dest[i] = data[(size_t) ((w - num + i + 2 * size) % size)];
    }

private:
    std::vector<float> data;
    std::atomic<int> write { 0 };
};

/** Power in each 1/3-octave band from one windowed FFT frame. */
class BandAnalyser
{
public:
    static constexpr int order = 14, size = 1 << order; // 16384: ~3 Hz bins at 48 kHz
    using Bands = std::array<float, TonalBalance::numBands>;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        fft = std::make_unique<juce::dsp::FFT> (order);
        window.assign ((size_t) size, 0.0f);
        juce::dsp::WindowingFunction<float>::fillWindowingTables (window.data(), (size_t) size,
                                                                   juce::dsp::WindowingFunction<float>::hann, false);
        work.assign ((size_t) size * 2, 0.0f);
    }
    void release() { fft.reset(); window = {}; work = {}; }
    bool isPrepared() const noexcept { return fft != nullptr; }

    /** Band powers (linear, mean square per band) of the `size` samples in `x`.
        Returns the frame's mean square too, so callers can skip silent frames. */
    float analyse (const float* x, Bands& power)
    {
        double total = 0.0;
        for (int i = 0; i < size; ++i)
        {
            work[(size_t) i] = x[i] * window[(size_t) i];
            total += (double) x[i] * x[i];
        }
        std::fill (work.begin() + size, work.end(), 0.0f);
        fft->performFrequencyOnlyForwardTransform (work.data(), true);

        const float binHz = (float) sr / (float) size;
        for (int b = 0; b < TonalBalance::numBands; ++b)
        {
            const float fc = TonalBalance::bandFrequency (b);
            const float lo = fc * 0.8909f, hi = std::min (fc * 1.1225f, (float) sr * 0.49f); // ±1/6 octave
            const int b0 = juce::jlimit (1, size / 2 - 1, (int) std::ceil (lo / binHz));
            const int b1 = juce::jlimit (b0, size / 2 - 1, (int) std::floor (hi / binHz));
            double sum = 0.0;
            for (int k = b0; k <= b1; ++k)
                sum += (double) work[(size_t) k] * work[(size_t) k];
            power[(size_t) b] = (float) sum;
        }
        return (float) (total / size);
    }

    /** Band powers -> dB relative to the mean of the 100 Hz - 10 kHz bands. */
    static void toRelativeDb (const Bands& power, std::array<float, TonalBalance::numBands>& db)
    {
        double sum = 0.0;
        int n = 0;
        for (int b = 0; b < TonalBalance::numBands; ++b)
        {
            db[(size_t) b] = 10.0f * std::log10 (std::max (power[(size_t) b], 1.0e-20f));
            const float f = TonalBalance::bandFrequency (b);
            if (f >= 99.0f && f <= 10100.0f)
            {
                sum += db[(size_t) b];
                ++n;
            }
        }
        const float mean = n > 0 ? (float) (sum / n) : 0.0f;
        for (auto& v : db)
            v = juce::jlimit (-40.0f, 20.0f, v - mean);
    }

private:
    double sr = 48000.0;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, work;
};

//==============================================================================
/** Genres the Assistant and the tonal-balance view know. Items are only appended. */
inline const juce::StringArray& genreNames()
{
    static const juce::StringArray g { "Pop", "Hip-Hop", "EDM", "Rock", "Acoustic", "Orchestral", "Podcast" };
    return g;
}

/** A broad, deliberately wide target for each genre: the long-term 1/3-octave balance of
    a finished master, relative to its 100 Hz - 10 kHz average. These are ÄfÄX's own
    starting points built from the general shape of finished masters in each style (more
    low end for hip-hop and EDM, a softer top for orchestral, no deep bass for speech),
    not anyone else's curves. */
inline void genreTarget (int genre, std::array<float, TonalBalance::numBands>& centre,
                         std::array<float, TonalBalance::numBands>& tolerance)
{
    // Anchor values at 31.5, 63, 125, 250, 500, 1k, 2k, 4k, 8k, 16k Hz (bands 0, 3, 6, ... 27).
    static const float anchors[7][10] = {
        { -2.0f, 2.5f, 2.0f, 1.0f, 0.0f, -1.0f, -2.5f, -4.0f, -6.0f, -11.0f },   // Pop
        { 2.0f, 5.0f, 3.0f, 0.5f, -1.0f, -2.0f, -3.5f, -5.0f, -7.0f, -12.0f },   // Hip-Hop
        { 1.0f, 5.0f, 3.0f, 0.5f, -1.0f, -2.0f, -3.0f, -4.0f, -5.5f, -10.0f },   // EDM
        { -4.0f, 1.0f, 2.0f, 1.5f, 0.5f, -0.5f, -2.0f, -3.5f, -6.0f, -12.0f },   // Rock
        { -6.0f, -1.0f, 1.5f, 1.5f, 0.5f, -0.5f, -2.0f, -4.0f, -6.5f, -12.0f },  // Acoustic
        { -5.0f, -0.5f, 1.5f, 2.0f, 1.0f, 0.0f, -2.0f, -4.5f, -7.5f, -14.0f },   // Orchestral
        { -18.0f, -10.0f, -2.0f, 2.0f, 2.0f, 1.0f, 0.0f, -2.0f, -6.0f, -16.0f }, // Podcast
    };
    const auto& a = anchors[juce::jlimit (0, 6, genre)];
    for (int b = 0; b < TonalBalance::numBands; ++b)
    {
        const float pos = (float) b / 3.0f; // anchor index, fractional
        const int i0 = juce::jlimit (0, 8, (int) pos);
        const float t = juce::jlimit (0.0f, 1.0f, pos - (float) i0);
        float v = a[i0] + t * (a[i0 + 1] - a[i0]);
        if (pos > 9.0f) // above 16 kHz: keep falling
            v = a[9] - 3.0f * (pos - 9.0f);
        centre[(size_t) b] = v;
        const float f = TonalBalance::bandFrequency (b);
        tolerance[(size_t) b] = (f < 60.0f || f > 9000.0f) ? 4.0f : (f < 120.0f || f > 5000.0f ? 3.0f : 2.5f);
    }
    // Re-centre on the same 100 Hz - 10 kHz average the measurements use.
    double sum = 0.0;
    int n = 0;
    for (int b = 0; b < TonalBalance::numBands; ++b)
        if (TonalBalance::bandFrequency (b) >= 99.0f && TonalBalance::bandFrequency (b) <= 10100.0f)
        {
            sum += centre[(size_t) b];
            ++n;
        }
    for (auto& v : centre)
        v -= (float) (sum / n);
}

} // namespace afax::maisteri
