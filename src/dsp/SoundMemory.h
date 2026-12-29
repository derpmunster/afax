#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** What comes of sliding a piece of sound along a longer one, for 16 steps in a row. */
template <bool withSquares>
struct SlideOf
{
    static constexpr int steps = 16;
    std::array<float, steps> cross, own; // the products of what lies on each other, and the squares of the longer sound there

    /** `n` samples of `piece`, `apart` from each other, from `row` on. The row needs 15 samples more than that. */
    SlideOf (const float* piece, const float* row, int n, int apart = 1) noexcept
    {
        Four c0, c1, c2, c3, o0 (1.0e-9f), o1 (1.0e-9f), o2 (1.0e-9f), o3 (1.0e-9f);
        for (int i = 0; i < n; ++i, piece += apart, row += apart)
        {
            const Four x (*piece), y0 = Four::load (row), y1 = Four::load (row + 4), y2 = Four::load (row + 8), y3 = Four::load (row + 12);
            c0 += x * y0;
            c1 += x * y1;
            c2 += x * y2;
            c3 += x * y3;
            if constexpr (withSquares)
            {
                o0 += y0 * y0;
                o1 += y1 * y1;
                o2 += y2 * y2;
                o3 += y3 * y3;
            }
        }
        c0.store (cross.data());
        c1.store (cross.data() + 4);
        c2.store (cross.data() + 8);
        c3.store (cross.data() + 12);
        o0.store (own.data());
        o1.store (own.data() + 4);
        o2.store (own.data() + 8);
        o3.store (own.data() + 12);
    }
};
using Slide = SlideOf<true>;
using Products = SlideOf<false>; // for who knows the squares already

/** Says when a place that moves on by one each time is a multiple of a number, without a division every time. */
class Every
{
public:
    void set (int n) noexcept { number = n; }
    void reset() noexcept { next = 0; }
    int get() const noexcept { return number; }
    bool operator() (std::int64_t place) noexcept
    {
        if (place < next)
            return false;
        const auto over = place % number;
        next = place + number - over;
        return over == 0;
    }

private:
    int number = 1;
    std::int64_t next = 0;
};

/** How far from the middle one of three points in a row the peak of a curve through them lies: up to half a step. */
inline float peakBetween (float before, float highest, float after) noexcept
{
    const float bend = before - 2.0f * highest + after;
    return std::abs (bend) > 1.0e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (before - after) / bend) : 0.0f;
}

/** The last seconds of a stereo sound, to be read at any place and any speed. A place is a number
    of samples since the start, so it stays the same while new sound comes in.

    Read faster than it was recorded, a sound first loses what would end up above the highest
    frequency there is. Otherwise that would fold back down as a rough edge. */
class SoundMemory
{
public:
    void prepare (double sampleRate, double seconds)
    {
        std::int64_t size = 1;
        while (size < (std::int64_t) (sampleRate * seconds) + taps)
            size <<= 1;
        mask = size - 1;
        for (auto& side : sides)
            side.assign ((size_t) (size + taps), 0.0f); // the first few again behind the end, so every read is one piece
        written = apart = 0;
        kernels(); // made here, not while the sound plays
    }

    void release() { sides = {}; }

    void clear() noexcept
    {
        for (auto& side : sides)
            std::fill (side.begin(), side.end(), 0.0f);
        written = apart = 0;
    }

    void push (float left, float right) noexcept
    {
        const auto at = (size_t) (written & mask);
        sides[0][at] = left;
        sides[1][at] = right;
        if (at < (size_t) taps)
        {
            sides[0][at + (size_t) mask + 1] = left;
            sides[1][at + (size_t) mask + 1] = right;
        }
        ++written;
        if (! juce::exactlyEqual (left, right))
            apart = written;
    }

    /** `n` samples of silence. */
    void rest (int n) noexcept
    {
        for (; n > 0; --n)
            push (0.0f, 0.0f);
    }

    /** Takes over what another memory of the same size or larger knows from `first` on, and goes on from there. */
    void copy (const SoundMemory& other, std::int64_t first) noexcept
    {
        for (size_t side = 0; side < sides.size(); ++side)
        {
            auto& to = sides[side];
            for (std::int64_t place = std::max (first, other.written - mask - 1); place < other.written;)
            {
                const auto a = place & other.mask, b = place & mask;
                const auto n = std::min ({ (std::int64_t) (other.mask + 1) - a, (std::int64_t) (mask + 1) - b, other.written - place });
                std::copy_n (other.sides[side].begin() + (std::ptrdiff_t) a, n, to.begin() + (std::ptrdiff_t) b);
                place += n;
            }
            std::copy_n (to.begin(), taps, to.begin() + (std::ptrdiff_t) mask + 1);
        }
        written = other.written;
        apart = other.apart;
    }

    /** The place the next sample will have. */
    std::int64_t now() const noexcept { return written; }

    float at (int side, std::int64_t place) const noexcept { return sides[(size_t) side][(size_t) (place & mask)]; }
    /** The sound of one side from `place` on: up to `taps` samples lie in a row. */
    const float* run (int side, std::int64_t place) const noexcept { return sides[(size_t) side].data() + (place & mask); }
    float mono (std::int64_t place) const noexcept { return 0.5f * (at (0, place) + at (1, place)); }

    /** `n` samples from `place` on, in mono. What hasn't come in yet is silent. */
    void mono (std::int64_t place, int n, float* out) const noexcept
    {
        const int there = (int) juce::jlimit<std::int64_t> (0, n, written - place);
        for (int done = 0; done < there;)
        {
            const auto from = (place + done) & mask;
            const int k = (int) std::min<std::int64_t> (there - done, mask + 1 - from);
            const float *l = sides[0].data() + from, *r = sides[1].data() + from;
            for (int i = 0; i < k; ++i)
                out[done + i] = 0.5f * (l[i] + r[i]);
            done += k;
        }
        std::fill (out + there, out + n, 0.0f);
    }

    /** The filter to use at a speed (1 = as recorded). */
    static int filterFor (double speed) noexcept
    {
        return speed <= 1.0001 ? 0 : juce::jlimit (1, numFilters - 1, (int) std::ceil (std::log2 (speed) * stepsPerOctave - 0.02));
    }

    /** Left and right, between two samples too. `place` must be at least `reach` samples old. */
    Four read (double place, int filter) const noexcept
    {
        auto whole = (std::int64_t) place;
        whole -= (double) whole > place ? 1 : 0; // before the start, too, it is the sample to the left
        const float phase = (float) (place - (double) whole) * (float) phases;
        const int step = (int) phase;
        const Four part (phase - (float) step);
        const float* a = kernels().data() + (size_t) ((filter * (phases + 1) + step) * taps);
        const float* b = a + taps;
        const float *l = run (0, whole - taps / 2 + 1), *r = run (1, whole - taps / 2 + 1);
        Four l0, l1, r0, r1;
        for (int i = 0; i < taps; i += 8)
        {
            const Four a0 = Four::load (a + i), a1 = Four::load (a + i + 4);
            const Four w0 = a0 + part * (Four::load (b + i) - a0), w1 = a1 + part * (Four::load (b + i + 4) - a1);
            l0 += w0 * Four::load (l + i);
            l1 += w1 * Four::load (l + i + 4);
            r0 += w0 * Four::load (r + i);
            r1 += w1 * Four::load (r + i + 4);
        }
        transpose (l0, r0, l1, r1);
        const Four sum = l0 + r0 + l1 + r1;
        return sum + lastHalves (l0, l0) + lastHalves (r0, r0) + lastHalves (l1, l1) + lastHalves (r1, r1);
    }

    static constexpr int taps = 32, reach = taps / 2 + 1;

    /** For reading many samples in a row that lie as far apart as they were recorded: the same part of the way from one to
        the next, every time. */
    class Row
    {
    public:
        Row (const SoundMemory& m, double place, int filter) noexcept : memory (m)
        {
            first = (std::int64_t) place;
            first -= (double) first > place ? 1 : 0;
            const float phase = (float) (place - (double) first) * (float) phases;
            const int step = (int) phase;
            const Four part (phase - (float) step);
            const float* a = kernels().data() + (size_t) ((filter * (phases + 1) + step) * taps);
            for (int i = 0; i < taps; i += 4)
                (Four::load (a + i) + part * (Four::load (a + taps + i) - Four::load (a + i))).store (weights.data() + i);
            first -= taps / 2 - 1;
            same = first >= m.apart || m.apart == 0;
        }

        /** The sample `k` after the first. */
        Four operator[] (std::int64_t k) const noexcept
        {
            Four l = side (memory.run (0, first + k)), r = same ? l : side (memory.run (1, first + k)), none, nor;
            transpose (l, r, none, nor);
            return l + r + (none + nor);
        }

    private:
        Four side (const float* x) const noexcept
        {
            Four a, b, c, d;
            for (int i = 0; i < taps; i += 16)
            {
                const float* w = weights.data() + i;
                a += Four::load (w) * Four::load (x + i);
                b += Four::load (w + 4) * Four::load (x + i + 4);
                c += Four::load (w + 8) * Four::load (x + i + 8);
                d += Four::load (w + 12) * Four::load (x + i + 12);
            }
            return (a + b) + (c + d);
        }

        const SoundMemory& memory;
        std::int64_t first = 0;
        bool same = false; // left and right
        std::array<float, taps> weights;
    };

private:
    static constexpr int phases = 128, stepsPerOctave = 4, numFilters = 2 * stepsPerOctave + 1; // up to four times as fast

    /** Windowed sincs: for every filter, one for each of `phases` places between two samples. */
    static const std::vector<float>& kernels()
    {
        static const std::vector<float> all = []
        {
            auto bessel = [] (double x)
            {
                double sum = 1.0, term = 1.0;
                for (int k = 1; k < 30; ++k)
                {
                    term *= (0.5 * x / k) * (0.5 * x / k);
                    sum += term;
                }
                return sum;
            };
            std::vector<float> k;
            k.reserve ((size_t) (numFilters * (phases + 1) * taps));
            for (int f = 0; f < numFilters; ++f)
            {
                const double cut = std::exp2 (-(double) f / stepsPerOctave);
                for (int p = 0; p <= phases; ++p)
                {
                    std::array<double, taps> w;
                    double sum = 0.0;
                    for (int i = 0; i < taps; ++i)
                    {
                        const double x = i - (taps / 2 - 1) - (double) p / phases;
                        const double y = juce::MathConstants<double>::pi * x * cut, edge = x / (0.5 * taps);
                        w[(size_t) i] = std::abs (edge) >= 1.0 ? 0.0 : (std::abs (y) < 1.0e-9 ? 1.0 : std::sin (y) / y) * bessel (7.0 * std::sqrt (1.0 - edge * edge));
                        sum += w[(size_t) i];
                    }
                    for (double v : w)
                        k.push_back ((float) (v / sum));
                }
            }
            return k;
        }();
        return all;
    }

    std::array<std::vector<float>, 2> sides;
    std::int64_t written = 0;
    std::int64_t apart = 0; // up to here left and right may differ
    std::int64_t mask = 0;
};

} // namespace afax::dsp
