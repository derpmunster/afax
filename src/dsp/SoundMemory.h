#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** The last seconds of a stereo sound, to be read at any place and any speed. A place is a number
    of samples since the start, so it stays the same while new sound comes in.

    Read faster than it was recorded, a sound first loses what would end up above the highest
    frequency there is. Otherwise that would fold back down as a rough edge. */
class SoundMemory
{
public:
    /** What the sound does at one place. */
    struct Pair { float left = 0.0f, right = 0.0f; };

    void prepare (double sampleRate, double seconds)
    {
        std::int64_t size = 1;
        while (size < (std::int64_t) (sampleRate * seconds) + taps)
            size <<= 1;
        mask = size - 1;
        for (auto& side : sides)
            side.assign ((size_t) (size + taps), 0.0f); // the first few again behind the end, so every read is one piece
        written = 0;
        kernels(); // made here, not while the sound plays
    }

    void release() { sides = {}; }

    void clear() noexcept
    {
        for (auto& side : sides)
            std::fill (side.begin(), side.end(), 0.0f);
        written = 0;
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
    }

    /** The place the next sample will have. */
    std::int64_t now() const noexcept { return written; }

    float at (int side, std::int64_t place) const noexcept { return sides[(size_t) side][(size_t) (place & mask)]; }
    float mono (std::int64_t place) const noexcept { return 0.5f * (at (0, place) + at (1, place)); }

    /** The filter to use at a speed (1 = as recorded). */
    static int filterFor (double speed) noexcept
    {
        return speed <= 1.0001 ? 0 : juce::jlimit (1, numFilters - 1, (int) std::ceil (std::log2 (speed) * stepsPerOctave - 0.02));
    }

    /** Between two samples too. `place` must be at least `reach` samples old. */
    Pair read (double place, int filter) const noexcept
    {
        const auto whole = (std::int64_t) std::floor (place);
        const float phase = (float) (place - (double) whole) * (float) phases;
        const int step = (int) phase;
        const float part = phase - (float) step;
        const float* a = kernels().data() + (size_t) ((filter * (phases + 1) + step) * taps);
        const float* b = a + taps;
        const auto start = (size_t) ((whole - taps / 2 + 1) & mask);
        const float *l = sides[0].data() + start, *r = sides[1].data() + start;
        std::array<float, 8> suml {}, sumr {};
        for (size_t i = 0; i < (size_t) taps; i += 8)
            for (size_t k = 0; k < 8; ++k)
            {
                const float w = a[i + k] + part * (b[i + k] - a[i + k]);
                suml[k] += w * l[i + k];
                sumr[k] += w * r[i + k];
            }
        Pair out;
        for (size_t k = 0; k < 8; ++k)
        {
            out.left += suml[k];
            out.right += sumr[k];
        }
        return out;
    }

    static constexpr int taps = 32, reach = taps / 2 + 1;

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
    std::int64_t mask = 0;
};

} // namespace afax::dsp
