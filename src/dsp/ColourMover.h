#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** Moves the colour of a sound up or down, that is which parts of the spectrum are strong, while its
    notes stay where they are. A row of filters listens to the sound before anything was done to it. A
    row of bells on what comes out then puts the strong and the weak parts where they belong.

    Between and below its notes a sound has next to nothing. There the colour goes on from the notes
    beside it with a gentle slope, so a note that is moved to such a place is not turned down. */
class ColourMover
{
public:
    static constexpr int bands = 16; // half an octave apart, from 80 Hz to 14.5 kHz

    /** `seconds`: how far back it remembers the colour. */
    void prepare (double sampleRate, double seconds)
    {
        sr = sampleRate;
        heard.assign ((size_t) (seconds * sr / frame) + 1, {});
        const float q = 1.9f;
        for (int b = 0; b < bands; ++b)
        {
            const float g = std::tan (pi * std::min (centre (b), 0.45f * (float) sr) / (float) sr), k = 1.0f / 2.2f;
            warp[(size_t) b] = g;
            ears.a1[(size_t) b] = 1.0f / (1.0f + g * (g + k));
            ears.a2[(size_t) b] = g * ears.a1[(size_t) b];
            ears.a3[(size_t) b] = g * ears.a2[(size_t) b];
            ears.k = k;
        }
        damp = 1.0f / q;

        // Bells that lie this close help each other along. The table says how much each has to do on its own.
        std::array<std::array<double, 2 * bands>, bands> m {};
        for (int j = 0; j < bands; ++j)
        {
            Svf bell;
            bell.setup (Svf::Type::bell, sr, centre (j), q, 6.0f);
            for (int i = 0; i < bands; ++i)
                m[(size_t) i][(size_t) j] = gainToDb (bell.magnitude (sr, centre (i))) / 6.0;
            m[(size_t) j][(size_t) (bands + j)] = 1.0;
        }
        // At a low sample rate several bands would lie on the same place, just below half of it. One of them does
        // the work, and the table leaves the others out. With them it would have no solution.
        int used = bands;
        while (used > 1 && centre (used - 2) > 0.49f * (float) sr)
            --used;
        for (int i = 0; i < bands; ++i)
            for (int j = 0; j < bands; ++j)
                if (i >= used || j >= used)
                    m[(size_t) i][(size_t) j] = i == j ? 1.0 : 0.0;
        for (size_t c = 0; c < bands; ++c)
        {
            const double one = 1.0 / m[c][c];
            for (auto& x : m[c])
                x *= one;
            for (size_t r = 0; r < bands; ++r)
                if (const double much = m[r][c]; r != c)
                    for (size_t k = 0; k < 2 * bands; ++k)
                        m[r][k] -= much * m[c][k];
        }
        for (size_t i = 0; i < bands; ++i)
            for (size_t j = 0; j < bands; ++j)
                alone[i][j] = (int) i < used ? (float) m[i][(size_t) bands + j] : 0.0f;

        fall = 1.0f - std::exp (-(float) frame / (0.060f * (float) sr));
        glide = 1.0f - std::exp (-(float) frame / (0.003f * (float) sr));
        reset();
    }

    void reset() noexcept
    {
        out = 0;
        forget();
        flatten();
    }

    /** The sound that comes in starts anew. What plays keeps its colour for the moment. */
    void forget() noexcept
    {
        ears.states = {};
        sums = {};
        smooth = {};
        written = -1;
    }

    void release() { heard = {}; }

    /** `n` samples of silence, in and out: it has no colour. */
    void rest (int n) noexcept { out += n; }

    /** The sound as it comes in, sample number `place`. With `keep` off, what it remembers stays. */
    void listen (float mono, std::int64_t place, bool keep) noexcept
    {
        ears.process (mono, sums);
        if ((place + 1) % frame != 0)
            return;
        if (! keep)
            return;
        const std::int64_t number = place / frame, size = (std::int64_t) heard.size();
        if (written >= 0) // nothing was kept for a while: the colour stayed as it was
            for (auto k = std::max (written + 1, number - size + 1); k < number; ++k)
                heard[(size_t) (k % size)] = heard[(size_t) (written % size)];
        written = number;
        auto& now = heard[(size_t) (written % size)];
        for (size_t b = 0; b < bands; ++b)
        {
            const float power = sums[b] / (float) frame;
            smooth[b] += (power > smooth[b] ? 1.0f : fall) * (power - smooth[b]);
            sums[b] = 0.0f;
            now[b] = 10.0f * std::log10 (smooth[b] + 1.0e-9f);
        }
        for (size_t b = bands - 1; b > 0; --b)
            now[b - 1] = std::max (now[b - 1], now[b] - 1.5f);
        for (size_t b = 1; b < bands; ++b)
            now[b] = std::max (now[b], now[b - 1] - 18.0f);
    }

    /** The sound as it comes out; it came in as sample number `place`. Its colour lies `is` semitones
        higher than it did and should lie `wanted` semitones higher. */
    void process (float* left, float* right, int n, double place, float is, float wanted) noexcept
    {
        float* const both[] { left, right };
        const LeftRight sound (both, 2);
        for (int i = 0; i < n;)
        {
            if (out % frame == 0)
                aim (place + i, is, wanted);
            const int end = std::min (n, i + step - (int) (out % step));
            if (! flat)
            {
                if (out % step == 0)
                    tune ((float) (out % frame + step) / (float) frame);
                for (int k = i; k < end; ++k)
                    sound.set (k, bells.process (sound[k]));
            }
            out += end - i;
            i = end;
        }
    }

private:
    static constexpr int frame = 64, step = 8;

    static float centre (int b) noexcept { return 80.0f * std::exp2 (0.5f * (float) b); }

    void flatten() noexcept
    {
        flat = true;
        gains = {};
        from = {};
        to = {};
        bells.states = {};
    }

    /** How strong the band `x` was, also between two of them. */
    static float at (const std::array<float, bands>& f, float x) noexcept
    {
        x = juce::jlimit (0.0f, (float) (bands - 1), x);
        const auto k = std::min ((int) x, bands - 2);
        const float part = x - (float) k;
        return f[(size_t) k] + part * (f[(size_t) k + 1] - f[(size_t) k]);
    }

    /** How loud each band should be a frame from now. */
    void aim (double place, float is, float wanted) noexcept
    {
        std::array<float, bands> goal {};
        bool any = false;
        // A little early, so an attack finds its colour ready.
        const auto number = std::min ((std::int64_t) std::floor (place / frame) + 3, written);
        if (std::abs (is - wanted) > 0.005f && number >= 0 && number > written - (std::int64_t) heard.size())
        {
            const auto& f = heard[(size_t) (number % (std::int64_t) heard.size())];
            for (int b = 0; b < bands; ++b)
                goal[(size_t) b] = juce::jlimit (-18.0f, 18.0f, at (f, (float) b - wanted / 6.0f) - at (f, (float) b - is / 6.0f));
        }
        for (size_t b = 0; b < bands; ++b)
        {
            gains[b] += glide * (goal[b] - gains[b]);
            any = any || std::abs (gains[b]) > 0.001f || std::abs (goal[b]) > 0.001f;
        }
        if (! any)
        {
            if (! flat)
                flatten();
            return;
        }
        flat = false;
        from = to;
        for (size_t i = 0; i < bands; ++i)
        {
            float g = 0.0f;
            for (size_t j = 0; j < bands; ++j)
                g += alone[i][j] * gains[j];
            to[i] = juce::jlimit (-24.0f, 24.0f, g);
        }
    }

    void tune (float part) noexcept
    {
        for (size_t b = 0; b < bands; b += 4)
        {
            const Four start = Four::load (&from[b]), a = expOf ((start + part * (Four::load (&to[b]) - start)) * 0.057564627f); // 10^(dB / 40)
            const Four g = Four::load (&warp[b]), k = damp / a;
            const Four a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1;
            a1.store (&bells.a1[b]);
            a2.store (&bells.a2[b]);
            (g * a2).store (&bells.a3[b]);
            (k * (a * a - 1.0f)).store (&bells.m1[b]);
        }
    }

    using Row = std::array<float, bands>;

    /** One bell after the other, left and right at once. */
    struct Bells
    {
        Row a1 {}, a2 {}, a3 {}, m1 {};
        std::array<std::array<Four, 2>, bands> states {};

        Four process (Four x) noexcept
        {
            for (size_t b = 0; b < bands; ++b)
            {
                auto& [s0, s1] = states[b];
                const Four v3 = x - s1, v1 = a1[b] * s0 + a2[b] * v3, v2 = s1 + a2[b] * s0 + a3[b] * v3;
                s0 = 2.0f * v1 - s0;
                s1 = 2.0f * v2 - s1;
                x += m1[b] * v1;
            }
            return x;
        }
    };

    /** All the band-pass filters side by side, each twice in a row, adding up what gets through. */
    struct Ears
    {
        Row a1 {}, a2 {}, a3 {};
        std::array<std::array<Four, 4>, bands / 4> states {};
        float k = 0.5f;

        void process (float x, Row& power) noexcept
        {
            for (size_t b = 0; b < bands; b += 4)
            {
                const Four c1 = Four::load (&a1[b]), c2 = Four::load (&a2[b]), c3 = Four::load (&a3[b]);
                auto& s = states[b / 4];
                Four y (x);
                for (size_t twice = 0; twice < 4; twice += 2)
                {
                    auto &s0 = s[twice], &s1 = s[twice + 1];
                    const Four v3 = y - s1, v1 = c1 * s0 + c2 * v3, v2 = s1 + c2 * s0 + c3 * v3;
                    s0 = 2.0f * v1 - s0;
                    s1 = 2.0f * v2 - s1;
                    y = k * v1;
                }
                (Four::load (&power[b]) + y * y).store (&power[b]);
            }
        }
    };

    double sr = 48000.0;
    Ears ears;
    std::array<float, bands> sums {}, smooth {}, warp {}, gains {}, from {}, to {};
    std::vector<std::array<float, bands>> heard; // dB, frame by frame
    std::array<std::array<float, bands>, bands> alone {};
    Bells bells;
    float damp = 0.5f, fall = 0.02f, glide = 0.4f;
    std::int64_t out = 0, written = -1;
    bool flat = true;
};

} // namespace afax::dsp
