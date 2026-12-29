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

    /** With `lookBack` it hears a find again once it is known how the voice went on. A rough voice comes again after half a wave
        or after two of them almost as well as after one; the way through all of that which jumps the least is the one that was
        sung. So the finds of the last moment may still change with every new one. */
    void prepare (double sampleRate, bool lookBack = false)
    {
        looksBack = lookBack;
        sr = (float) sampleRate;
        every = std::max (1, juce::roundToInt (sampleRate / 8000.0));
        due.set (every);
        rate = sr / (float) every;
        soften.setup (false, looksBack ? (double) rate : sampleRate, 1400.0f, 6);
        rumble.setup (true, looksBack ? (double) rate : sampleRate, 30.0f, 2);
        if (looksBack)
            thin.setup (every);
        hiss.setup (true, sampleRate, 4000.0f, 2);
        shortest = std::max (3, (int) (rate / highestHz));
        longest = std::min (maxShift, (int) std::ceil (rate / lowestHz));
        piece.assign ((size_t) (every * (2 * maxShift + 20) + 64), 0.0f);
        reset();
    }

    void release() { piece = {}; }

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
        thin.reset();
        due.reset();
        past = {};
        finds = tidy = {};
        ways = {};
        usual = loudest = 0.0f;
        marks = {};
        head = untilSearch = 0;
        found = 0;
        count = 1; // the first mark is at the very start
        sum = hissSum = 0.0f;
        lastPeriod = 0.0f;
        inNote = false;
        waveLength = 0.0f;
    }

    /** Listens to one more sample; `place` is where it lies in the memory. */
    void listen (float x, std::int64_t place) noexcept
    {
        const float high = hiss.process (x, 0);
        sum += x * x;
        hissSum += high * high;
        float low = 0.0f;
        if (looksBack)
            thin.push (x);
        else
            low = soften.process (rumble.process (x, 0), 0);
        if (! due (place))
            return;
        if (looksBack) // the filters only need to run as often as the search looks
            low = soften.process (rumble.process (thin.get(), 0), 0);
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
    const Find& getFind (std::int64_t k) const noexcept { return (looksBack ? tidy : finds)[(size_t) (k % (std::int64_t) finds.size())]; }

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
    /** Takes out what is too high for every `n`th sample to show, without working on the ones in between. */
    class Thinner
    {
    public:
        void setup (int n)
        {
            length = (10 * n + 3) / 4 * 4;
            weights.resize ((size_t) length);
            float all = 0.0f;
            for (int i = 0; i < length; ++i) // a windowed sinc: whole up to 1.4 kHz, and nothing left of what would fold back there
            {
                const float x = ((float) i - 0.5f * (float) (length - 1)) / (float) n, edge = juce::MathConstants<float>::twoPi * ((float) i + 0.5f) / (float) length;
                const float sinc = std::abs (x) < 1.0e-6f ? 1.0f : std::sin (juce::MathConstants<float>::pi * x) / (juce::MathConstants<float>::pi * x);
                all += weights[(size_t) i] = sinc * (0.42f - 0.5f * std::cos (edge) + 0.08f * std::cos (2.0f * edge));
            }
            for (auto& w : weights)
                w /= all;
            line.assign ((size_t) (2 * length), 0.0f);
            at = 0;
        }

        void reset() noexcept { std::fill (line.begin(), line.end(), 0.0f); }

        void push (float x) noexcept
        {
            line[(size_t) at] = line[(size_t) (at + length)] = x; // twice, so the last ones always lie in a row
            at = at + 1 == length ? 0 : at + 1;
        }

        float get() const noexcept
        {
            Four a;
            for (int i = 0; i < length; i += 4)
                a += Four::load (line.data() + at + i) * Four::load (weights.data() + i);
            float four[4];
            a.store (four);
            return (four[0] + four[1]) + (four[2] + four[3]);
        }

    private:
        std::vector<float> weights, line;
        int length = 0, at = 0;
    };

    static constexpr int maxShift = 225, size = 2 * maxShift + 16, hop = 32;

    /** The note in the sound so far. */
    void search (double place) noexcept
    {
        std::array<float, size + Slide::steps> s {};
        std::array<float, size + 1> energy;
        energy[0] = 0.0f;
        const int least = juce::roundToInt ((looksBack ? 0.01f : 0.004f) * rate); // compare a whole wave, but at least this much: a rough one needs more to go by
        const int n = longest + 2 + std::max (longest + 2, least);
        for (int i = 0, at = head; i < n; ++i) // newest first
        {
            s[(size_t) i] = past[(size_t) at];
            energy[(size_t) i + 1] = energy[(size_t) i] + s[(size_t) i] * s[(size_t) i];
            at = at == 0 ? size - 1 : at - 1;
        }
        std::array<float, maxShift + 3> match {};
        for (int first = shortest - 1; first <= longest + 1; first += Slide::steps)
        {
            const int together = std::max (first, least);
            const Products slide (s.data(), s.data() + first, together);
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
            const float doubt = juce::jlimit (0.0f, 0.4f, 0.015f * (below - 20.0f)) + (heard.hiss > 0.4f ? 0.8f : 0.0f);
            std::array<Way, maxWays> all {};
            size_t used = 1;
            const float highest = std::log2 ((float) (shortest * every)), usually = usual > 0.0f ? std::log2 (usual) : 0.0f;
            for (int k = shortest; k <= longest; ++k)
                if (peak (k) && match[(size_t) k] > 0.36f)
                {
                    Way w;
                    const float shift = (float) k + peakBetween (match[(size_t) k - 1], match[(size_t) k], match[(size_t) k + 1]);
                    w.period = shift * (float) every;
                    w.octave = std::log2 (w.period);
                    w.clarity = match[(size_t) k];
                    w.centre = place - 0.5 * (double) ((float) std::max (k, least) + shift) * every;
                    w.cost = 1.0f - w.clarity + 2.9f * std::max (0.0f, 0.48f - w.clarity) + 0.12f * (w.octave - highest) + doubt;
                    if (usual > 0.0f)
                        w.cost += 0.09f * std::max (0.0f, std::abs (w.octave - usually) - 0.35f);
                    size_t to = used;
                    if (used == all.size()) // no room: the worst one goes
                        to = (size_t) (std::max_element (all.begin() + 1, all.end(), [] (const Way& a, const Way& b) { return a.cost < b.cost; }) - all.begin());
                    else
                        ++used;
                    if (to == used - 1 || all[to].cost > w.cost)
                        all[to] = w;
                }
            goOn (all, used, place);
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
        float octave = 0.0f; // log2 of the period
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
        all[0].cost = 0.8f;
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
                        change = 0.62f; // a voice doesn't come and go all the time
                    else if (j > 0)
                        if (const float far = std::abs (w.octave - b.octave); far > 0.14f)
                            change = 0.18f + 2.3f * std::min (1.2f, far);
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
        tidyUp();
        if (newest >= 25) // where the voice usually is
            if (const auto& f = finds[(size_t) ((newest - 25) % (std::int64_t) finds.size())]; f.period > 0.0f && f.clarity > 0.8f)
                usual = usual > 0.0f ? usual * std::pow (f.period / usual, 0.004f) : f.period;
    }

    /** A part of the finds in which the pitch goes on without a leap. */
    struct Piece
    {
        std::int64_t start = 0, end = 0;
        float first = 0.0f, last = 0.0f; // the pitch at both ends, as log2 of the period
        float worth = 0.0f;              // of the best row of pieces up to this one, in finds
        int from = -1;                   // the one before it in that row
        bool goesOn = false;             // where that one stopped
    };

    /** Takes out what no voice does: leaps for a moment, scraps of a note, and holes in the middle of a word. Of all the
        pieces of pitch it keeps the row that explains the most with the fewest new beginnings. */
    void tidyUp() noexcept
    {
        constexpr int window = 64;
        const auto newest = found - 1, begin = std::max<std::int64_t> (0, newest - window + 1);
        const auto raw = [&] (std::int64_t k) -> const Find& { return finds[(size_t) (k % (std::int64_t) finds.size())]; };
        const auto out = [&] (std::int64_t k) -> Find& { return tidy[(size_t) (k % (std::int64_t) tidy.size())]; };
        const auto noiseIn = [&] (std::int64_t a, std::int64_t b) // between two finds
        {
            float all = 0.0f;
            for (std::int64_t k = a + 1; k < b; ++k)
                all += raw (k).hiss;
            return b > a + 1 ? all / (float) (b - a - 1) : 0.0f;
        };
        const auto middleOf = [] (auto&& find, std::int64_t a, std::int64_t b) // the median of up to five
        {
            std::array<float, 5> line {};
            size_t used = 0;
            for (std::int64_t k = a; k <= b && used < line.size(); ++k, ++used)
            {
                const float x = std::log2 (find (k).period);
                size_t to = used;
                for (; to > 0 && line[to - 1] > x; --to)
                    line[to] = line[to - 1];
                line[to] = x;
            }
            return line[used / 2];
        };
        std::array<Piece, window + 1> pieces {};
        int n = 0;
        if (begin > 0 && out (begin - 1).period > 0.0f) // what was there before
        {
            std::int64_t a = begin - 1;
            while (a > std::max<std::int64_t> (0, begin - 5) && out (a - 1).period > 0.0f)
                --a;
            const float last = middleOf (out, a, begin - 1);
            pieces[(size_t) n++] = { begin - 1, begin - 1, last, last, scrap };
        }
        const int old = n;
        for (std::int64_t k = begin; k <= newest; ++k)
            if (raw (k).period > 0.0f)
            {
                if (n > old && pieces[(size_t) n - 1].end == k - 1 && std::abs (std::log2 (raw (k).period / raw (k - 1).period)) < 0.2f)
                    pieces[(size_t) n - 1].end = k;
                else
                    pieces[(size_t) n++] = { k, k };
            }
        int best = -1; // the piece that the best row ends with
        for (int i = 0; i < n; ++i)
        {
            auto& p = pieces[(size_t) i];
            if (i >= old)
            {
                p.first = middleOf (raw, p.start, p.end);
                p.last = middleOf (raw, std::max (p.start, p.end - 4), p.end);
                float length = 0.0f;
                for (std::int64_t k = p.start; k <= p.end; ++k)
                    length += juce::jlimit (0.25f, 1.0f, 3.9f * (raw (k).clarity - 0.45f));
                // Who can't look ahead has to believe in a new word at once, and soon in a leap.
                const bool alone = i == 0 || p.start - pieces[(size_t) i - 1].end > scrap;
                const float anew = p.end < newest ? (float) scrap : alone ? 0.0f : 4.0f;
                p.worth = (best >= 0 ? pieces[(size_t) best].worth : 0.0f) - anew;
                p.from = best;
                for (int j = i - 1; j >= 0 && p.start - pieces[(size_t) j].end <= scrap; --j)
                    if (const auto& b = pieces[(size_t) j]; b.worth > p.worth && std::abs (p.first - b.last) < 0.21f + 0.035f * (float) (p.start - b.end - 1))
                    {
                        const float worth = b.worth - (noiseIn (b.end, p.start) > 0.4f ? 2.8f * (float) (p.start - b.end - 1) : 0.0f); // a consonant
                        if (worth <= p.worth)
                            continue;
                        p.worth = worth;
                        p.from = j;
                        p.goesOn = true;
                    }
                p.worth += length;
            }
            if (p.worth > 0.0f && (best < 0 || p.worth >= pieces[(size_t) best].worth))
                best = i;
        }
        for (std::int64_t k = begin; k <= newest; ++k)
        {
            out (k) = raw (k);
            out (k).period = 0.0f;
        }
        if (best >= 0) // a leap that may turn out to be none
            for (std::int64_t k = std::max (newest - 5, pieces[(size_t) best].end + 1); k <= newest; ++k)
                if (raw (k).period > 0.0f && k - pieces[(size_t) best].end <= scrap)
                    out (k).period = std::exp2 (pieces[(size_t) best].last);
        for (int i = best; i >= old; i = pieces[(size_t) i].from)
        {
            const auto& p = pieces[(size_t) i];
            for (std::int64_t k = p.start; k <= p.end; ++k)
                out (k).period = raw (k).period;
            if (p.from < 0)
                break;
            const auto& before = pieces[(size_t) p.from];
            const auto hole = p.start - before.end - 1;
            if (hole > (p.goesOn ? scrap : 5))
                continue;
            if (noiseIn (before.end, p.start) > 0.4f)
                continue; // a consonant
            for (std::int64_t k = before.end + 1; k < p.start; ++k)
            {
                const auto part = (float) (k - before.end) / (float) (hole + 1);
                auto& f = out (k);
                f.period = std::exp2 (p.goesOn ? before.last + part * (p.first - before.last) : part < 0.5f ? before.last : p.first);
                f.clarity = 0.5f;
                f.centre = out (before.end).centre + (double) part * (raw (p.start).centre - out (before.end).centre);
            }
        }
    }
    static constexpr int scrap = 10; // finds: a note that is over in 40 ms was none

    /** The note around a place. One search in between that hears another note than the two beside it is wrong. */
    Find findNear (double place) const noexcept
    {
        const std::int64_t last = found - 1, first = std::max<std::int64_t> (0, found - (std::int64_t) finds.size());
        std::int64_t best = std::max<std::int64_t> (0, last);
        double away = 1.0e12;
        for (std::int64_t k = last; k >= first; --k)
        {
            const double d = std::abs (getFind (k).centre - place);
            if (d < away)
            {
                away = d;
                best = k;
            }
            else if (d > away + 0.05 * sr)
                break;
        }
        auto find = [this] (std::int64_t k) -> const Find& { return getFind (k); };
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
        if (looksBack && inNote)
            period = waveLength; // the last wave of a word is as long as the one before
        if (note)
        {
            if (from.place + 1.5 * guess.period + 0.05 * guess.period + 3.0 > ready)
                return false;
            period = waveLength = bestFit (sound, from.place, guess.period);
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
    Thinner thin;
    std::array<float, size> past {};
    std::vector<float> piece; // for bestFit: the wave and the one after it
    int head = 0, untilSearch = 0;
    float sum = 0.0f, hissSum = 0.0f, lastPeriod = 0.0f;
    std::array<Find, 128> finds {}, tidy {};
    std::int64_t found = 0;
    std::array<Ways, 128> ways {};
    float usual = 0.0f, loudest = 0.0f; // the period the voice mostly has, and its power
    bool looksBack = false;
    std::array<Mark, 1024> marks {};
    std::int64_t count = 1;
    bool inNote = false;
    float waveLength = 0.0f; // of the last wave with a note
};

} // namespace afax::dsp
