#pragma once

#include "SoundMemory.h"

namespace afax::dsp
{

/** Follows a voice, or anything that plays one note at a time, wave by wave: where each wave of
    the note is and how long it takes. Between notes (breath, S sounds, noise) the marks lie a few
    milliseconds apart and carry no note.

    The note is searched about 250 times a second by sliding the sound along itself. Each mark is
    then placed where one wave fits the wave before it best, at the full sample rate, so waves
    that are taken apart at the marks fit together again. */
class WaveMarks
{
public:
    struct Mark
    {
        double place = 0.0;   // in the SoundMemory
        float period = 0.0f;  // samples to the next mark
        bool note = false;
        float level = 0.0f;   // RMS of the wave
    };
    static constexpr float lowestHz = 40.0f, highestHz = 1100.0f;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        every = std::max (1, juce::roundToInt (sampleRate / 8000.0));
        rate = sr / (float) every;
        soften.setup (false, sampleRate, 1400.0f, 6);
        rumble.setup (true, sampleRate, 30.0f, 2);
        hiss.setup (true, sampleRate, 4000.0f, 2);
        shortest = std::max (3, (int) (rate / highestHz));
        longest = std::min (maxShift, (int) std::ceil (rate / lowestHz));
        reset();
    }

    void reset() noexcept
    {
        soften.reset();
        rumble.reset();
        hiss.reset();
        past = {};
        finds = {};
        marks = {};
        head = untilSearch = 0;
        found = 0;
        count = 1; // the first mark is at the very start
        sum = hissSum = 0.0f;
        lastPeriod = 0.0f;
        inNote = false;
    }

    /** Listens to one more sample; `place` is where it lies in the memory. */
    void listen (float x, std::int64_t place) noexcept
    {
        const float low = soften.process (rumble.process (x, 0), 0), high = hiss.process (x, 0);
        sum += x * x;
        hissSum += high * high;
        if (place % every != 0)
            return;
        head = (head + 1) % size;
        past[(size_t) head] = low;
        if (++untilSearch >= hop)
        {
            untilSearch = 0;
            search ((double) place);
            sum = hissSum = 0.0f;
        }
    }

    /** Places marks up to `place` as far as the sound that has come in allows. */
    void reach (const SoundMemory& sound, double place) noexcept
    {
        while (newest().place < place)
            if (! step (sound))
                return;
    }

    const Mark& newest() const noexcept { return get (count - 1); }
    std::int64_t numMarks() const noexcept { return count; }
    const Mark& get (std::int64_t k) const noexcept { return marks[(size_t) (k % (std::int64_t) marks.size())]; }
    std::int64_t oldest() const noexcept { return std::max<std::int64_t> (0, count - (std::int64_t) marks.size() + 1); }

    /** What the mark after the newest will probably be: low notes are needed before they can be measured. */
    Mark expected (std::int64_t steps) const noexcept
    {
        auto m = newest();
        m.place += (double) steps * m.period;
        return m;
    }

    /** The number of the mark nearest to a place. */
    std::int64_t nearest (double place) const noexcept
    {
        std::int64_t k = count - 1;
        while (k > oldest() && get (k).place > place)
            --k;
        return k + 1 < count && get (k + 1).place - place < place - get (k).place ? k + 1 : k;
    }

private:
    static constexpr int maxShift = 225, size = 2 * maxShift + 16, hop = 32;
    struct Find { double centre = 0.0; float period = 0.0f, clarity = 0.0f, hiss = 0.0f; };

    /** The note in the sound so far. */
    void search (double place) noexcept
    {
        std::array<float, size> s;
        std::array<float, size + 1> energy;
        energy[0] = 0.0f;
        const int n = 2 * longest + 4;
        for (int i = 0; i < n; ++i) // newest first
        {
            s[(size_t) i] = past[(size_t) ((head - i + size) % size)];
            energy[(size_t) i + 1] = energy[(size_t) i] + s[(size_t) i] * s[(size_t) i];
        }
        std::array<float, maxShift + 3> match {};
        const int least = juce::roundToInt (0.004f * rate); // compare at least 4 ms
        for (int shift = shortest - 1; shift <= longest + 1; ++shift)
        {
            const int w = std::min (std::max (shift, least), n - shift);
            float cross = 0.0f;
            for (int i = 0; i < w; ++i)
                cross += s[(size_t) i] * s[(size_t) (i + shift)];
            match[(size_t) shift] = 2.0f * cross / (energy[(size_t) w] + energy[(size_t) (w + shift)] - energy[(size_t) shift] + 1.0e-9f);
        }
        auto peak = [&] (int k) { return match[(size_t) k] > 0.0f && match[(size_t) k] >= match[(size_t) k - 1] && match[(size_t) k] >= match[(size_t) k + 1]; };
        // Longer shifts match as well: they are whole multiples of the wave. The shortest good one is the
        // wave, unless a slightly longer one goes on where the last search left off.
        float best = 0.0f;
        for (int k = shortest; k <= longest; ++k)
            if (peak (k))
                best = std::max (best, match[(size_t) k]);
        int chosen = 0;
        for (int k = shortest; k <= longest && chosen == 0; ++k)
            if (peak (k))
            {
                const bool goesOn = lastPeriod > 0.0f && std::abs ((float) k / lastPeriod - 1.0f) < 0.12f;
                if (match[(size_t) k] > (goesOn ? 0.8f : 0.9f) * best)
                    chosen = k;
            }
        Find f;
        f.hiss = hissSum / (sum + 1.0e-12f);
        f.centre = place;
        if (chosen > 0)
        {
            const float a = match[(size_t) chosen - 1], b = match[(size_t) chosen], c = match[(size_t) chosen + 1], bend = a - 2.0f * b + c;
            const float shift = (float) chosen + (std::abs (bend) > 1.0e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / bend) : 0.0f);
            f.period = shift * (float) every;
            f.clarity = b;
            f.centre = place - 0.5 * (double) ((float) std::max (chosen, least) + shift) * every;
        }
        lastPeriod = f.clarity > 0.6f ? f.period / (float) every : 0.0f;
        finds[(size_t) (found++ % (std::int64_t) finds.size())] = f;
    }

    /** The note around a place. One search in between that hears another note than the two beside it is wrong. */
    Find findNear (double place) const noexcept
    {
        const std::int64_t last = found - 1, first = std::max<std::int64_t> (0, found - (std::int64_t) finds.size());
        std::int64_t best = std::max<std::int64_t> (0, last);
        double away = 1.0e12;
        for (std::int64_t k = last; k >= first; --k)
        {
            const double d = std::abs (finds[(size_t) (k % (std::int64_t) finds.size())].centre - place);
            if (d < away)
            {
                away = d;
                best = k;
            }
            else if (d > away + 0.05 * sr)
                break;
        }
        auto find = [this] (std::int64_t k) -> const Find& { return finds[(size_t) (k % (std::int64_t) finds.size())]; };
        Find f = find (best);
        if (best > first && best < last)
        {
            const float a = find (best - 1).period, b = find (best + 1).period;
            if (std::min ({ a, b, f.period }) > 0.0f)
                f.period = std::max (std::min (a, b), std::min (std::max (a, b), f.period));
        }
        return f;
    }

    /** One more mark. False while the sound for it has not come in yet. */
    bool step (const SoundMemory& sound) noexcept
    {
        auto& from = marks[(size_t) ((count - 1) % (std::int64_t) marks.size())];
        const float plain = 0.005f * sr;
        const auto ready = (double) (sound.now() - 2);
        const auto guess = findNear (from.place + 0.5 * (inNote ? from.period : plain));
        const bool note = guess.period > 0.0f && guess.clarity > (inNote ? 0.45f : 0.55f) + (guess.hiss > 0.4f ? 0.25f : 0.0f);
        double period = plain * (1.0f + 0.2f * randomAt (count)); // uneven, so breath doesn't get a pitch
        if (note)
        {
            if (from.place + 1.5 * guess.period + 0.05 * guess.period + 3.0 > ready)
                return false;
            period = bestFit (sound, from.place, guess.period);
        }
        else if (from.place + period + 0.5 * plain > ready)
            return false;

        Mark next;
        next.place = from.place + period;
        next.note = note;
        const float off = middle (sound, next.place, (float) period, next.level);
        if (note)
            next.place += inNote ? juce::jlimit (-0.01 * period, 0.01 * period, 0.08 * off) : off; // a wave is cut where it is quiet
        next.period = (float) period;
        from.period = (float) (next.place - from.place);
        inNote = note;
        marks[(size_t) (count % (std::int64_t) marks.size())] = next;
        ++count;
        return true;
    }

    /** How much later the sound around `place` comes again, looking close to `guess`. */
    float bestFit (const SoundMemory& sound, double place, float guess) const noexcept
    {
        const int half = std::max (8, (int) (0.5f * guess)), stride = guess > 300.0f ? 2 : 1;
        const int low = std::max (2, (int) (guess * 0.96f) - 1), high = (int) std::ceil (guess * 1.04f) + 1;
        const auto centre = (std::int64_t) std::llround (place);
        std::array<float, 3> around {}; // the match before, at and after the best shift
        float before = 0.0f, best = -2.0f;
        int at = 0;
        bool wantNext = false;
        for (int shift = low; shift <= high; ++shift)
        {
            float cross = 0.0f, one = 1.0e-9f, two = 1.0e-9f;
            for (int i = -half; i < half; i += stride)
            {
                const float a = sound.mono (centre + i), b = sound.mono (centre + i + shift);
                cross += a * b;
                one += a * a;
                two += b * b;
            }
            const float m = 2.0f * cross / (one + two);
            if (wantNext)
            {
                around[2] = m;
                wantNext = false;
            }
            if (m > best)
            {
                best = m;
                at = shift;
                around = { before, m, m };
                wantNext = true;
            }
            before = m;
        }
        if (at == low || at == high)
            return guess;
        const float bend = around[0] - 2.0f * around[1] + around[2];
        return (float) at + (std::abs (bend) > 1.0e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (around[0] - around[2]) / bend) : 0.0f);
    }

    /** How far the loudest part of a wave lies from `place`, going round and round one period. */
    float middle (const SoundMemory& sound, double place, float period, float& level) const noexcept
    {
        const int n = std::max (4, (int) period), start = -n / 2;
        const auto centre = (std::int64_t) std::llround (place);
        const auto turn = std::polar (1.0f, twoPi / (float) n);
        auto wave = std::polar (1.0f, twoPi * (float) start / (float) n);
        std::complex<float> where;
        float power = 0.0f;
        for (int i = start; i < start + n; ++i)
        {
            const std::int64_t p = std::min (centre + i, sound.now() - 1);
            const float x = sound.mono (p), e = x * x;
            where += e * wave;
            power += e;
            wave *= turn;
        }
        level = std::sqrt (power / (float) n);
        return std::arg (where) * (float) n / twoPi;
    }

    float sr = 48000.0f, rate = 8000.0f;
    int every = 6, shortest = 8, longest = 133;
    CutFilter soften, rumble, hiss;
    std::array<float, size> past {};
    int head = 0, untilSearch = 0;
    float sum = 0.0f, hissSum = 0.0f, lastPeriod = 0.0f;
    std::array<Find, 128> finds {};
    std::int64_t found = 0;
    std::array<Mark, 1024> marks {};
    std::int64_t count = 1;
    bool inNote = false;
};

} // namespace afax::dsp
