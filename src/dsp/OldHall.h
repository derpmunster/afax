#pragma once

#include "Space.h"

namespace afax::dsp
{

/** A digital hall the way the late 1970s made them (D130). Not a matrix of parallel lines like Kaivo's other spaces,
    but one long ring of four parts, about a second around. Each part is an all-pass whose length wanders, a delay,
    the losses, another wandering all-pass and another delay. Both sides are picked up at eight places along the ring.

    The movement is far deeper than in the other spaces: every trip bends the pitch a little differently, so the tail
    turns into a soft choir instead of ringing. `grain` is the arithmetic of the time: converters of few bits that
    follow the level in steps, a narrow bandwidth, and delays that move in small jumps, which leaves a halo of noise
    around the tail. */
class OldHall
{
public:
    struct Settings
    {
        std::array<float, 2> scale { 1.0f, 1.0f }; // the size being heard, and the one being faded to
        float rt60 = 2.0f, bassRt = 2.0f;          // seconds
        float damp = 1.0f, bassSplit = 0.03f;      // coefficients of one-pole filters
        float smooth = 0.75f, depth = 0.3f, grain = 0.5f;
        bool frozen = false;
    };
    using Sides = float[2][longestRun + 4];

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const auto room = [this] (const std::array<float, parts>& ms) { return (int) ((*std::max_element (ms.begin(), ms.end()) * maxScale + 2.0f * deepestMs) * 0.001 * sr) + longestRun + 8; };
        first.setMaxSamples (room (firstMs), parts);
        second.setMaxSamples (room (secondMs), parts);
        early.setMaxSamples (room (earlyMs), parts);
        late.setMaxSamples (room (lateMs), parts);
        depthNow.prepare (sr, 250.0f); // a slow glide: a quick one would be heard as a bend
        smoothNow.prepare (sr, 30.0f);
        grainNow.prepare (sr / longestRun, 40.0f);
        for (size_t k = 0; k < parts; ++k)
        {
            quickStep[k] = (float) (quickHz[k] / sr);
            slowStep[k] = (float) (slowHz[k] / sr);
        }
        heardIn.prepare (sr);
        heardOut.prepare (sr);
    }

    void release()
    {
        for (auto* line : { &first, &second, &early, &late })
            line->release();
    }

    void clear() noexcept
    {
        for (auto* line : { &first, &second, &early, &late })
            line->clear();
        bass = damped = {};
        quick = Four (0.0f, 0.31f, 0.58f, 0.83f);
        slow = Four (0.12f, 0.67f, 0.41f, 0.92f);
        bandIn.reset();
        bandOut.reset();
        heardIn.reset();
        heardOut.reset();
        fresh = true;
    }

    /** Once a block. */
    void set (const Settings& s) noexcept
    {
        now = s;
        if (std::exchange (fresh, false))
        {
            depthNow.snap (s.depth);
            smoothNow.snap (s.smooth);
            grainNow.snap (s.grain);
            useGrain();
        }
        const auto length = [this] (float ms, float scale) { return ms * 0.001f * (float) sr * std::min (scale, maxScale); };
        for (size_t v = 0; v < 2; ++v)
            for (size_t k = 0; k < parts; ++k)
            {
                firstLen[v][k] = length (firstMs[k], s.scale[v]);
                secondLen[v][k] = length (secondMs[k], s.scale[v]);
                earlyLen[v][k] = juce::roundToInt (length (earlyMs[k], s.scale[v]));
                lateLen[v][k] = juce::roundToInt (length (lateMs[k], s.scale[v]));
                const float trip = (firstLen[v][k] + secondLen[v][k] + (float) (earlyLen[v][k] + lateLen[v][k])) / (float) sr;
                high[v][k] = std::pow (10.0f, -3.0f * trip / s.rt60);
                low[v][k] = std::pow (10.0f, -3.0f * trip / s.bassRt);
            }
    }

    static float bandHz (float grain) noexcept { return 20000.0f * std::pow (0.5f, std::min (1.0f, 2.0f * grain)) * std::pow (0.7f, std::max (0.0f, 2.0f * grain - 1.0f)); }

    /** What the machine makes of a sound on its way in. */
    void takeIn (const Sides& x, Sides& out, int m) noexcept
    {
        if (! juce::exactlyEqual (grainNow.now, now.grain)) // once for a run
        {
            grainNow.next (now.grain);
            useGrain();
        }
        CutFilter::Both filter (bandIn);
        for (int i = 0; i < m; ++i)
            heardIn.process (filter.process (Four (x[0][i], x[1][i]))).store (out[0][i], out[1][i]);
    }

    /** `m` samples; for the first `fading` of them `fades` says how far the new size has come in. */
    void process (const Sides& in, Sides& out, int m, const float* fades, int fading) noexcept
    {
        const auto four = [] (const std::array<float, parts>& all) { return Four::load (all.data()); };
        float g1[runRoom], g2[runRoom];
        for (int i = 0; i < m; ++i)
        {
            const float smooth = smoothNow.next (now.smooth);
            g1[i] = 0.3f + 0.35f * smooth;
            g2[i] = 0.25f + 0.3f * smooth;
        }
        const Four firstNew = four (firstLen[1]), firstOld = four (firstLen[0]), secondNew = four (secondLen[1]), secondOld = four (secondLen[0]);
        const Four highNew = four (high[1]), highOld = four (high[0]), lowNew = four (low[1]), lowOld = four (low[0]);
        const Four quickBy = four (quickStep), slowBy = four (slowStep);
        const float jump = grainNow.now * std::sqrt (grainNow.now) * jumpSeconds * (float) sr;
        const auto placed = [jump, perJump = jump > 1.0e-4f ? 1.0f / jump : 0.0f] (Four d) { return perJump > 0.0f ? jump * toFour (nearest (d * perJump)) : d; };

        // Where the wandering all-passes are read, sample by sample.
        Four wanderFirst[runRoom], wanderSecond[runRoom];
        for (int i = 0; i < m; ++i)
        {
            const Four a = sineOfTurns (quick), b = sineOfTurns (slow);
            const float deep = depthNow.next (now.depth) * deepestMs * 0.001f * (float) sr;
            wanderFirst[i] = deep * (0.6f * a + 0.4f * b);
            wanderSecond[i] = deep * (0.6f * b - 0.4f * a);
            turn (quickBy, slowBy);
        }

        // The end of each part goes into the next one. `late` keeps it under the number of the part it goes to.
        Four x[runRoom];
        gather (late, lateLen, x, m, fades, fading);
        const Four signs (1.0f, 1.0f, 1.0f, -1.0f); // one turn of the sign on the way round: no pile of lows
        for (int i = 0; i < m; ++i)
        {
            const Four feed = now.frozen ? Four (0.0f) : 0.5f * Four (in[0][i], in[1][i], -in[0][i], in[1][i]);
            x[i] = max (min (signs * x[i] + feed, Four (headroom)), Four (-headroom));
        }
        allPass (first, x, m, g1, firstNew, firstOld, wanderFirst, placed, fades, fading);
        push (early, x, m);
        gather (early, earlyLen, x, m, fades, fading);

        for (int i = 0; i < m; ++i)
        {
            Four l = lowNew, h = highNew;
            if (i < fading)
            {
                l = lowOld + Four (fades[i]) * (lowNew - lowOld);
                h = highOld + Four (fades[i]) * (highNew - highOld);
            }
            const Four lowPart = OnePole::lowPass (x[i], bass, Four (now.bassSplit));
            x[i] = OnePole::lowPass (lowPart * l + (x[i] - lowPart) * h, damped, Four (now.damp));
        }
        allPass (second, x, m, g2, secondNew, secondOld, wanderSecond, placed, fades, fading);
        push (late, x, m, 1);

        for (int side = 0; side < 2; ++side)
            pickUp (side, out[side], m, fades, fading);
        for (auto* line : { &first, &second, &early, &late })
            line->advance (m);

        CutFilter::Both filter (bandOut);
        for (int i = 0; i < m; ++i)
            heardOut.process (filter.process (Four (out[0][i], out[1][i]))).store (out[0][i], out[1][i]);
    }

    /** The lengths go on wandering while nobody listens. */
    void rest (int n) noexcept
    {
        const Four quickBy = Four::load (quickStep.data()), slowBy = Four::load (slowStep.data());
        for (int i = 0; i < n; ++i)
        {
            depthNow.next (now.depth);
            smoothNow.next (now.smooth);
            turn (quickBy, slowBy);
        }
    }

private:
    void useGrain() noexcept
    {
        const float band = bandHz (grainNow.now);
        bandIn.setup (false, sr, band, 4);
        bandOut.setup (false, sr, band, 2);
        heardIn.set (grainNow.now);
        heardOut.set (grainNow.now);
    }

    static constexpr size_t parts = 4;
    static constexpr int runRoom = longestRun + 4;
    static constexpr float maxScale = 1.5f, deepestMs = 1.8f, headroom = 4.0f, pickUpGain = 1.7f;
    static constexpr float jumpSeconds = 12.2e-6f; // with all the grain: a quarter of a sample at 20 kHz
    static constexpr std::array<float, parts> firstMs { 22.7f, 29.3f, 25.1f, 33.7f }, earlyMs { 71.9f, 58.7f, 83.3f, 64.1f },
                                              secondMs { 53.3f, 67.9f, 46.1f, 59.9f }, lateMs { 61.3f, 79.1f, 55.7f, 73.3f };
    static constexpr std::array<double, parts> quickHz { 0.71, 0.89, 0.79, 1.03 }, slowHz { 0.23, 0.31, 0.27, 0.37 };

    void turn (Four quickBy, Four slowBy) noexcept
    {
        quick = turned (quick, quickBy);
        slow = turned (slow, slowBy);
    }

    template <typename Placed>
    static void allPass (DelayLine& line, Four* x, int m, const float* g, Four length, Four lengthWas, const Four* wander, const Placed& placed, const float* fades, int fading) noexcept
    {
        Four kept[runRoom];
        for (int i = 0; i < m; ++i)
        {
            Four d = line.readChannels (0, placed (length + wander[i]), i);
            if (i < fading)
            {
                const Four was = line.readChannels (0, placed (lengthWas + wander[i]), i);
                d = was + Four (fades[i]) * (d - was);
            }
            kept[i] = x[i] + Four (g[i]) * d;
            x[i] = d - Four (g[i]) * kept[i];
        }
        push (line, kept, m);
    }

    /** Writes four channels, each into the one `further` places on. */
    static void push (DelayLine& line, const Four* x, int m, int further = 0) noexcept
    {
        float one[parts][runRoom];
        for (int i = 0; i < m; i += 4)
        {
            Four a = x[i], b = x[i + 1], c = x[i + 2], d = x[i + 3];
            transpose (a, b, c, d);
            a.store (one[0] + i); b.store (one[1] + i); c.store (one[2] + i); d.store (one[3] + i);
        }
        for (int k = 0; k < (int) parts; ++k)
            line.push ((k + further) & 3, one[k], m);
    }

    using Lengths = std::array<std::array<int, parts>, 2>;
    /** The other way round, each channel with its own fixed delay. */
    static void gather (const DelayLine& line, const Lengths& lengths, Four* x, int m, const float* fades, int fading) noexcept
    {
        const auto read = [&line, m] (const std::array<int, parts>& length, Four* to)
        {
            const float* from[parts];
            for (int k = 0; k < (int) parts; ++k)
                from[k] = line.run (k, length[(size_t) k]);
            for (int i = 0; i < m; i += 4)
            {
                for (int k = 0; k < 4; ++k)
                    to[i + k] = Four::load (from[k] + i);
                transpose (to[i], to[i + 1], to[i + 2], to[i + 3]);
            }
        };
        read (lengths[1], x);
        if (fading > 0)
        {
            Four was[runRoom];
            read (lengths[0], was);
            for (int i = 0; i < fading; ++i)
                x[i] = was[i] + Four (fades[i]) * (x[i] - was[i]);
        }
    }

    struct PickUp { bool fromLate; int part; float at, gain; };
    /** Each side hears its own parts first and those of the other side later. */
    static constexpr PickUp pickUps[2][8] {
        { { false, 0, 0.07f, 1.0f }, { false, 2, 0.31f, -1.0f }, { true, 0, 0.55f, 1.0f }, { true, 2, 0.83f, 1.0f },
          { false, 1, 0.68f, -0.8f }, { true, 3, 0.42f, 0.8f }, { false, 3, 0.93f, 0.8f }, { true, 1, 0.21f, -0.8f } },
        { { false, 1, 0.09f, 1.0f }, { false, 3, 0.29f, 1.0f }, { true, 1, 0.61f, -1.0f }, { true, 3, 0.79f, 1.0f },
          { false, 0, 0.73f, 0.8f }, { true, 2, 0.38f, -0.8f }, { false, 2, 0.89f, 0.8f }, { true, 0, 0.17f, -0.8f } } };

    void pickUp (int side, float* out, int m, const float* fades, int fading) const noexcept
    {
        const auto sum = [this, side, m] (size_t v, float* to)
        {
            Four all[runRoom / 4 + 1];
            for (const auto& p : pickUps[side])
            {
                const auto part = (size_t) (p.fromLate ? (p.part + 1) & 3 : p.part); // see `late` in process()
                const float* from = (p.fromLate ? late : early).run ((int) part, (int) (p.at * (float) (p.fromLate ? lateLen : earlyLen)[v][part]));
                for (int i = 0; i < m; i += 4)
                    all[i / 4] += p.gain * pickUpGain * Four::load (from + i);
            }
            for (int i = 0; i < m; i += 4)
                all[i / 4].store (to + i);
        };
        sum (1, out);
        if (fading > 0)
        {
            float was[runRoom];
            sum (0, was);
            for (int i = 0; i < fading; ++i)
                out[i] = was[i] + fades[i] * (out[i] - was[i]);
        }
    }

    /** A converter with few bits and a gain in front of it that moves in steps of 6 dB, so that its noise follows
        the level. Silence stays silence. */
    class Converter
    {
    public:
        void prepare (double sampleRate) noexcept { fall = msToCoeff (60.0f, sampleRate); }
        void reset() noexcept { peak = {}; }
        void set (float grain) noexcept
        {
            on = grain > 0.0f;
            step = std::pow (2.0f, 4.0f * grain - 13.0f); // 14 bits, 12 in the middle, 10 at the end
        }
        Four process (Four x) noexcept
        {
            peak = max (abs (x), fall * peak);
            if (! on)
                return x;
            Four rest;
            const Four size = step * powerOfTwo (nearest (takePowerOfTwo (max (peak, Four (quietest)), rest) + 1.0f));
            return size * toFour (nearest (x / size));
        }

    private:
        static constexpr float quietest = 1.0f / 128.0f;
        Four peak;
        float fall = 0.999f, step = 1.0f;
        bool on = false;
    };

    double sr = 44100.0;
    Settings now;
    DelayLine first, second, early, late;
    std::array<std::array<float, parts>, 2> firstLen {}, secondLen {}, high {}, low {};
    Lengths earlyLen {}, lateLen {};
    std::array<float, parts> quickStep {}, slowStep {};
    Four quick, slow, bass, damped;
    Glide depthNow, smoothNow, grainNow;
    CutFilter bandIn, bandOut;
    Converter heardIn, heardOut;
    bool fresh = true;
};

} // namespace afax::dsp
