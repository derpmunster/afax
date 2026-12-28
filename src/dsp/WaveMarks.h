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
        double moved = 0.0;   // how far the marks up to this one have slid along the waves, to where those are quiet
        float slide = 0.0f;   // the part of `period` that is such a slide, and not the note
    };
    static constexpr float lowestHz = 40.0f, highestHz = 1100.0f;

    /** One search: what was heard around `centre`. They come 250 times a second. */
    struct Find
    {
        double centre = 0.0;
        float period = 0.0f, clarity = 0.0f, hiss = 0.0f;
        float power = 0.0f; // of the sound since the search before
        bool isNote() const noexcept { return period > 0.0f && clarity > (hiss > 0.4f ? 0.75f : 0.5f); }
    };
    static constexpr double secondsBetweenFinds = 0.004;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        every = std::max (1, juce::roundToInt (sampleRate / 8000.0));
        due.set (every);
        rate = sr / (float) every;
        soften.setup (false, sampleRate, 1400.0f, 6);
        rumble.setup (true, sampleRate, 30.0f, 2);
        hiss.setup (true, sampleRate, 4000.0f, 2);
        shortest = std::max (3, (int) (rate / highestHz));
        longest = std::min (maxShift, (int) std::ceil (rate / lowestHz));
        piece.assign ((size_t) (every * (2 * maxShift + 20) + 64), 0.0f);
        reset();
    }

    void release() { piece = {}; }

    /** Hears a find again once it is known how the voice went on. A rough voice comes again after half a wave or after two
        of them almost as well as after one; the way through all of that which jumps the least is the one that was sung.
        So the finds of the last moment may still change with every new one. */
    void setLooksBack (bool on) noexcept { looksBack = on; }

    /** Looks for notes between these two only: who knows the singer hears fewer wrong octaves, and sooner. */
    void setRange (float lowHz, float highHz) noexcept
    {
        shortest = std::max (3, (int) (rate / std::min (highestHz, highHz)));
        longest = std::min (maxShift, (int) std::ceil (rate / std::max (lowestHz, lowHz)));
    }

    void reset() noexcept
    {
        soften.reset();
        rumble.reset();
        hiss.reset();
        due.reset();
        past = {};
        finds = {};
        ways = {};
        usual = loudest = 0.0f;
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
        if (! due (place))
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

    /** `n` samples of silence from `place` on, that nobody listens to: there is no note in them. */
    void rest (std::int64_t place, int n) noexcept
    {
        for (; n > 0; --n, ++place)
            if (due (place) && ++untilSearch >= hop)
            {
                untilSearch = 0;
                lastPeriod = 0.0f;
                finds[(size_t) (found++ % (std::int64_t) finds.size())] = { (double) place };
                if (looksBack)
                    goOn ({}, 1, (double) place);
            }
    }

    /** Places marks up to `place` as far as the sound that has come in allows. */
    void reach (const SoundMemory& sound, double place) noexcept
    {
        while (newest().place < place)
            if (! step (sound))
                return;
    }

    std::int64_t numFinds() const noexcept { return found; }
    const Find& getFind (std::int64_t k) const noexcept { return finds[(size_t) (k % (std::int64_t) finds.size())]; }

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

    /** The note in the sound so far. */
    void search (double place) noexcept
    {
        std::array<float, size + Slide::steps> s {};
        std::array<float, size + 1> energy;
        energy[0] = 0.0f;
        const int n = 2 * longest + 4;
        for (int i = 0, at = head; i < n; ++i) // newest first
        {
            s[(size_t) i] = past[(size_t) at];
            energy[(size_t) i + 1] = energy[(size_t) i] + s[(size_t) i] * s[(size_t) i];
            at = at == 0 ? size - 1 : at - 1;
        }
        std::array<float, maxShift + 3> match {};
        const int least = juce::roundToInt (0.004f * rate); // compare a whole wave, but at least 4 ms
        for (int first = shortest - 1; first <= longest + 1; first += Slide::steps)
        {
            const int together = std::max (first, least);
            const Slide slide (s.data(), s.data() + first, together);
            for (int shift = first; shift < std::min (first + Slide::steps, longest + 2); ++shift)
            {
                const int w = std::max (shift, least);
                float cross = slide.cross[(size_t) (shift - first)];
                for (int i = together; i < w; ++i)
                    cross += s[(size_t) i] * s[(size_t) (i + shift)];
                match[(size_t) shift] = 2.0f * cross / (energy[(size_t) w] + energy[(size_t) (w + shift)] - energy[(size_t) shift] + 1.0e-9f);
            }
        }
        auto peak = [&] (int k) { return match[(size_t) k] > 0.0f && match[(size_t) k] >= match[(size_t) k - 1] && match[(size_t) k] >= match[(size_t) k + 1]; };
        if (looksBack)
        {
            Find heard;
            heard.hiss = hissSum / (sum + 1.0e-12f);
            heard.power = sum / (float) (hop * every);
            finds[(size_t) (found++ % (std::int64_t) finds.size())] = heard;
            loudest = std::max (0.9995f * loudest, heard.power);
            const float below = 10.0f * std::log10 ((loudest + 1.0e-12f) / (heard.power + 1.0e-12f));
            const float doubt = juce::jlimit (0.0f, 0.4f, 0.015f * (below - 32.0f)) + (heard.hiss > 0.4f ? 0.25f : 0.0f);
            std::array<Way, maxWays> all {};
            size_t n = 1;
            for (int k = shortest; k <= longest; ++k)
                if (peak (k) && match[(size_t) k] > 0.3f)
                {
                    Way w;
                    const float shift = (float) k + peakBetween (match[(size_t) k - 1], match[(size_t) k], match[(size_t) k + 1]);
                    w.period = shift * (float) every;
                    w.clarity = match[(size_t) k];
                    w.centre = place - 0.5 * (double) ((float) std::max (k, least) + shift) * every;
                    w.cost = 1.0f - w.clarity + 2.0f * std::max (0.0f, 0.5f - w.clarity) + 0.1f * std::log2 (shift / (float) shortest) + doubt;
                    if (usual > 0.0f)
                        w.cost += 0.12f * std::max (0.0f, std::abs (std::log2 (w.period / usual)) - 0.7f);
                    size_t to = n;
                    if (n == all.size()) // no room: the worst one goes
                        to = (size_t) (std::max_element (all.begin() + 1, all.end(), [] (const Way& a, const Way& b) { return a.cost < b.cost; }) - all.begin());
                    else
                        ++n;
                    if (to == n - 1 || all[to].cost > w.cost)
                        all[to] = w;
                }
            goOn (all, n, place);
            return;
        }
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
        f.power = sum / (float) (hop * every);
        if (chosen > 0)
        {
            const float shift = (float) chosen + peakBetween (match[(size_t) chosen - 1], match[(size_t) chosen], match[(size_t) chosen + 1]);
            f.period = shift * (float) every;
            f.clarity = match[(size_t) chosen];
            f.centre = place - 0.5 * (double) ((float) std::max (chosen, least) + shift) * every;
        }
        lastPeriod = f.clarity > 0.6f ? f.period / (float) every : 0.0f;
        finds[(size_t) (found++ % (std::int64_t) finds.size())] = f;
    }

    /** One way to hear a find: as a note of this period or, the first one, as no note. */
    struct Way
    {
        double centre = 0.0;
        float period = 0.0f, clarity = 0.0f;
        float cost = 0.0f; // of the best way here
        size_t from = 0;
    };
    static constexpr size_t maxWays = 7;
    struct Ways
    {
        std::array<Way, maxWays> all {};
        size_t n = 1, chosen = 0;
    };
    Ways& waysOf (std::int64_t k) noexcept { return ways[(size_t) (k % (std::int64_t) ways.size())]; }

    /** The newest find can be heard in these `n` ways. Says how it and the ones before were meant. */
    void goOn (std::array<Way, maxWays> all, size_t n, double place) noexcept
    {
        const std::int64_t newest = found - 1;
        all[0].centre = place;
        all[0].cost = 0.95f;
        if (newest > 0)
        {
            const auto& before = waysOf (newest - 1);
            for (size_t j = 0; j < n; ++j)
            {
                auto& w = all[j];
                float least = 1.0e9f;
                for (size_t i = 0; i < before.n; ++i)
                {
                    const auto& b = before.all[i];
                    float change = 0.0f;
                    if ((i == 0) != (j == 0))
                        change = 0.35f; // a voice doesn't come and go all the time
                    else if (j > 0)
                        if (const float far = std::abs (std::log2 (w.period / b.period)); far > 0.05f)
                            change = 0.25f + 0.6f * std::min (1.2f, far);
                    if (b.cost + change < least)
                    {
                        least = b.cost + change;
                        w.from = i;
                    }
                }
                w.cost += least;
            }
        }
        const auto best = (size_t) (std::min_element (all.begin(), all.begin() + (std::ptrdiff_t) n, [] (const Way& a, const Way& b) { return a.cost < b.cost; }) - all.begin());
        const float least = all[best].cost;
        for (auto& w : all)
            w.cost -= least;
        waysOf (newest) = { all, n, maxWays };
        size_t way = best;
        for (std::int64_t k = newest; k > newest - (std::int64_t) ways.size() && k >= 0; --k)
        {
            auto& w = waysOf (k);
            if (w.chosen == way)
                break; // from here on back nothing is new
            w.chosen = way;
            auto& f = finds[(size_t) (k % (std::int64_t) finds.size())];
            f.period = w.all[way].period;
            f.clarity = w.all[way].clarity;
            f.centre = w.all[way].centre;
            way = w.all[way].from;
        }
        if (newest >= 25) // where the voice usually is
            if (const auto& f = finds[(size_t) ((newest - 25) % (std::int64_t) finds.size())]; f.period > 0.0f && f.clarity > 0.8f)
                usual = usual > 0.0f ? usual * std::pow (f.period / usual, 0.004f) : f.period;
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
        const bool note = looksBack ? guess.period > 0.0f : guess.period > 0.0f && guess.clarity > (inNote ? 0.45f : 0.55f) + (guess.hiss > 0.4f ? 0.25f : 0.0f);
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
        const double slide = ! note ? 0.0 : inNote ? juce::jlimit (-0.01 * period, 0.01 * period, 0.08 * off) : off; // a wave is cut where it is quiet
        next.place += slide;
        next.moved = from.moved + slide;
        from.slide = (float) slide;
        next.period = (float) period;
        from.period = (float) (next.place - from.place);
        inNote = note;
        marks[(size_t) (count % (std::int64_t) marks.size())] = next;
        ++count;
        return true;
    }

    /** How much later the sound around `place` comes again, looking close to `guess`. */
    float bestFit (const SoundMemory& sound, double place, float guess) noexcept
    {
        const int half = std::max (8, (int) (0.5f * guess)), stride = guess > 300.0f ? 2 : 1;
        const int low = std::max (2, (int) (guess * 0.96f) - 1), high = (int) std::ceil (guess * 1.04f) + 1, n = 2 * half / stride;
        float* wave = piece.data();
        sound.mono ((std::int64_t) std::llround (place) - half, 2 * half + high, wave);
        float one = 1.0e-9f;
        for (int i = 0; i < n; ++i)
            one += wave[i * stride] * wave[i * stride];
        std::array<float, 3> around {}; // the match before, at and after the best shift
        float before = 0.0f, best = -2.0f;
        int at = 0;
        for (int first = low; first <= high; first += Slide::steps)
        {
            const Slide slide (wave, wave + first, n, stride);
            for (int shift = first; shift < std::min (first + Slide::steps, high + 1); ++shift)
            {
                const auto k = (size_t) (shift - first);
                const float m = 2.0f * slide.cross[k] / (one + slide.own[k]);
                if (m > best)
                {
                    best = m;
                    at = shift;
                    around = { before, m, m };
                }
                else if (shift == at + 1)
                    around[2] = m;
                before = m;
            }
        }
        return at == low || at == high ? guess : (float) at + peakBetween (around[0], around[1], around[2]);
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
    Every due;
    int every = 6, shortest = 8, longest = 133;
    CutFilter soften, rumble, hiss;
    std::array<float, size> past {};
    std::vector<float> piece; // for bestFit: the wave and the one after it
    int head = 0, untilSearch = 0;
    float sum = 0.0f, hissSum = 0.0f, lastPeriod = 0.0f;
    std::array<Find, 128> finds {};
    std::int64_t found = 0;
    std::array<Ways, 128> ways {};
    float usual = 0.0f, loudest = 0.0f; // the period the voice mostly has, and its power
    bool looksBack = false;
    std::array<Mark, 1024> marks {};
    std::int64_t count = 1;
    bool inNote = false;
};

} // namespace afax::dsp
