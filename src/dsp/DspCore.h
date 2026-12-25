#pragma once

// Header-only DSP building blocks shared by the ÄfÄX effects.
// Everything here is allocation-free after prepare()/setSize() and safe to use on the audio thread.

#include "Four.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <utility>
#include <vector>

namespace afax::dsp
{

constexpr float pi = juce::MathConstants<float>::pi;
constexpr float twoPi = juce::MathConstants<float>::twoPi;

inline float dbToGain (float db) noexcept { return std::exp (db * 0.11512925464970229f); }
inline float gainToDb (float g) noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline Four dbToGain (Four db) noexcept { return expOf (db * 0.11512925464970229f); }
inline Four gainToDb (Four g) noexcept
{
   #if AFAX_LIBRARY_CURVES
    return oneByOne (g, [] (float x) { return gainToDb (x); });
   #else
    return 8.68588964f * logOf (max (g, 1.0e-9f));
   #endif
}

/** The highest frequency a crossover may be set to. At or above half the sample rate its filter blows up,
    which a project at 22.05 kHz can ask for. */
inline float belowNyquist (float hz, double sampleRate) noexcept { return std::min (hz, 0.499f * (float) sampleRate); }

/** Time constant -> one-pole coefficient (reaches ~63 % in `ms`). */
inline float msToCoeff (float ms, double sampleRate) noexcept
{
    return ms <= 0.0f ? 0.0f : std::exp (-1.0f / (0.001f * ms * (float) sampleRate));
}

/** The left and the right channel of a block, a sample of both at a time. A mono sound plays on both sides, and the
    left one is kept. */
class LeftRight
{
public:
    LeftRight (float* const* channels, int numChannels) noexcept : left (channels[0]), right (channels[numChannels > 1 ? 1 : 0]) {}
    LeftRight (juce::AudioBuffer<float>& b, int numChannels) noexcept : LeftRight (b.getArrayOfWritePointers(), numChannels) {}
    Four operator[] (int i) const noexcept { return { left[i], right[i] }; }
    void set (int i, Four x) const noexcept { x.store (left[i], right[i]); }

    /** A run of `n` samples from `start` on, and putting it back. */
    void get (int start, int n, Run& x) const noexcept
    {
        for (int i = 0; i < n; ++i)
            x[(size_t) i] = (*this)[start + i];
    }
    void set (int start, int n, const Run& x) const noexcept
    {
        for (int i = 0; i < n; ++i)
            set (start + i, x[(size_t) i]);
    }

private:
    float* const left;
    float* const right;
};

/** Where a countdown that starts again at `every` when it gets to 0 is `n` samples later. */
inline int countedDown (int left, int n, int every) noexcept { return juce::negativeAwareModulo (left - n - 1, every) + 1; }

/** Fast deterministic noise (xorshift32), output in [-1, 1). */
struct Noise
{
    std::uint32_t state = 0x9e3779b9u;
    float next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float) (std::int32_t) state * (1.0f / 2147483648.0f);
    }
};

/** Remembers how a switch or a list was set. Whatever stands still while it isn't used keeps the end of the last sound
    it heard, so it has to be cleared before it starts again: that sound would come out as a click (DECISIONS.md D102). */
class Switch
{
public:
    bool changes (int to) noexcept { return std::exchange (last, to) != to; }
    bool starts (bool on) noexcept { return changes (on ? 1 : 0) && on; }

private:
    int last = -1;
};

//==============================================================================
/** Andrew Simper's linear trapezoidal state-variable filter. Stable under fast
    modulation, so it is used for EQ bands, sidechain filters and phaser stages. */
class Svf
{
public:
    enum class Type { lowPass, highPass, bandPass, notch, bell, lowShelf, highShelf, allPass };

    void setup (Type type, double sampleRate, float freq, float q, float gainDb = 0.0f) noexcept
    {
        freq = juce::jlimit (5.0f, (float) (sampleRate * 0.49), freq);
        q = std::max (q, 0.025f);
        float g = std::tan (pi * freq / (float) sampleRate);
        float k = 1.0f / q;
        const float A = std::pow (10.0f, gainDb / 40.0f);

        switch (type)
        {
            case Type::lowPass:   m0 = 0; m1 = 0; m2 = 1; break;
            case Type::highPass:  m0 = 1; m1 = -k; m2 = -1; break;
            case Type::bandPass:  m0 = 0; m1 = k; m2 = 0; break; // unity peak gain
            case Type::notch:     m0 = 1; m1 = -k; m2 = 0; break;
            case Type::allPass:   m0 = 1; m1 = -2 * k; m2 = 0; break;
            case Type::bell:      k = 1.0f / (q * A); m0 = 1; m1 = k * (A * A - 1); m2 = 0; break;
            case Type::lowShelf:  g /= std::sqrt (A); m0 = 1; m1 = k * (A - 1); m2 = A * A - 1; break;
            case Type::highShelf: g *= std::sqrt (A); m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A; break;
        }

        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    float process (float v0, int ch) noexcept
    {
        auto& s = state[(size_t) ch];
        const float v3 = v0 - s[1];
        const float v1 = a1 * s[0] + a2 * v3;
        const float v2 = s[1] + a2 * s[0] + a3 * v3;
        s[0] = 2 * v1 - s[0];
        s[1] = 2 * v2 - s[1];
        return m0 * v0 + m1 * v1 + m2 * v2;
    }

    /** Magnitude response at `freq` (for curve displays). */
    float magnitude (double sampleRate, float freq) const noexcept
    {
        // Evaluate H(z) on the unit circle from the equivalent biquad.
        const double w = 2.0 * juce::MathConstants<double>::pi * freq / sampleRate;
        const std::complex<double> z1 = std::polar (1.0, -w);
        // Recover the prewarped analog prototype: H(s) = m0 + (m1·s + m2) / (s² + k·s + 1).
        const double g = a2 / a1;
        const double k = (1.0 / a1 - 1.0 - g * g) / g;
        const std::complex<double> s = (1.0 - z1) / (g * (1.0 + z1)); // bilinear, normalised to wc
        const std::complex<double> den = s * s + k * s + 1.0;
        const std::complex<double> h = (double) m0 + ((double) m1 * s + (double) m2) / den;
        return (float) std::abs (h);
    }

    void reset() noexcept { state = {}; }
    void reset (int ch) noexcept { state[(size_t) ch] = {}; }

    /** The filter for four sounds at once. Whoever uses it keeps the two states. */
    class Wide
    {
    public:
        explicit Wide (const Svf& f) noexcept : a1 (f.a1), a2 (f.a2), a3 (f.a3), m0 (f.m0), m1 (f.m1), m2 (f.m2) {}
        Four process (Four v0, Four& s0, Four& s1) const noexcept
        {
            const Four v3 = v0 - s1;
            const Four v1 = a1 * s0 + a2 * v3;
            const Four v2 = s1 + a2 * s0 + a3 * v3;
            s0 = 2.0f * v1 - s0;
            s1 = 2.0f * v2 - s1;
            return m0 * v0 + m1 * v1 + m2 * v2;
        }

    private:
        const Four a1, a2, a3, m0, m1, m2;
    };

    /** The filter for a run of samples with both channels at once. It takes the state along and puts it back
        when it goes, so make it before the loop and let it go after it. */
    class Both
    {
    public:
        explicit Both (Svf& f) noexcept : svf (f), filter (f), s0 (f.state[0][0], f.state[1][0]), s1 (f.state[0][1], f.state[1][1]) {}
        ~Both() noexcept
        {
            s0.store (svf.state[0][0], svf.state[1][0]);
            s1.store (svf.state[0][1], svf.state[1][1]);
        }
        Four process (Four x) noexcept { return filter.process (x, s0, s1); }

    private:
        Svf& svf;
        const Wide filter;
        Four s0, s1;
        JUCE_DECLARE_NON_COPYABLE (Both)
    };

private:
    float a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;
    std::array<std::array<float, 2>, 2> state {};
};

/** Turns the highs down by a gain that may change with every sample. Two shelves in a row make it
    steep: from `freq` up the cut is nearly complete, an octave below it is hardly there. Unlike
    taking a high-pass out of the sound, it cuts as much as it is told to, because nothing with
    another phase is added back. While the gain is 1 the sound passes through untouched. */
class HighShelfCut
{
public:
    void setup (double sampleRate, float freq) noexcept
    {
        const float to = std::tan (pi * juce::jlimit (20.0f, (float) (sampleRate * 0.45), freq * 0.8f) / (float) sampleRate);
        if (! juce::exactlyEqual (to, corner))
        {
            corner = to;
            setGain (gain);
        }
    }

    void setGain (float highs) noexcept
    {
        gain = highs;
        const float a = std::sqrt (std::sqrt (std::max (1.0e-4f, highs))); // half the cut in each shelf
        const float g = corner * std::sqrt (a);
        for (auto& s : shelves)
        {
            s.a1 = 1.0f / (1.0f + g * (g + s.k));
            s.a2 = g * s.a1;
            s.a3 = g * s.a2;
            s.m0 = a * a;
            s.m1 = s.k * (1.0f - a) * a;
            s.m2 = 1.0f - a * a;
        }
    }

    float process (float x, int ch) noexcept
    {
        for (auto& s : shelves)
        {
            auto& z = s.state[(size_t) ch];
            const float v3 = x - z[1];
            const float v1 = s.a1 * z[0] + s.a2 * v3;
            const float v2 = z[1] + s.a2 * z[0] + s.a3 * v3;
            z[0] = 2.0f * v1 - z[0];
            z[1] = 2.0f * v2 - z[1];
            x = s.m0 * x + s.m1 * v1 + s.m2 * v2;
        }
        return x;
    }

    void reset() noexcept
    {
        for (auto& s : shelves)
            s.state = {};
        setGain (1.0f);
    }

private:
    struct Shelf
    {
        float k; // damping; together the two are a fourth-order Butterworth
        float a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;
        std::array<std::array<float, 2>, 2> state {};
    };
    std::array<Shelf, 2> shelves { Shelf { 1.8478f }, Shelf { 0.7654f } };
    float corner = 0.5f, gain = 1.0f;
};

/** Butterworth high/low cut from cascaded SVF sections (12..48 dB/oct). */
class CutFilter
{
public:
    void setup (bool highPass, double sampleRate, float freq, int order) noexcept
    {
        const int before = std::exchange (sections, juce::jlimit (1, 4, order / 2));
        for (int i = 0; i < sections; ++i)
        {
            const float q = 1.0f / (2.0f * std::cos (pi * (2.0f * (float) i + 1.0f) / (4.0f * (float) sections)));
            svf[(size_t) i].setup (highPass ? Svf::Type::highPass : Svf::Type::lowPass, sampleRate, freq, q);
            if (i >= before)
                svf[(size_t) i].reset(); // it stood still in the middle of a sound
        }
    }

    float process (float x, int ch) noexcept
    {
        for (int i = 0; i < sections; ++i)
            x = svf[(size_t) i].process (x, ch);
        return x;
    }

    float magnitude (double sr, float f) const noexcept
    {
        float m = 1.0f;
        for (int i = 0; i < sections; ++i)
            m *= svf[(size_t) i].magnitude (sr, f);
        return m;
    }

    void reset() noexcept
    {
        for (auto& s : svf)
            s.reset();
    }
    void reset (int ch) noexcept
    {
        for (auto& s : svf)
            s.reset (ch);
    }

    /** One of its order / 2 filters. */
    Svf& section (int i) noexcept { return svf[(size_t) i]; }

    /** Both channels at once: see Svf::Both. */
    class Both
    {
    public:
        explicit Both (CutFilter& f) noexcept : svf { Svf::Both (f.svf[0]), Svf::Both (f.svf[1]), Svf::Both (f.svf[2]), Svf::Both (f.svf[3]) }, sections (f.sections) {}
        Four process (Four x) noexcept
        {
            for (int i = 0; i < sections; ++i)
                x = svf[i].process (x);
            return x;
        }

    private:
        Svf::Both svf[4];
        const int sections;
    };

private:
    std::array<Svf, 4> svf;
    int sections = 1;
};

/** Topology-preserving one-pole low-pass / high-pass. */
class OnePole
{
public:
    static float coefficient (double sampleRate, float freq) noexcept
    {
        const float g = std::tan (pi * juce::jlimit (1.0f, (float) (sampleRate * 0.49), freq) / (float) sampleRate);
        return g / (1.0f + g);
    }
    void setCutoff (double sampleRate, float freq) noexcept { G = coefficient (sampleRate, freq); }

    /** The low-pass for four sounds at once, each with a state of its own. */
    static Four lowPass (Four x, Four& s, Four G) noexcept
    {
        const Four v = (x - s) * G, y = v + s;
        s = y + v;
        return y;
    }

    float lowPass (float x, int ch) noexcept
    {
        auto& s = z[(size_t) ch];
        const float v = (x - s) * G;
        const float y = v + s;
        s = y + v;
        return y;
    }
    float highPass (float x, int ch) noexcept { return x - lowPass (x, ch); }
    void reset() noexcept { z = {}; }

    /** Both channels at once: see Svf::Both. */
    class Both
    {
    public:
        explicit Both (OnePole& f) noexcept : pole (f), G (f.G), s (f.z[0], f.z[1]) {}
        ~Both() noexcept { s.store (pole.z[0], pole.z[1]); }
        Four lowPass (Four x) noexcept { return OnePole::lowPass (x, s, G); }
        Four highPass (Four x) noexcept { return x - lowPass (x); }

    private:
        OnePole& pole;
        const Four G;
        Four s;
        JUCE_DECLARE_NON_COPYABLE (Both)
    };

private:
    float G = 0.5f;
    std::array<float, 2> z {};
};

/** A Linkwitz-Riley crossover (24 dB an octave) for up to four channels at once. The low and the high part add up to
    the sound with only its phases turned, and allPass() turns the phases of a part that goes round it the same way.
    It is the filter of juce::dsp::LinkwitzRileyFilter, sample for sample. */
class Crossover
{
public:
    Crossover() noexcept { setCutoff (48000.0, 1000.0f); }

    void setCutoff (double sampleRate, float hz) noexcept
    {
        const float to = (float) std::tan (juce::MathConstants<double>::pi * hz / sampleRate);
        g = to;
        damping = root2 + to;
        h = (float) (1.0 / (1.0 + root2 * to + to * to));
    }
    void reset() noexcept { s1 = s2 = s3 = s4 = 0.0f; }

    void split (Four x, Four& low, Four& high) noexcept
    {
        Four l, b, y;
        first (x, l, b, y);
        const Four y2 = (l - damping * s3 - s4) * h;
        const Four b2 = g * y2 + s3;
        s3 = g * y2 + b2;
        low = g * b2 + s4;
        s4 = g * b2 + low;
        high = l - root2 * b + y - low;
    }

    Four allPass (Four x) noexcept
    {
        Four l, b, y;
        first (x, l, b, y);
        return l - root2 * b + y;
    }

private:
    void first (Four x, Four& low, Four& band, Four& high) noexcept
    {
        high = (x - damping * s1 - s2) * h;
        band = g * high + s1;
        s1 = g * high + band;
        low = g * band + s2;
        s2 = g * band + low;
    }

    static constexpr float root2 = 1.41421354f;
    Four g, h, damping, s1, s2, s3, s4;
};

//==============================================================================
/** Peak/RMS envelope follower with separate attack and release, in the linear domain. */
class EnvelopeFollower
{
public:
    void setup (double sampleRate, float attackMs, float releaseMs) noexcept
    {
        sr = sampleRate;
        att = msToCoeff (attackMs, sampleRate);
        rel = msToCoeff (releaseMs, sampleRate);
    }
    float process (float x, int ch) noexcept
    {
        auto& e = env[(size_t) ch];
        const float coeff = x > e ? att : rel;
        e = x + coeff * (e - x);
        return e;
    }
    void reset() noexcept { env = {}; }
    double sr = 44100.0;

    /** Both channels at once: see Svf::Both. */
    class Both
    {
    public:
        explicit Both (EnvelopeFollower& f) noexcept : follower (f), att (f.att), rel (f.rel), e (f.env[0], f.env[1]) {}
        ~Both() noexcept { e.store (follower.env[0], follower.env[1]); }
        Four process (Four x) noexcept { return e = x + choose (x > e, att, rel) * (e - x); }

    private:
        EnvelopeFollower& follower;
        const Four att, rel;
        Four e;
        JUCE_DECLARE_NON_COPYABLE (Both)
    };

private:
    float att = 0, rel = 0;
    std::array<float, 2> env {};
};

/** Static compressor/expander curve with soft knee. Returns gain change in dB (≤ 0 for compression). */
inline float compressorGainDb (float inDb, float threshold, float ratio, float knee) noexcept
{
    const float slope = 1.0f / std::max (ratio, 1.0f) - 1.0f;
    const float over = inDb - threshold;
    if (knee > 0.0f && std::abs (over) < knee * 0.5f)
    {
        const float x = over + knee * 0.5f;
        return slope * x * x / (2.0f * knee);
    }
    return over > 0.0f ? slope * over : 0.0f;
}

inline Four compressorGainDb (Four inDb, Four threshold, Four ratio, Four knee) noexcept
{
    const Four slope = 1.0f / max (ratio, 1.0f) - 1.0f, over = inDb - threshold, x = over + knee * 0.5f;
    return choose (abs (over) < knee * 0.5f, slope * x * x / (2.0f * knee), choose (over > 0.0f, slope * over, 0.0f));
}

//==============================================================================
/** The cubic (Hermite) curve through four samples in a row, `f` of the way from x0 to x1. */
template <typename Number>
Number cubic (Number xm1, Number x0, Number x1, Number x2, Number f) noexcept
{
    const Number c1 = 0.5f * (x1 - xm1);
    const Number c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const Number c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

/** Ring-buffer delay with fractional (cubic Hermite) reads.

    It works sample by sample, or in runs of up to `longestRun` samples at a time, which is several times
    lighter. A run gives the same numbers as long as nothing in it is read before it is pushed: whoever reads
    first and pushes afterwards needs delays of more than the run. */
class DelayLine
{
public:
    void setMaxSamples (int maxSamples, int numChannels)
    {
        int size = 64;
        while (size < maxSamples + 4)
            size <<= 1;
        mask = size - 1;
        stride = size + margin + 16; // the channels don't start a power of two apart, which would crowd the cache
        buffer.assign ((size_t) (numChannels * stride), 0.0f);
        write = 0;
    }

    void push (int ch, float x) noexcept
    {
        float* b = channel (ch);
        b[write] = x;
        if (write < margin)
            b[write + mask + 1] = x;
    }
    void advance() noexcept { write = (write + 1) & mask; }

    /** Read `delay` samples behind the most recently pushed sample. */
    float read (int ch, float delay) const noexcept
    {
        delay = juce::jlimit (1.0f, (float) (mask - 3), delay);
        const int d = (int) delay;
        const float* x = channel (ch) + ((write - d - 2) & mask);
        return cubic (x[3], x[2], x[1], x[0], delay - (float) d);
    }

    /** The same from every `apart`-th sample only: for a part of InTurns. */
    float read (int ch, float delay, int apart) const noexcept
    {
        const float steps = juce::jlimit (1.0f, (float) (mask / apart - 3), delay / (float) apart);
        const int d = (int) steps;
        const float* x = channel (ch) + ((write - (d + 2) * apart) & mask);
        return cubic (x[3 * apart], x[2 * apart], x[apart], x[0], steps - (float) d);
    }

    float readInt (int ch, int delay) const noexcept
    {
        return channel (ch)[(write - delay) & mask];
    }

    /** A run of `n` samples; advance (n) once every channel has its own. */
    void push (int ch, const float* x, int n) noexcept
    {
        float* b = channel (ch);
        const int untilEnd = std::min (n, mask + 1 - write);
        std::copy_n (x, untilEnd, b + write);
        std::copy_n (x + untilEnd, n - untilEnd, b);
        if (write < margin || untilEnd < n)
            std::copy_n (b, margin, b + mask + 1);
    }
    void advance (int n) noexcept { write = (write + n) & mask; }

    /** read() for this sample and the n - 1 after it, all with the same delay. `out` needs room for 3 more. */
    void read (int ch, float delay, float* out, int n) const noexcept
    {
        delay = juce::jlimit (1.0f, (float) (mask - 3), delay);
        const int d = (int) delay;
        const Four f (delay - (float) d);
        const float* x = channel (ch) + ((write - d - 2) & mask);
        for (int i = 0; i < n; i += 4)
            cubic (Four::load (x + i + 3), Four::load (x + i + 2), Four::load (x + i + 1), Four::load (x + i), f).store (out + i);
    }

    /** What readInt() gives for this sample and those after it: a run lies in one piece. */
    const float* run (int ch, int delay) const noexcept { return channel (ch) + ((write - delay) & mask); }

    /** Takes in a block and gives back what came `late` samples earlier; with 0 it only listens. */
    void delay (float* const* channels, int numChannels, int n, int late) noexcept
    {
        jassert (late <= mask + 1 - longestRun);
        for (int start = 0; start < n; start += longestRun)
        {
            const int k = std::min (longestRun, n - start);
            for (int ch = 0; ch < numChannels; ++ch)
            {
                push (ch, channels[ch] + start, k);
                if (late > 0)
                    std::copy_n (run (ch, late), k, channels[ch] + start);
            }
            advance (k);
        }
    }

    /** Four channels from `first` on, each with its own delay, `later` samples into a run. */
    Four readChannels (int first, Four delay, int later) const noexcept
    {
        const float* b = channel (first);
        return gather ({ b, b + stride, b + 2 * stride, b + 3 * stride }, delay, later);
    }

    /** One channel with four delays. */
    Four readFour (int ch, Four delay) const noexcept
    {
        const float* b = channel (ch);
        return gather ({ b, b, b, b }, delay, 0);
    }

    void clear() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); }
    void release() { buffer = {}; }
    int capacity() const noexcept { return mask; }

private:
    Four gather (const float* const (&from)[4], Four delay, int later) const noexcept
    {
        delay = min (max (delay, 1.0f), (float) (mask - 3));
        const auto whole = truncated (delay);
        int d[4];
        whole.store (d);
        const int at = write + later - 2;
        Four x2 = Four::load (from[0] + ((at - d[0]) & mask)), x1 = Four::load (from[1] + ((at - d[1]) & mask));
        Four x0 = Four::load (from[2] + ((at - d[2]) & mask)), xm1 = Four::load (from[3] + ((at - d[3]) & mask));
        transpose (x2, x1, x0, xm1);
        return cubic (xm1, x0, x1, x2, delay - toFour (whole));
    }

    float* channel (int ch) noexcept { return buffer.data() + ch * stride; }
    const float* channel (int ch) const noexcept { return buffer.data() + ch * stride; }

    // The start of the ring comes once more behind its end, so that whatever is read lies in one piece.
    static constexpr int margin = longestRun + 8;
    std::vector<float> buffer;
    int stride = 0;
    int mask = 0;
    int write = 0;
};

//==============================================================================
/** Low-frequency oscillator. Phase in [0, 1). */
class Lfo
{
public:
    enum class Shape { sine, triangle, saw, square, random };

    float process (double sampleRate, float rateHz, Shape shape, float phaseOffset = 0.0f) noexcept
    {
        float ph = phase + phaseOffset;
        ph -= std::floor (ph);
        float y = 0.0f;
        switch (shape)
        {
            case Shape::sine:     y = std::sin (twoPi * ph); break;
            case Shape::triangle: y = 1.0f - 4.0f * std::abs (ph - 0.5f); break;
            case Shape::saw:      y = 2.0f * ph - 1.0f; break;
            case Shape::square:   y = ph < 0.5f ? 1.0f : -1.0f; break;
            case Shape::random:   y = randomCurrent + (randomTarget - randomCurrent) * (0.5f - 0.5f * std::cos (pi * ph)); break;
        }
        advance (sampleRate, rateHz);
        return y;
    }

    /** The next sample, or the one after `n`, without the value of this one, for a movement nobody hears right now.
        It gets there step by step: rounded in one go, it would come out somewhere else than process() does. */
    void advance (double sampleRate, float rateHz, int n = 1) noexcept
    {
        for (const auto step = (float) (rateHz / sampleRate); n > 0; --n)
        {
            phase += step;
            if (phase >= 1.0f)
            {
                phase -= std::floor (phase);
                randomCurrent = randomTarget;
                randomTarget = noise.next();
            }
        }
    }

    void reset (float startPhase = 0.0f) noexcept { phase = startPhase; }
    float getPhase() const noexcept { return phase; }

private:
    float phase = 0.0f;
    float randomCurrent = 0.0f, randomTarget = 0.0f;
    Noise noise;
};

/** A phase (0 to 1) one step on. */
inline Four turned (Four phase, Four step) noexcept
{
    phase += step;
    return choose (phase < 1.0f, phase, phase - 1.0f);
}

/** Four sine LFOs in one. The phases go from 0 to 1. */
class SineLfos
{
public:
    void reset (Four startPhases) noexcept { phase = startPhases; }
    /** `step` is the rate divided by the sample rate, `offset` 0 or more and below 1. */
    Four process (Four step, Four offset) noexcept
    {
        const Four at = phase + offset;
        advance (step);
        return sineOfTurns (choose (at < 1.0f, at, at - 1.0f));
    }
    void advance (Four step, int n = 1) noexcept
    {
        for (; n > 0; --n)
            phase = turned (phase, step);
    }

private:
    Four phase;
};

//==============================================================================
/** Static curves for Adaa: the output y at x, and the area under the curve from 0 to x. */
namespace shapers
{
    struct Point { Four y, area; };

    struct Tanh
    {
        static Point at (Four x) noexcept
        {
            // Both come from one exponential. log (cosh (x)) is only exact to a ten-millionth,
            // which is a loud grain once Adaa divides it by the small steps of a quiet sound.
            const Four a = abs (x), e = expm1Below0 (-2.0f * a);
            return { copySign (-e / (2.0f + e), x), a + log1pNear0 (0.5f * e) };
        }
    };
    struct HardClip
    {
        static Point at (Four x) noexcept
        {
            const Four a = abs (x);
            return { min (max (x, -1.0f), 1.0f), choose (a > 1.0f, a - 0.5f, 0.5f * x * x) };
        }
    };
    struct Atan // tape-like
    {
        static Point at (Four x) noexcept
        {
            const Four a = 1.5707963f * x, y = 0.6366198f * atanOf (a);
            return { y, x * y - 0.2026424f * log1pAbove0 (a * a) };
        }
    };
    struct SineFold
    {
        static Point at (Four x) noexcept
        {
            Four s, c;
            sineAndCosine (0.5f * x, s, c);
            return { 2.0f * s * c, 2.0f * s * s };
        }
    };
    struct Cubic // soft, gentle (x - x^3/3 inside |x|<1)
    {
        static Point at (Four x) noexcept
        {
            const Four a = abs (x), x2 = x * x;
            const auto full = a > 1.0f;
            return { choose (full, copySign (1.0f, x), 1.5f * x * (1.0f - x2 / 3.0f)),
                     choose (full, a - 0.375f, x2 * (0.75f - 0.125f * x2)) };
        }
    };
} // namespace shapers

/** A static waveshaper that stays clean without oversampling, for up to four sounds at once.

    Worked out sample by sample, a curve folds the overtones it makes above half the sample
    rate back down as false tones. The cure is the mean of the curve between two samples
    (first-order antiderivative anti-aliasing), but that also takes treble away: 2 dB at
    10 kHz and 6 dB at 16 kHz at a 48 kHz sample rate. Most music never bends the curve fast
    enough to need it. So the plain curve plays, treble intact, and the mean fades in only
    while the curve bends a lot between two samples: loud, fast sounds. */
template <typename Shaper>
class Adaa
{
public:
    /** Above the plugin's own sample rate, or in a layer beside the dry sound, the mean costs
        next to no treble. There it can step in much sooner, so steady high notes stay clean too. */
    void stepInEarly (bool early) noexcept
    {
        const float a = early ? 0.01f : 0.05f, b = early ? 0.03f : 0.1f;
        from = a * a;
        full = b * b;
    }

    Four process (Four x) noexcept
    {
        const auto now = Shaper::at (x);
        const Four step = x - was, ends = 0.5f * (now.y + at.y);
        const Four mean = choose (abs (step) > 1.0e-4f, (now.area - at.area) / step, ends);
        const Four off = ends - mean;
        bend += pace * (off * off - bend);
        power += pace * (mean * mean - power);
        was = x;
        at = now;
        const Four need = (bend - from * power) / ((full - from) * power + 1.0e-12f);
        return now.y + min (max (need, 0.0f), 1.0f) * (mean - now.y);
    }

    /** The same for a run of a stereo sound, in place: two samples at a time, for little more than half the work. */
    void process (Run& x, int n) noexcept
    {
        size_t i = 0;
        for (; i + 1 < (size_t) n; i += 2)
        {
            const Four both = firstHalves (x[i], x[i + 1]);
            const auto now = Shaper::at (both);
            const Four step = both - firstHalves (was, both), ends = 0.5f * (now.y + firstHalves (at.y, now.y));
            const Four mean = choose (abs (step) > 1.0e-4f, (now.area - firstHalves (at.area, now.area)) / step, ends);
            const Four off = ends - mean, bent = off * off, loud = mean * mean;
            const Four bend0 = bend + pace * (bent - bend), power0 = power + pace * (loud - power);
            bend = bend0 + pace * (lastHalves (bent, bent) - bend0);
            power = power0 + pace * (lastHalves (loud, loud) - power0);
            const Four bends = firstHalves (bend0, bend), powers = firstHalves (power0, power);
            const Four need = (bends - from * powers) / ((full - from) * powers + 1.0e-12f);
            x[i] = now.y + min (max (need, 0.0f), 1.0f) * (mean - now.y);
            x[i + 1] = lastHalves (x[i], x[i]);
            was = lastHalves (both, both);
            at = { lastHalves (now.y, now.y), lastHalves (now.area, now.area) };
        }
        for (; i < (size_t) n; ++i)
            x[i] = process (x[i]);
    }
    void reset() noexcept { was = lean = bend = power = at.y = at.area = 0.0f; }

    /** For a curve with a bias, before every block: where silence lies on it. When that moves, the last sample
        moves along. Otherwise the first mean would reach from the old bias to the new one, and silence would click. */
    void leanTo (Four bias) noexcept
    {
        was += bias - lean;
        lean = bias;
        at = Shaper::at (was);
    }

private:
    static constexpr float pace = 1.0f / 1440.0f;   // 30 ms at 48 kHz
    float from = 0.05f * 0.05f, full = 0.1f * 0.1f; // bend against level, as powers
    Four was, lean, bend, power;
    shapers::Point at;
};

//==============================================================================
/** Slowly matches output loudness to input loudness (by up to 18 dB), so "more" never
    just means "louder". Feed it the input and output RMS of each block. */
class AutoGain
{
public:
    /** `seconds` is how slowly the gain follows: 0.4 s for saturation, longer for
        effects whose level moves on purpose (a rhythmic filter must keep its pulse).
        `maxBoost` is a linear gain; more than the usual 18 dB is only for effects that can
        turn the sound down further than that. */
    void prepare (double sampleRate, float seconds = 0.4f, float maxBoost = 8.0f) noexcept
    {
        limit = maxBoost;
        sr = (float) sampleRate;
        slow = since = seconds;
        inPow = outPow = 1.0e-6f;
        gain = 1.0f;
    }
    /** `numSamples` may be fewer than prepared for: hosts cut blocks short, and so does Motion. */
    float update (float inRms, float outRms, int numSamples) noexcept
    {
        since = std::min (slow, since + (float) numSamples / sr);
        const float k = std::exp (-(float) numSamples / (std::max (0.05f, since) * sr));
        inPow = inRms * inRms + k * (inPow - inRms * inRms);
        outPow = outRms * outRms + k * (outPow - outRms * outRms);
        if (inPow > 1.0e-7f && outPow > 1.0e-7f)
            gain = juce::jlimit (0.125f, limit, std::sqrt (inPow / outPow));
        return gain;
    }
    float current() const noexcept { return gain; }
    /** The same for a block of silence that the effect rested through. */
    float rest (int numSamples) noexcept { return update (0.0f, 0.0f, numSamples); }

    /** Forget what the sound was like and measure afresh: after a jump in level that isn't part of
        the playing, such as another filter model. The average grows back to its usual length. */
    void hurry() noexcept { since = 0.0f; }

private:
    float sr = 44100.0f, slow = 0.4f, since = 0.4f, limit = 8.0f, inPow = 1.0e-6f, outPow = 1.0e-6f, gain = 1.0f;
};

float blockRms (const juce::AudioBuffer<float>& b, int numSamples) noexcept;

/** A Level knob in dB that glides from block to block. */
class OutLevel
{
public:
    void reset() noexcept { last = -1.0f; }
    void apply (juce::AudioBuffer<float>& b, int n, int numChannels, float db) noexcept
    {
        const float to = std::abs (db) < 0.01f ? 1.0f : dbToGain (db);
        const float from = last < 0.0f ? to : last;
        if (std::abs (to - 1.0f) + std::abs (from - 1.0f) > 1.0e-6f)
            for (int ch = 0; ch < numChannels; ++ch)
                b.applyGainRamp (ch, 0, n, from, to);
        last = to;
    }

private:
    float last = -1.0f;
};

/** What an effect does from one sample to the next changes with the sample rate: at 96 kHz an all-pass puts the notches
    elsewhere, and a loop that is a sample longer than its delay rings higher. So at 88.2 kHz and up there are several of
    such a part, one for every 44.1 or 48 kHz of the sample rate, which take the samples in turns. Together they are what
    a single one is at 48 kHz, for all that lies below 24 kHz, and no later (D83). Part has the memory of one. */
template <typename Part>
class InTurns
{
public:
    static constexpr int most = 4;

    /** How many take part. Another number than before makes them start afresh. */
    void setCount (int n) noexcept
    {
        jassert (n >= 1 && n <= most);
        if (n == count)
            return;
        count = n;
        reset();
    }
    int getCount() const noexcept { return count; }
    void reset() noexcept
    {
        parts = {};
        turn = 0;
    }

    /** The one that this sample belongs to. */
    Part& now() noexcept { return parts[(size_t) turn]; }
    /** Is it the first one's turn, as many times a second as at 44.1 or 48 kHz? */
    bool isFirst() const noexcept { return turn == 0; }
    void next() noexcept { turn = turn + 1 < count ? turn + 1 : 0; }
    void skip (int samples) noexcept { turn = (turn + samples) % count; }

    // Those that take part.
    auto begin() noexcept { return parts.begin(); }
    auto end() noexcept { return parts.begin() + count; }

private:
    std::array<Part, most> parts {};
    int count = 1, turn = 0;
};

/** An Auto Gain switch for effects whose level moves on purpose: measures a block before and
    after the effect, follows over `seconds`, and never steps. It turns up by 20 dB a second at
    most: the effect's own delay makes the very first moment look too quiet. */
class LevelKeeper
{
public:
    void prepare (double sampleRate, int blockSize, float seconds) noexcept
    {
        follow.prepare (sampleRate, seconds);
        block = blockSize;
        risePerBlock = 20.0f * (float) blockSize / (float) sampleRate;
        reset();
    }
    void reset() noexcept { last = 1.0f; }

    /** Before the effect. */
    void before (const juce::AudioBuffer<float>& b, int n) noexcept { inRms = blockRms (b, n); }
    /** After it. */
    void after (juce::AudioBuffer<float>& b, int n, int numChannels, bool on) noexcept
    {
        const float from = last;
        move (follow.update (inRms, blockRms (b, n), n), n, on);
        if (std::abs (from - 1.0f) > 1.0e-6f || std::abs (last - 1.0f) > 1.0e-6f)
            for (int ch = 0; ch < numChannels; ++ch)
                b.applyGainRamp (ch, 0, n, from, last);
    }
    /** Both for a block of silence that the effect rested through. */
    void rest (int n, bool on) noexcept { move (follow.update (0.0f, 0.0f, n), n, on); }

private:
    void move (float wanted, int n, bool on) noexcept
    {
        const float rise = dbToGain (risePerBlock * (float) n / (float) block);
        last = on ? std::min (wanted, std::max (1.0f, last) * rise) : 1.0f;
    }

    AutoGain follow;
    int block = 1;
    float inRms = 0.0f, last = 1.0f, risePerBlock = 0.0f;
};

/** The sum of the squares of `n` samples. Four sums side by side: in a single one every sample would have to wait for
    the one before it. */
inline double energy (const float* x, int n) noexcept
{
    double sums[4] {};
    int i = 0;
    for (; i + 4 <= n; i += 4)
        for (int k = 0; k < 4; ++k)
            sums[k] += (double) x[i + k] * x[i + k];
    for (; i < n; ++i)
        sums[0] += (double) x[i] * x[i];
    return (sums[0] + sums[1]) + (sums[2] + sums[3]);
}

inline float blockRms (const juce::AudioBuffer<float>& b, int numSamples) noexcept
{
    double sum = 0.0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        sum += energy (b.getReadPointer (ch), numSamples);
    return (float) std::sqrt (sum / std::max (1, numSamples * b.getNumChannels()));
}

/** The RMS of a sound as the ear weighs it: like a loudness meter, only with a little less of the deep bass, so that a
    big kick counts for what is heard of it and not for its power. */
class EarRms
{
public:
    void prepare (double sampleRate) noexcept
    {
        highs.setup (Svf::Type::highShelf, sampleRate, 1500.0f, 0.707f, 4.0f);
        rumble.setup (Svf::Type::highPass, sampleRate, 60.0f, 0.5f);
        reset();
    }
    void reset() noexcept { states = {}; }

    float measure (const juce::AudioBuffer<float>& b, int numSamples) noexcept
    {
        const Svf::Wide shelf (highs), cut (rumble);
        auto [s0, s1, s2, s3] = states;
        const float *left = b.getReadPointer (0), *right = b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0);
        Four sum = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const Four x = cut.process (shelf.process ({ left[i], right[i], 0.0f, 0.0f }, s0, s1), s2, s3);
            sum += x * x;
        }
        states = { s0, s1, s2, s3 };
        float both[4];
        sum.store (both);
        return std::sqrt ((both[0] + both[1]) / (float) std::max (1, 2 * numSamples));
    }

private:
    Svf highs, rumble;
    std::array<Four, 4> states {};
};

//==============================================================================
/** A random number between -1 and 1 for each step, the same every time the song plays. */
inline float randomAt (std::int64_t n) noexcept
{
    auto x = (std::uint64_t) n * 0x9e3779b97f4a7c15ull + 0x632be59bd9b4e019ull;
    x ^= x >> 31;
    x *= 0xbf58476d1ce4e5b9ull;
    x ^= x >> 29;
    return (float) ((double) (x >> 40) / (double) (1 << 23)) - 1.0f;
}

/** The same numbers with a smooth way between them. */
inline float driftAt (double position) noexcept
{
    const double step = std::floor (position);
    const float x = (float) (position - step), a = randomAt ((std::int64_t) step), b = randomAt ((std::int64_t) step + 1);
    return a + x * x * (3.0f - 2.0f * x) * (b - a);
}

/** How hard somebody plays: the level compared with its own recent peaks (0..1), so what follows
    it does the same at any volume. Quieter than -50 dB counts as silence. */
class PlayingLevel
{
public:
    void reset() noexcept { level = loudest = value = 0.0f; }
    /** `peak` of the next `n` samples; `fallMs` is how slowly it lets go (it rises ten times faster). */
    float update (float peak, int n, float fallMs, double sampleRate) noexcept
    {
        const float ms = -1000.0f * (float) n / (float) sampleRate;
        auto coef = [ms] (float time) { return 1.0f - std::exp (ms / time); };
        level += (peak - level) * coef (peak > level ? juce::jlimit (1.0f, 60.0f, 0.1f * fallMs) : fallMs);
        loudest += (level - loudest) * coef (level > loudest ? 20.0f : 6000.0f);
        return value = juce::jlimit (0.0f, 1.0f, level / std::max (0.003f, loudest));
    }
    float now() const noexcept { return value; }

private:
    float level = 0.0f, loudest = 0.0f, value = 0.0f;
};

/** Tells whether an effect set to an external key actually hears one: the host may not
    offer the input at all, or offer it with nothing routed to it (silence). */
class KeyWatch
{
public:
    /** Audio thread, once per block. */
    void update (bool external, const juce::AudioBuffer<float>* key, int numSamples, double sampleRate) noexcept
    {
        float peak = 0.0f;
        if (external && key != nullptr)
            for (int ch = 0; ch < key->getNumChannels(); ++ch)
                peak = std::max (peak, key->getMagnitude (ch, 0, numSamples));
        if (! external || peak > 1.0e-4f) // -80 dBFS
            quietSamples = 0;
        else if (quietSamples < (long) (sampleRate * 60.0))
            quietSamples += numSamples;
        // A key that is only quiet for a moment (between kicks) is still a key.
        missing.store (external && (key == nullptr || key->getNumChannels() == 0 || (double) quietSamples > sampleRate * 4.0),
                       std::memory_order_relaxed);
    }
    bool isMissing() const noexcept { return missing.load (std::memory_order_relaxed); }

private:
    long quietSamples = 0;
    std::atomic<bool> missing { false };
};

//==============================================================================
/** How high a sound gets between its samples (true peaks), from an 8x polyphase interpolator. One
    for each side. */
class TruePeakDetector
{
public:
    static constexpr int phaseLength = 48, phases = 8;
    static constexpr int latency = phaseLength / 2; // group delay in input samples

    void reset() noexcept { sound = {}; }

    /** The highest of the interpolated points around each of `n` samples (up to longestRun). They are exact
        where they are over `floor`; where they aren't, all that is sure is that they aren't, and that saves
        most of the work. */
    void process (const float* x, int n, float floor, float* peaks) noexcept
    {
        constexpr int before = phaseLength - 1;
        std::copy_n (x, n, sound.data() + before);
        Four loudest = 0.0f;
        for (int i = 0; i < before + n; i += 4)
            loudest = max (loudest, abs (Four::load (sound.data() + i)));
        const float highest = largest (loudest);

        for (int i = 0; i < n; ++i)
            peaks[i] = std::abs (x[i]);
        if (highest * taps.reach > floor)
            for (int i = 0; i < n; i += 4)
            {
                // The taps in the middle say nearly all, and the others can't add more than this.
                const Four atMost = middle (sound.data() + i) + highest * taps.reachOutside;
                if (! anyOf (atMost > floor))
                    continue;
                float most[4];
                atMost.store (most);
                for (int k = 0; k < std::min (4, n - i); ++k)
                    if (most[k] > floor)
                        peaks[i + k] = std::max (peaks[i + k], exact (sound.data() + i + k));
            }
        std::copy_n (sound.data() + n, before, sound.data());
    }

    /** One sample, exactly. */
    float process (float x) noexcept
    {
        float peak;
        process (&x, 1, -1.0f, &peak);
        return peak;
    }

private:
    static constexpr int half = phaseLength / 2, middlePairs = 8;

    /** The window is symmetric, so phase 7-p is phase p read backwards. Splitting each pair into
        an even and an odd part gives both from one set of sums: even + odd is phase p, even - odd
        is phase 7-p. Half the work, and the four pairs of phases sit side by side. */
    struct Taps
    {
        std::array<std::array<float, 4>, (size_t) half> even {}, odd {}; // from the outside in
        float reach = 0.0f, reachOutside = 0.0f; // the most that a sound of 1 can give, from all taps and from those outside the middle

        Taps()
        {
            // 8x interpolation with a 384-tap Kaiser-windowed sinc (beta 8) cut at the input's
            // Nyquist, split into 8 phases of 48 taps. Flat to 0.45·fs (within 0.01 dB) with images
            // 60 dB down, and at most ~0.15 dB under the true peak between its points (a 4x estimate
            // can miss by 0.6 dB). Each phase is normalised to unity DC gain.
            constexpr int all = phaseLength * phases;
            const double beta = 8.0, i0Beta = besselI0 (beta), cutoff = 1.0; // at Nyquist
            std::array<std::array<float, (size_t) phaseLength>, (size_t) phases> coeffs {};
            for (int n = 0; n < all; ++n)
            {
                const double t = (n - (all - 1) / 2.0) / (double) phases; // never exactly 0 for an even tap count
                const double sinc = std::sin (juce::MathConstants<double>::pi * cutoff * t) / (juce::MathConstants<double>::pi * t);
                const double x = 2.0 * n / (all - 1) - 1.0;
                const double w = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - x * x))) / i0Beta;
                coeffs[(size_t) (n % phases)][(size_t) (n / phases)] = (float) (sinc * w);
            }
            for (auto& phase : coeffs)
            {
                float sum = 0.0f;
                for (auto c : phase)
                    sum += c;
                for (auto& c : phase)
                    c /= sum;
                float whole = 1.0e-4f, outside = 1.0e-4f; // more than rounding can add
                for (int k = 0; k < phaseLength; ++k)
                {
                    whole += std::abs (phase[(size_t) k]);
                    if (k < half - middlePairs || k >= half + middlePairs)
                        outside += std::abs (phase[(size_t) k]);
                }
                reach = std::max (reach, whole);
                reachOutside = std::max (reachOutside, outside);
            }
            for (size_t k = 0; k < (size_t) half; ++k)
                for (size_t ph = 0; ph < 4; ++ph)
                {
                    const float c0 = coeffs[ph][k], c1 = coeffs[ph][(size_t) phaseLength - 1 - k];
                    even[k][ph] = 0.5f * (c0 + c1);
                    odd[k][ph] = 0.5f * (c0 - c1);
                }
        }

        static double besselI0 (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 30; ++k)
            {
                term *= (x / (2.0 * k)) * (x / (2.0 * k));
                sum += term;
            }
            return sum;
        }
    };

    static const Taps& getTaps()
    {
        static const Taps all;
        return all;
    }

    /** The highest point of the taps in the middle, for four samples in a row. `from`: the oldest sound that the first of them uses. */
    Four middle (const float* from) const noexcept
    {
        std::array<Four, 4> e, o;
        for (int k = half - middlePairs; k < half; ++k)
        {
            const Four older = Four::load (from + k), newer = Four::load (from + phaseLength - 1 - k), sum = newer + older, diff = newer - older;
            for (size_t ph = 0; ph < 4; ++ph)
            {
                e[ph] += taps.even[(size_t) k][ph] * sum;
                o[ph] += taps.odd[(size_t) k][ph] * diff;
            }
        }
        Four highest = 0.0f;
        for (size_t ph = 0; ph < 4; ++ph)
            highest = max (highest, abs (e[ph]) + abs (o[ph])); // = max (|even + odd|, |even - odd|)
        return highest;
    }

    /** The highest point of all taps for one sample. */
    float exact (const float* from) const noexcept
    {
        float sum[half], diff[half];
        for (int k = 0; k < half; ++k)
        {
            sum[k] = from[phaseLength - 1 - k] + from[k];
            diff[k] = from[phaseLength - 1 - k] - from[k];
        }
        // Two running sums each, so the CPU can overlap the additions.
        Four e0, e1, o0, o1;
        for (size_t k = 0; k < (size_t) half; k += 2)
        {
            e0 += Four::load (taps.even[k].data()) * sum[k];
            o0 += Four::load (taps.odd[k].data()) * diff[k];
            e1 += Four::load (taps.even[k + 1].data()) * sum[k + 1];
            o1 += Four::load (taps.odd[k + 1].data()) * diff[k + 1];
        }
        return largest (abs (e0 + e1) + abs (o0 + o1));
    }

    const Taps& taps = getTaps();
    std::array<float, (size_t) (phaseLength - 1 + longestRun + 4)> sound {}; // what the first sample of a run looks back on, then the run
};

//==============================================================================
/** ITU-R BS.1770 loudness meter: momentary, short-term and gated integrated LUFS. */
class LoudnessMeter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        // K-weighting filters (pre-filter shelf + RLB high-pass), coefficients per libebur128.
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        double K = std::tan (juce::MathConstants<double>::pi * f0 / sr);
        double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        double a0 = 1.0 + K / Q + K * K;
        pre = { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        const double f1 = 38.13547087602444, Q1 = 0.5003270373238773;
        K = std::tan (juce::MathConstants<double>::pi * f1 / sr);
        a0 = 1.0 + K / Q1 + K * K;
        rlb = { 1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q1 + K * K) / a0 };

        stepSamples = (int) std::round (sr * 0.1);
        histogram.assign (histBins, 0);
        binPowers(); // build the table here, not on the audio thread
        reset();
    }

    static constexpr int histBins = 800; // -70 .. +10 LUFS in 0.1 LU steps

    /** Mean square of each histogram bin's centre loudness (shared, built once). */
    static const std::array<double, (size_t) histBins>& binPowers()
    {
        static const auto table = []
        {
            std::array<double, (size_t) histBins> t {};
            for (int bin = 0; bin < histBins; ++bin)
                t[(size_t) bin] = std::pow (10.0, ((bin + 0.5) / 10.0 - 70.0 + 0.691) / 10.0);
            return t;
        }();
        return table;
    }

    void reset() noexcept
    {
        z = {};
        stepAcc = 0.0;
        stepCount = 0;
        steps = {};
        stepIndex = 0;
        stepsFilled = 0;
        std::fill (histogram.begin(), histogram.end(), 0);
        momentary = shortTerm = integrated = -70.0f;
    }

    void process (const juce::AudioBuffer<float>& b, int numSamples) noexcept
    {
        const int nch = std::min (2, b.getNumChannels());
        for (int i = 0; i < numSamples; ++i)
        {
            double sum = 0.0;
            for (int ch = 0; ch < nch; ++ch)
            {
                double x = b.getReadPointer (ch)[i];
                x = biquad (pre, z[(size_t) ch][0], z[(size_t) ch][1], x);
                x = biquad (rlb, z[(size_t) ch][2], z[(size_t) ch][3], x);
                sum += x * x;
            }
            if (nch == 1)
                sum *= 2.0; // mono played on two speakers
            stepAcc += sum;
            if (++stepCount >= stepSamples)
                finishStep();
        }
    }

    /** `n` samples of silence that the effect rested through. */
    void rest (int n) noexcept
    {
        while (n > 0)
        {
            const int part = std::min (n, stepSamples - stepCount);
            stepCount += part;
            n -= part;
            if (stepCount >= stepSamples)
                finishStep();
        }
    }

    float momentary = -70.0f, shortTerm = -70.0f, integrated = -70.0f;

private:
    using Coeffs = std::array<double, 5>; // b0 b1 b2 a1 a2

    static double biquad (const Coeffs& c, double& s1, double& s2, double x) noexcept
    {
        const double y = c[0] * x + s1;
        s1 = c[1] * x - c[3] * y + s2;
        s2 = c[2] * x - c[4] * y;
        return y;
    }

    static float toLufs (double meanSquare) noexcept
    {
        return meanSquare <= 1.0e-10 ? -70.0f : (float) (-0.691 + 10.0 * std::log10 (meanSquare));
    }

    void finishStep() noexcept
    {
        steps[(size_t) stepIndex] = stepAcc / stepCount;
        stepIndex = (stepIndex + 1) % 30;
        stepsFilled = std::min (30, stepsFilled + 1);
        stepAcc = 0.0;
        stepCount = 0;

        auto meanOf = [this] (int n)
        {
            double s = 0.0;
            for (int k = 1; k <= n; ++k)
                s += steps[(size_t) ((stepIndex - k + 30) % 30)];
            return s / n;
        };

        if (stepsFilled >= 4)
        {
            const double m = meanOf (4);
            momentary = toLufs (m);
            // Integrated: 400 ms blocks, 75 % overlap, absolute gate -70, relative gate -10 LU.
            if (momentary > -70.0f)
            {
                const int bin = juce::jlimit (0, histBins - 1, (int) ((momentary + 70.0f) * 10.0f));
                ++histogram[(size_t) bin];
                updateIntegrated();
            }
        }
        if (stepsFilled >= 30)
            shortTerm = toLufs (meanOf (30));
        else if (stepsFilled > 0)
            shortTerm = toLufs (meanOf (stepsFilled));
    }

    void updateIntegrated() noexcept
    {
        const auto& power = binPowers();
        double sum = 0.0;
        long count = 0;
        for (int i = 0; i < histBins; ++i)
            if (histogram[(size_t) i] > 0)
            {
                sum += histogram[(size_t) i] * power[(size_t) i];
                count += histogram[(size_t) i];
            }
        if (count == 0)
            return;
        const float relGate = toLufs (sum / (double) count) - 10.0f;
        const int startBin = juce::jlimit (0, histBins - 1, (int) ((relGate + 70.0f) * 10.0f));
        sum = 0.0;
        count = 0;
        for (int i = startBin; i < histBins; ++i)
            if (histogram[(size_t) i] > 0)
            {
                sum += histogram[(size_t) i] * power[(size_t) i];
                count += histogram[(size_t) i];
            }
        if (count > 0)
            integrated = toLufs (sum / (double) count);
    }

    double sr = 48000.0;
    Coeffs pre {}, rlb {};
    std::array<std::array<double, 4>, 2> z {};
    int stepSamples = 4800;
    double stepAcc = 0.0;
    int stepCount = 0;
    std::array<double, 30> steps {};
    int stepIndex = 0, stepsFilled = 0;
    std::vector<int> histogram;
};

} // namespace afax::dsp
