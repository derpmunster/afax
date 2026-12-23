#pragma once

// Header-only DSP building blocks shared by the ÄfÄX effects.
// Everything here is allocation-free after prepare()/setSize() and safe to use on the audio thread.

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <vector>

namespace afax::dsp
{

constexpr float pi = juce::MathConstants<float>::pi;
constexpr float twoPi = juce::MathConstants<float>::twoPi;

inline float dbToGain (float db) noexcept { return std::exp (db * 0.11512925464970229f); }
inline float gainToDb (float g) noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

/** The highest frequency a crossover may be set to. At or above half the sample rate its filter blows up,
    which a project at 22.05 kHz can ask for. */
inline float belowNyquist (float hz, double sampleRate) noexcept { return std::min (hz, 0.499f * (float) sampleRate); }

/** Time constant -> one-pole coefficient (reaches ~63 % in `ms`). */
inline float msToCoeff (float ms, double sampleRate) noexcept
{
    return ms <= 0.0f ? 0.0f : std::exp (-1.0f / (0.001f * ms * (float) sampleRate));
}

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
        sections = juce::jlimit (1, 4, order / 2);
        for (int i = 0; i < sections; ++i)
        {
            const float q = 1.0f / (2.0f * std::cos (pi * (2.0f * (float) i + 1.0f) / (4.0f * (float) sections)));
            svf[(size_t) i].setup (highPass ? Svf::Type::highPass : Svf::Type::lowPass, sampleRate, freq, q);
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

private:
    std::array<Svf, 4> svf;
    int sections = 1;
};

/** Topology-preserving one-pole low-pass / high-pass. */
class OnePole
{
public:
    void setCutoff (double sampleRate, float freq) noexcept
    {
        const float g = std::tan (pi * juce::jlimit (1.0f, (float) (sampleRate * 0.49), freq) / (float) sampleRate);
        G = g / (1.0f + g);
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

private:
    float G = 0.5f;
    std::array<float, 2> z {};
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

//==============================================================================
/** Ring-buffer delay with fractional (cubic Hermite) reads. */
class DelayLine
{
public:
    void setMaxSamples (int maxSamples, int numChannels)
    {
        int size = 1;
        while (size < maxSamples + 4)
            size <<= 1;
        mask = size - 1;
        buffer.assign ((size_t) numChannels, std::vector<float> ((size_t) size, 0.0f));
        write = 0;
    }

    void push (int ch, float x) noexcept { buffer[(size_t) ch][(size_t) write] = x; }
    void advance() noexcept { write = (write + 1) & mask; }

    /** Read `delay` samples behind the most recently pushed sample. */
    float read (int ch, float delay) const noexcept
    {
        const auto& b = buffer[(size_t) ch];
        delay = juce::jlimit (1.0f, (float) (mask - 3), delay);
        const int d = (int) delay;
        const float f = delay - (float) d;
        const float xm1 = b[(size_t) ((write - d + 1) & mask)];
        const float x0 = b[(size_t) ((write - d) & mask)];
        const float x1 = b[(size_t) ((write - d - 1) & mask)];
        const float x2 = b[(size_t) ((write - d - 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    float readInt (int ch, int delay) const noexcept
    {
        return buffer[(size_t) ch][(size_t) ((write - delay) & mask)];
    }

    void clear() noexcept
    {
        for (auto& b : buffer)
            std::fill (b.begin(), b.end(), 0.0f);
    }

    void release() { buffer = {}; }
    int capacity() const noexcept { return mask; }

private:
    std::vector<std::vector<float>> buffer;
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
        const float prev = phase;
        phase += (float) (rateHz / sampleRate);
        if (phase >= 1.0f)
        {
            phase -= std::floor (phase);
            randomCurrent = randomTarget;
            randomTarget = noise.next();
        }
        (void) prev;
        return y;
    }

    void reset (float startPhase = 0.0f) noexcept { phase = startPhase; }
    float getPhase() const noexcept { return phase; }

private:
    float phase = 0.0f;
    float randomCurrent = 0.0f, randomTarget = 0.0f;
    Noise noise;
};

//==============================================================================
/** Static curves for Adaa: the output y at x, and the area under the curve from 0 to x. */
namespace shapers
{
    struct Point { float y = 0.0f, area = 0.0f; };

    struct Tanh
    {
        static Point at (float x) noexcept
        {
            // Both come from one exponential. log (cosh (x)) is only exact to a ten-millionth,
            // which is a loud grain once Adaa divides it by the small steps of a quiet sound.
            const float a = std::abs (x), e = std::expm1 (-2.0f * a);
            return { std::copysign (-e / (2.0f + e), x), a + std::log1p (0.5f * e) };
        }
    };
    struct HardClip
    {
        static Point at (float x) noexcept
        {
            const float a = std::abs (x);
            return { juce::jlimit (-1.0f, 1.0f, x), a <= 1.0f ? 0.5f * x * x : a - 0.5f };
        }
    };
    struct Atan // tape-like
    {
        static Point at (float x) noexcept
        {
            const float a = 1.5707963f * x, y = 0.6366198f * std::atan (a);
            return { y, x * y - 0.2026424f * std::log1p (a * a) };
        }
    };
    struct SineFold
    {
        static Point at (float x) noexcept
        {
            const float s = std::sin (0.5f * x), c = std::cos (0.5f * x);
            return { 2.0f * s * c, 2.0f * s * s };
        }
    };
    struct Cubic // soft, gentle (x - x^3/3 inside |x|<1)
    {
        static Point at (float x) noexcept
        {
            const float a = std::abs (x), x2 = x * x;
            return a > 1.0f ? Point { std::copysign (1.0f, x), a - 0.375f }
                            : Point { 1.5f * x * (1.0f - x2 / 3.0f), x2 * (0.75f - 0.125f * x2) };
        }
    };
} // namespace shapers

/** A static waveshaper that stays clean without oversampling.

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

    float process (float x, int ch) noexcept
    {
        auto& s = st[(size_t) ch];
        const auto now = Shaper::at (x);
        const float step = x - s.x, ends = 0.5f * (now.y + s.at.y);
        const float mean = std::abs (step) > 1.0e-4f ? (now.area - s.at.area) / step : ends;
        const float bend = ends - mean;
        s.bend += pace * (bend * bend - s.bend);
        s.power += pace * (mean * mean - s.power);
        s.x = x;
        s.at = now;
        const float need = (s.bend - from * s.power) / ((full - from) * s.power + 1.0e-12f);
        return now.y + juce::jlimit (0.0f, 1.0f, need) * (mean - now.y);
    }
    void reset() noexcept { st = {}; }

private:
    static constexpr float pace = 1.0f / 1440.0f;   // 30 ms at 48 kHz
    float from = 0.05f * 0.05f, full = 0.1f * 0.1f; // bend against level, as powers

    struct State
    {
        float x = 0.0f, bend = 0.0f, power = 0.0f;
        shapers::Point at;
    };
    std::array<State, 2> st {};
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
        const float wanted = follow.update (inRms, blockRms (b, n), n);
        const float rise = dbToGain (risePerBlock * (float) n / (float) block);
        const float to = on ? std::min (wanted, std::max (1.0f, last) * rise) : 1.0f;
        if (std::abs (last - 1.0f) > 1.0e-6f || std::abs (to - 1.0f) > 1.0e-6f)
            for (int ch = 0; ch < numChannels; ++ch)
                b.applyGainRamp (ch, 0, n, last, to);
        last = to;
    }

private:
    AutoGain follow;
    int block = 1;
    float inRms = 0.0f, last = 1.0f, risePerBlock = 0.0f;
};

inline float blockRms (const juce::AudioBuffer<float>& b, int numSamples) noexcept
{
    double sum = 0.0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        const auto* d = b.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
            sum += (double) d[i] * d[i];
    }
    return (float) std::sqrt (sum / std::max (1, numSamples * b.getNumChannels()));
}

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
/** 8x polyphase interpolator used to estimate inter-sample (true) peaks. */
class TruePeakDetector
{
public:
    TruePeakDetector()
    {
        // 8x interpolation with a 384-tap Kaiser-windowed sinc (beta 8) cut at the input's
        // Nyquist, split into 8 phases of 48 taps. Flat to 0.45·fs (within 0.01 dB) with images
        // 60 dB down, and at most ~0.15 dB under the true peak between its points (a 4x estimate
        // can miss by 0.6 dB). Each phase is normalised to unity DC gain.
        constexpr int taps = phaseLength * phases;
        const double beta = 8.0, i0Beta = besselI0 (beta), cutoff = 1.0; // at Nyquist
        std::array<std::array<float, (size_t) phaseLength>, (size_t) phases> coeffs {};
        for (int n = 0; n < taps; ++n)
        {
            const double t = (n - (taps - 1) / 2.0) / (double) phases; // never exactly 0 for an even tap count
            const double sinc = std::sin (juce::MathConstants<double>::pi * cutoff * t) / (juce::MathConstants<double>::pi * t);
            const double x = 2.0 * n / (taps - 1) - 1.0;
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
        }

        // The window is symmetric, so phase 7-p is phase p read backwards. Splitting each
        // pair into an even and an odd part gives both from one set of sums: even + odd is
        // phase p, even - odd is phase 7-p. Half the work, and four pairs fit one register.
        for (size_t k = 0; k < (size_t) phaseLength / 2; ++k)
        {
            alignas (16) float e[4], o[4];
            for (size_t ph = 0; ph < 4; ++ph)
            {
                const float c0 = coeffs[ph][k], c1 = coeffs[ph][(size_t) phaseLength - 1 - k];
                e[ph] = 0.5f * (c0 + c1);
                o[ph] = 0.5f * (c0 - c1);
            }
            even[k] = Vec::fromRawArray (e);
            odd[k] = Vec::fromRawArray (o);
        }
    }

    /** Push one sample, return the max |value| of the interpolated points. */
    float process (float x, int ch) noexcept
    {
        auto& h = hist[(size_t) ch];
        auto& p = pos[(size_t) ch];
        p = (p + 1) % phaseLength;
        h[(size_t) p] = x;
        h[(size_t) (p + phaseLength)] = x; // mirrored so each phase reads one straight run
        const float* recent = h.data() + p + 1; // oldest .. newest
        constexpr int half = phaseLength / 2;
        float sum[half], diff[half];
        for (int k = 0; k < half; ++k)
        {
            sum[k] = recent[phaseLength - 1 - k] + recent[k];
            diff[k] = recent[phaseLength - 1 - k] - recent[k];
        }
        // Two running sums each, so the CPU can overlap the additions.
        auto e0 = Vec::expand (0.0f), e1 = e0, o0 = e0, o1 = e0;
        for (size_t k = 0; k < (size_t) half; k += 2)
        {
            e0 += even[k] * Vec::expand (sum[k]);
            o0 += odd[k] * Vec::expand (diff[k]);
            e1 += even[k + 1] * Vec::expand (sum[k + 1]);
            o1 += odd[k + 1] * Vec::expand (diff[k + 1]);
        }
        alignas (16) float e[4], o[4];
        (e0 + e1).copyToRawArray (e);
        (o0 + o1).copyToRawArray (o);
        float peak = std::abs (x);
        for (int ph = 0; ph < 4; ++ph)
            peak = std::max (peak, std::abs (e[ph]) + std::abs (o[ph])); // = max (|even + odd|, |even - odd|)
        return peak;
    }

    static constexpr int phaseLength = 48, phases = 8;
    static constexpr int latency = phaseLength / 2; // group delay in input samples

    void reset() noexcept
    {
        hist = {};
        pos = {};
    }

private:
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

    using Vec = juce::dsp::SIMDRegister<float>;
    static_assert (Vec::size() == 4 && phases == 8, "the phase pairs are packed four to a register");
    std::array<Vec, (size_t) phaseLength / 2> even {}, odd {};
    std::array<std::array<float, phaseLength * 2>, 2> hist {};
    std::array<int, 2> pos {};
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
