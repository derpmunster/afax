#pragma once

#include "SoundMemory.h"

namespace afax::dsp
{

/** Finds where drum hits start, to about a third of a millisecond, a few milliseconds after they
    happened. Lows and highs are watched apart, so a kick under ringing cymbals counts too. */
class HitFinder
{
public:
    /** Where a hit began, and how loud its lows got within `heard` after that (dB). */
    struct Hit { double place = -1.0e9; float lows = -90.0f; };
    static constexpr double heard = 0.020; // seconds

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        every = std::max (8, juce::roundToInt (sampleRate / 3000.0));
        due.set (every);
        lows.setup (false, sampleRate, 180.0f, 2);
        highs.setup (true, sampleRate, 1500.0f, 2);
        reset();
    }

    void reset() noexcept
    {
        lows.reset();
        highs.reset();
        due.reset();
        sums = {};
        for (auto& p : past)
            p.fill (-90.0f);
        loudest = -90.0f;
        steps = 0;
        hits = {};
        count = 0;
    }

    /** How far the level has to jump. Drums: 6 dB, so soft notes count too. In chords the tones beat
        against each other and jump by that much on their own: 9 dB. */
    void setJump (float decibels) noexcept { jump = decibels; }

    void listen (float x, std::int64_t place) noexcept
    {
        const float l = lows.process (x, 0), h = highs.process (x, 0);
        sums[0] += l * l;
        sums[1] += h * h;
        if (! due (place + 1))
            return;

        float rise = 0.0f, level = -90.0f;
        for (size_t b = 0; b < 2; ++b)
        {
            const float now = 10.0f * std::log10 (sums[b] / (float) every + 1.0e-9f);
            sums[b] = 0.0f;
            // Compared with the loudest it has been between 1 and 18 ms ago, a longer look for lows, whose waves are long.
            float before = -90.0f;
            for (int k = 3; k < (b == 0 ? memory : memory / 2); ++k)
                before = std::max (before, past[b][(size_t) ((steps - k + memory * 4) % memory)]);
            past[b][(size_t) (steps % memory)] = now;
            level = std::max (level, now);
            if (now > loudest - 36.0f)
                rise = std::max (rise, now - before);
        }
        const float low = past[0][(size_t) (steps % memory)];
        steps = steps + 1 == memory * 1000000 ? 0 : steps + 1;
        forget (level);
        const double here = (double) (place + 1 - 2 * every);
        if (rise > jump && here - newest().place > 0.035 * sr)
        {
            hits[(size_t) (count % (std::int64_t) hits.size())] = { here };
            ++count;
        }
        if (here - newest().place < heard * sr)
        {
            auto& hit = hits[(size_t) ((count - 1) % (std::int64_t) hits.size())];
            hit.lows = std::max (hit.lows, low);
        }
    }

    /** `n` samples of silence from `place` on, that nobody listens to: no hits in them. */
    void rest (std::int64_t place, int n) noexcept
    {
        for (; n > 0; --n)
            if (due (++place))
                forget (-90.0f);
    }

    std::int64_t numHits() const noexcept { return count; }
    const Hit& get (std::int64_t k) const noexcept { return hits[(size_t) (k % (std::int64_t) hits.size())]; }
    const Hit& newest() const noexcept
    {
        static const Hit none;
        return count > 0 ? get (count - 1) : none;
    }
    static constexpr int kept = 32;

private:
    void forget (float level) noexcept { loudest = std::max (level, loudest - 12.0f * (float) every / sr); }

    static constexpr int memory = 54; // 18 ms
    float sr = 48000.0f, loudest = -90.0f, jump = 6.0f;
    int every = 16, steps = 0;
    Every due;
    CutFilter lows, highs;
    std::array<float, 2> sums {};
    std::array<std::array<float, memory>, 2> past {};
    std::array<Hit, kept> hits {};
    std::int64_t count = 0;
};

} // namespace afax::dsp
