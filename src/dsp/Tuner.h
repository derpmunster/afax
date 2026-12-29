#pragma once

#include "LoudnessMatch.h"
#include "Space.h"
#include "WaveMarks.h"

namespace afax::dsp
{

/** Which notes a singer means, and how far each is from them. Works wave by wave.

    The note only changes when the voice is clearly nearer to another one, and with few trills it also has to stay
    there for a moment, so that a scoop or a wide vibrato doesn't jump between two notes. */
class NoteChooser
{
public:
    static constexpr int anyNote = 0xfff;

    void reset() noexcept
    {
        note = -1;
        smooth = 0.0f;
        away = held = 0.0f;
    }

    /** `sung` in MIDI notes, `seconds` since the last call, `trills` 0..1. Returns the note. */
    int next (float sung, float seconds, int allowed, float trills) noexcept
    {
        if (note < 0)
            smooth = sung;
        smooth += (1.0f - std::exp (-seconds / 0.006f)) * (sung - smooth);
        const int wanted = nearest (smooth, allowed);
        held += seconds;
        if (note < 0 || ! isAllowed (note, allowed))
        {
            change (wanted);
            return note;
        }
        if (wanted == note)
        {
            away = 0.0f;
            return note;
        }
        // Past the middle between the two by this much, or by more than a semitone's half: then nobody can doubt it.
        const float beyond = std::abs (smooth - (float) note) - std::abs (smooth - (float) wanted);
        away = beyond > 0.5f * (1.0f - trills) ? away + seconds : 0.0f;
        if (away > 0.0f && (away >= 0.045f * (1.0f - trills) || beyond > 1.6f))
            change (wanted);
        return note;
    }

    /** How long this note has been held, in seconds. */
    float getHeld() const noexcept { return held; }
    int get() const noexcept { return note; }

    static bool isAllowed (int midi, int allowed) noexcept { return ((allowed >> (((midi % 12) + 12) % 12)) & 1) != 0; }

    /** The nearest note there is; with none switched on, every one is. */
    static int nearest (float sung, int allowed) noexcept
    {
        const int middle = (int) std::lround (sung);
        if ((allowed & anyNote) == 0)
            return middle;
        int best = middle;
        float least = 100.0f;
        for (int k = middle - 11; k <= middle + 11; ++k)
            if (const float d = std::abs (sung - (float) k); isAllowed (k, allowed) && d < least)
            {
                least = d;
                best = k;
            }
        return best;
    }

private:
    void change (int to) noexcept
    {
        note = to;
        away = held = 0.0f;
    }

    int note = -1;
    float smooth = 0.0f, away = 0.0f, held = 0.0f;
};

/** Which notes a singer means, seen from a moment later.

    It gets the pitch 250 times a second and looks for the path through the allowed notes that explains it best, where
    every change of note costs something. A note that isn't held for long, a slide past other notes, a drift and a
    vibrato aren't worth a change; a new note is, and the path changes where the voice did. What is played comes later
    than what is heard, so by then it is known how things went on.

    A vibrato is told by its even swings. getMiddle() is the pitch without it, so whoever tunes by that leaves the
    vibrato as it was sung. */
class NotePath
{
public:
    void reset() noexcept
    {
        count = 0;
        played = decided = current = -1;
        since = start = -1000;
        cost = {};
        loudest = 0.0f;
        unsure = 0.25f;
        now = {};
    }

    /** No note is shorter than this, but for a little that a singer is off the beat. */
    void setShortest (float ms) noexcept
    {
        hold = std::max (1, juce::roundToInt (0.00085f * ms / seconds));
        price = 0.06f * juce::jlimit (0.35f, 2.5f, ms / 160.0f);
    }

    /** The next pitch in MIDI notes, or less than 0 if there is none. `place` says when it was, `power` how loud. With `strict`
        no note outside the `allowed` ones is ever played. */
    void add (double place, float sung, float power, int allowed, bool strict) noexcept
    {
        setAllowed (allowed);
        loudest = std::max (loudest * 0.9985f, power); // 3 seconds for 20 dB
        auto& p = at (count);
        p = { place, sung >= 0.0f ? sung : -1.0f };
        p.loud = juce::jlimit (0.03f, 1.0f, (45.0f + 10.0f * std::log10 ((power + 1.0e-12f) / (loudest + 1.0e-12f))) / 15.0f);
        ++count;
        weigh (count - 1);
        if (count > 2)
            weigh (count - 3);
        if (! strict && (allowed & NoteChooser::anyNote) != 0 && (allowed & NoteChooser::anyNote) != NoteChooser::anyNote)
            hearOutside();
        if (count > around)
        {
            decided = count - 1 - around;
            step (cost, decided);
            if (played == decided - 1)
                holdOn();
        }
        if (count > 1 && count % 2 != 0) // every other time is often enough
        {
            at (count - 1).note = at (count - 2).note;
            return;
        }
        // The best way here, seen from now. The last few points have only half of what is around them yet, so they
        // are worked out again next time.
        auto ahead = cost;
        for (std::int64_t i = decided + 1; i < count; ++i)
            step (ahead, i);
        auto k = (std::uint8_t) cheapest (ahead);
        for (std::int64_t i = count - 1; i >= oldest(); --i)
        {
            at (i).note = k;
            k = before (i, k);
        }
    }

    /** The pitch `ago` points before the newest one was heard wrong. */
    void change (std::int64_t ago, double place, float sung) noexcept
    {
        const std::int64_t i = count - 1 - ago;
        if (i < oldest() || i <= decided || i < 0)
            return;
        sung = sung >= 0.0f ? sung : -1.0f;
        at (i).place = place;
        if (juce::exactlyEqual (at (i).sung, sung))
            return;
        at (i).sung = sung;
        for (std::int64_t k = std::max (i - 2, decided + 1); k <= std::min (count - 1, i + 2); ++k)
            weigh (k);
    }
    static constexpr std::int64_t canChange = 22;

    /** Looks at the moment `place`. From one note to the next takes `glide` seconds. */
    void look (double place, float glide) noexcept
    {
        now = {};
        if (count == 0)
            return;
        const std::int64_t i = pointAt (place);
        if (i > played)
        {
            const std::int64_t before = played;
            played = i;
            if (isNewWord (i - 1) || leaps (before, i))
            {
                auto first = mostFrom (i);
                if (current >= 0 && i - since < hold && std::abs (at (i).sung - (float) (current + lowest)) < 2.5f)
                    first = (std::uint8_t) current; // too soon for another one
                hearAs (i, first);
                start = i;
            }
            else if (current >= 0 && noteOf (i) != current && (i - since < hold || ! lasts (i) || ! staysVoiced (i, std::min (hold, 15)) || isStillOutside (i)))
                hearAs (i, (std::uint8_t) current); // only on the way to somewhere else
            if (noteOf (i) != current)
            {
                since = i;
                settleOn (noteOf (i));
            }
            holdOn();
            for (std::int64_t k = std::max (before + 1, oldest()); k <= i; ++k)
                at (k).was = (std::uint8_t) current;
        }
        now.note = current + lowest;
        now.way = wayAt (i, glide);
        now.sung = sungAround (i);
        followVibrato (i);
        if (! now.vibrato)
        {
            now.slide = comesBack (i) ? 0.0f : slideAt (i);
        }
    }

    /** What is sung at this place, without what a single wave is off; less than 0 if that isn't clear. */
    float sungAt (double place) noexcept { return count > 0 ? sungAround (pointAt (place)) : -1.0f; }

    /** A place up to `ahead` samples later that the voice gets to without a break. */
    double onwards (double place, double ahead) noexcept
    {
        if (count == 0)
            return place;
        std::int64_t i = pointAt (place);
        const std::int64_t last = pointAt (place + ahead);
        for (float here = sungAround (i); i < last; ++i)
        {
            const float next = sungAround (i + 1);
            if (at (i + 1).sung < 0.0f || breaks (here, next))
                return at (i).place;
            here = next;
        }
        return place + ahead;
    }

    /** A voice that is this far away from one moment to the next didn't slide there. */
    static bool breaks (float before, float after) noexcept { return before >= 0.0f && after >= 0.0f && std::abs (after - before) > 0.8f; }

    /** This far from its note, or as far from the same note in another octave: that is only how it was heard. */
    static float inOctave (float off) noexcept { return std::abs (std::abs (off) - 12.0f) < 1.5f ? off - std::copysign (12.0f, off) : off; }

    /** The note that was chosen for this place, once look() has been there. */
    int noteAt (double place) noexcept { return count > 0 ? at (std::min (played, pointAt (place))).was + lowest : -1; }

    /** How far off its note the voice is over the next `ahead` seconds: where to begin with a new word. */
    float startsOff (float ahead) noexcept
    {
        float sum = 0.0f;
        int n = 0;
        for (std::int64_t k = std::max (played, oldest()); k < count && n <= (int) (ahead / seconds) && at (k).sung >= 0.0f && std::abs (inOctave (now.way - at (k).sung)) < 12.0f; ++k, ++n)
            sum += inOctave (now.way - at (k).sung);
        return n > 0 ? sum / (float) n : 0.0f;
    }

    int getNote() const noexcept { return now.note; }
    bool isVibrato() const noexcept { return now.vibrato; }
    float getMiddle() const noexcept { return now.middle; }
    /** How far the vibrato swings to each side, in semitones. */
    float getDepth() const noexcept { return now.depth; }
    /** Is the voice sliding a long way, faster than from note to note? 0..1 */
    float getSlide() const noexcept { return now.slide; }
    /** The note, or on the way from one to the next what lies between them. */
    float getWay() const noexcept { return now.way; }
    /** What is sung here, without what a single wave is off; less than 0 if that isn't clear. */
    float getSung() const noexcept { return now.sung; }

private:
    static constexpr int lowest = 21, numNotes = 90, numRounded = 92;
    static constexpr float seconds = (float) WaveMarks::secondsBetweenFinds;
    static constexpr int around = 22;     // half a swing of a slow vibrato
    static constexpr std::uint8_t inKey = 255;
    static constexpr int usualHold = 34;  // Shortest Note at 160 ms

    struct Point
    {
        double place = 0.0;
        float sung = -1.0f, loud = 0.0f, weight = 0.0f, middle = -1.0f;
        std::uint8_t note = 0, was = 0; // the note now, and the one that was played
        std::uint8_t outside = inKey;   // a note outside the key that is clearly sung here
        std::uint8_t from = 0;           // the best note before, for every note that doesn't stay
        std::array<std::uint8_t, numRounded / 4> stays {}; // a bit for each note that does
    };
    struct Now
    {
        int note = -1;
        float way = 0.0f, sung = -1.0f;
        bool vibrato = false;
        float middle = 0.0f, depth = 0.0f, slide = 0.0f;
    };
    struct Turn
    {
        int when = 0;
        float sung = 0.0f;
    };

    /** How much the pitch at point `i` says about the note: on its way it says little about where it is going. How fast it
        goes is only known with a few points on both sides, or else a voice that is just rough seems to be on its way all the time. */
    void weigh (std::int64_t i) noexcept
    {
        auto& p = at (i);
        p.weight = p.sung >= 0.0f ? p.loud : 0.0f;
        const auto sung = [&] (std::int64_t k) { return k >= oldest() && k < count ? at (k).sung : -1.0f; };
        if (p.sung < 0.0f || sung (i - 2) < 0.0f)
            return;
        const bool bothSides = sung (i - 1) >= 0.0f && sung (i + 1) >= 0.0f && sung (i + 2) >= 0.0f;
        const float speed = (bothSides ? (sung (i + 1) + sung (i + 2) - sung (i - 1) - sung (i - 2)) / 6.0f : 0.5f * (p.sung - sung (i - 2))) / seconds;
        p.weight /= 1.0f + juce::square (speed / 25.0f);
    }

    std::int64_t pointAt (double place) noexcept
    {
        std::int64_t i = count - 1;
        while (i > oldest() && at (i).place > place)
            --i;
        return i + 1 < count && at (i + 1).place - place < place - at (i).place ? i + 1 : i;
    }

    Point& at (std::int64_t k) noexcept { return points[(size_t) (k % (std::int64_t) points.size())]; }
    std::int64_t oldest() const noexcept { return std::max<std::int64_t> (0, count - (std::int64_t) points.size()); }

    /** The middle of what is sung around point `d`: of a whole swing of a vibrato, and the pitch itself otherwise.
        `deep` becomes how far it swings. */
    float middleAround (std::int64_t d, float& deep) noexcept
    {
        const float here = at (d).sung;
        std::array<float, 64> line {};
        std::int64_t first = d, last = d;
        const int reach = hold >= usualHold || swingsEvenly (d) ? around : std::max (3, around * hold / usualHold);
        while (d - first < reach && first > oldest() && at (first - 1).sung >= 0.0f)
            --first;
        while (last - d < reach && last + 1 < count && at (last + 1).sung >= 0.0f)
            ++last;
        const int n = (int) (last - first) + 1;
        for (int k = 0; k < n; ++k)
            line[(size_t) k] = at (first + k).sung;
        const auto [bottom, top] = std::minmax_element (line.begin(), line.begin() + n);
        float median = 0.5f * (*bottom + *top);
        if (*top - *bottom > 4.0f)
        {
            auto sorted = line;
            std::nth_element (sorted.begin(), sorted.begin() + n / 2, sorted.begin() + n);
            median = sorted[(size_t) (n / 2)];
        }
        float sum = 0.0f, low = 1000.0f, high = -1000.0f, way = 0.0f, before = -1.0f;
        int used = 0;
        for (int k = 0; k + 2 < n; k += 2)
        {
            const float y = line[(size_t) k + 1];
            if (std::abs (y - median) > 4.0f)
                continue; // an octave off, not sung
            if (before >= 0.0f)
                way += std::abs (y - before);
            before = y;
            low = std::min (low, y);
            high = std::max (high, y);
            sum += y;
            ++used;
        }
        if (used < 8)
            return here;
        const float swings = juce::jlimit (0.0f, 1.0f, (way / (high - low + 0.1f) - 1.2f) / 0.4f);
        deep = swings * (high - low);
        return here + swings * (sum / (float) used - here);
    }

    /** Does the pitch go up and down around point `d` as in a vibrato? A tune that goes up and comes down again turns once. */
    bool swingsEvenly (std::int64_t d) noexcept
    {
        std::array<Turn, 3> last {}; // the latest first
        int numTurns = 0;
        const std::int64_t from = std::min (count - 1, d + around);
        Turn top { 0, at (from).sung }, bottom = top;
        int rising = 0;
        for (int k = 1; k < 75 && from - k >= oldest() && at (from - k).sung >= 0.0f; ++k)
        {
            const float y = at (from - k).sung;
            if (y > top.sung)
                top = { k, y };
            if (y < bottom.sung)
                bottom = { k, y };
            const bool down = rising >= 0 && y < top.sung - 0.2f, up = rising <= 0 && y > bottom.sung + 0.2f;
            if (! down && ! up)
                continue;
            last = { down ? top : bottom, last[0], last[1] };
            rising = down ? -1 : 1;
            (down ? bottom : top) = { k, y };
            const auto took = [&] (size_t n) { return (float) (last[n].when - last[n + 1].when); };
            const auto swing = [&] (size_t n) { return std::abs (last[n].sung - last[n + 1].sung); };
            const auto even = [] (float a, float b, float times) { return a < times * b && b < times * a; };
            if (++numTurns >= 3 && even (took (0), took (1), 1.8f) && even (swing (0), swing (1), 2.0f) && took (0) > 11.0f && took (0) < 43.0f && swing (0) < 3.0f)
                return true;
        }
        return false;
    }

    /** What each note has cost so far. */
    using Costs = std::array<float, numRounded>;

    /** Works out the best way up to point `d`. */
    void step (Costs& costs, std::int64_t d) noexcept
    {
        auto& p = at (d);
        const bool voiced = p.sung >= 0.0f;
        float deep = 0.0f; // how far it swings
        const float sung = voiced ? middleAround (d, deep) : -1.0f;
        // A new note is dear while the voice stays where it is, or swings: then it only drifts. An octave is, too: that is
        // mostly a mistake.
        p.middle = sung;
        float low = sung, high = sung;
        for (std::int64_t k = d - 1; k > d - 25 && k >= oldest() && at (k).middle >= 0.0f; --k)
        {
            low = std::min (low, at (k).middle);
            high = std::max (high, at (k).middle);
        }
        const float moves = juce::jlimit (0.0f, 1.0f, (high - low - 0.5f) / 0.3f) * juce::jlimit (0.0f, 1.0f, (1.1f - deep) / 0.4f);
        const int from = cheapest (costs);
        // From one moment to the next nobody gets that far: it is another word. (An octave is still a mistake.)
        const float leap = voiced && d > oldest() && at (d - 1).sung >= 0.0f ? std::abs (p.sung - at (d - 1).sung) : 0.0f;
        const bool elsewhere = leap > 3.0f && leap < 10.5f;
        const Four least (costs[(size_t) from]), jump (price * (voiced && ! elsewhere ? 1.0f : 0.2f) * (3.0f - 2.0f * moves)), far = jump + jump;
        const Four off (voiced ? seconds * p.weight : 0.0f), most (3.0f), here (sung - (float) lowest), low9 ((float) (from - 9) - 0.5f), high9 ((float) (from + 9) + 0.5f);
        p.from = (std::uint8_t) from;
        for (int k = 0; k < numRounded; k += 4)
        {
            const Four number = Four::load (numbers.data() + k), so = Four::load (costs.data() + k) - least;
            const Four another = choose ((number < low9) | (number > high9), far, jump);
            Four away = here - number;
            away = min (most, max (away, Four (0.0f) - away));
            (min (so, another) + Four::load (closed.data() + k) + off * away).store (costs.data() + k);
            p.stays[(size_t) k / 4] = bitsOf (so < another);
        }
    }

    /** The best note before point `i`, if it is `note` there. */
    std::uint8_t before (std::int64_t i, std::uint8_t note) noexcept { return at (i).stays[note / 4u] >> (note % 4u) & 1 ? note : at (i).from; }

    static int cheapest (const Costs& costs) noexcept
    {
        Four least = Four::load (costs.data());
        for (int k = 4; k < numRounded; k += 4)
            least = min (least, Four::load (costs.data() + k));
        std::array<float, 4> four;
        least.store (four.data());
        const float value = std::min (std::min (four[0], four[1]), std::min (four[2], four[3]));
        int k = 0;
        while (costs[(size_t) k] > value)
            ++k;
        return k;
    }

    static constexpr Costs numbers = []
    {
        Costs c {};
        for (size_t k = 0; k < c.size(); ++k)
            c[k] = (float) k;
        return c;
    }();

    /** Notes that aren't allowed cost so much that the way never leads there. */
    void setAllowed (int allowed) noexcept
    {
        if (allowed == allowedNotes)
            return;
        allowedNotes = allowed;
        for (int k = 0; k < numRounded; ++k)
            closed[(size_t) k] = k >= numNotes ? 1000.0f : (allowed & NoteChooser::anyNote) == 0 || NoteChooser::isAllowed (k + lowest, allowed) ? 0.0f : 10.0f;
    }

    /** What has been played can't be undone. A note that would have been better from earlier on starts now. */
    void holdOn() noexcept
    {
        if (played >= oldest() && played + 1 <= decided)
        {
            at (played + 1).from = at (played).note;
            at (played + 1).stays = {};
        }
    }

    std::uint8_t noteOf (std::int64_t i) noexcept { return at (i).outside != inKey ? at (i).outside : at (i).note; }
    void hearAs (std::int64_t i, std::uint8_t note) noexcept
    {
        at (i).note = note;
        at (i).outside = inKey;
    }

    /** A note outside the key gets through where it is clearly sung: held still, right on the pitch, by somebody who has been
        singing on pitch. The whole of it is marked then, so it is known before the note is played. */
    void hearOutside() noexcept
    {
        constexpr int half = 16; // finds: an eighth of a second in all
        const std::int64_t first = count - 2 * half;
        if (first < oldest())
            return;
        float before = 0.0f, after = 0.0f;
        for (int k = 0; k < half; ++k)
        {
            const float a = at (first + k).sung, b = at (first + half + k).sung;
            if (a < 0.0f || b < 0.0f)
                return;
            before += a;
            after += b;
        }
        before /= (float) half;
        after /= (float) half;
        if (std::abs (after - before) > 0.15f)
            return;
        const float middle = 0.5f * (before + after);
        const int note = juce::roundToInt (middle);
        const float off = std::abs (middle - (float) note);
        unsure += seconds / 0.6f * (off - unsure);
        if (off > 0.15f || unsure > 0.23f || NoteChooser::isAllowed (note, allowedNotes) || note < lowest || note >= lowest + numNotes)
            return;
        const auto mark = (std::uint8_t) (note - lowest);
        std::int64_t from = first; // back to where it was held before, if the voice stayed near
        for (std::int64_t k = first - 1; k >= std::max (oldest(), first - 60) && at (k).sung >= 0.0f && std::abs (at (k).sung - (float) note) < 0.6f; --k)
            if (at (k).outside == mark)
            {
                from = k;
                break;
            }
        for (std::int64_t k = std::max (from, played + 1); k < count; ++k)
            at (k).outside = mark;
    }

    /** Does the voice still hold the outside note that is played, though less clearly? */
    bool isStillOutside (std::int64_t i) noexcept
    {
        return ! NoteChooser::isAllowed (current + lowest, allowedNotes) && at (i).middle >= 0.0f && std::abs (at (i).middle - (float) (current + lowest)) < 0.5f;
    }

    /** Is the note at point `i` still the same `hold` later? */
    bool lasts (std::int64_t i) noexcept
    {
        const std::int64_t end = std::min (count - 1, i + hold);
        for (std::int64_t k = i + 1; k <= end; ++k)
            if (noteOf (k) != noteOf (i))
                return false;
        return true;
    }

    /** The note that a word begins on: the one that takes up most of the time from here to `hold` later, or the one
        beside it if that is nearer to what is sung there. The way through the notes comes from the word before, so it
        may have stayed where it was. */
    std::uint8_t mostFrom (std::int64_t i) noexcept
    {
        std::array<std::uint8_t, numNotes> times {};
        std::uint8_t best = noteOf (i);
        for (std::int64_t k = i; k <= std::min (count - 1, i + hold); ++k)
            if (at (k).sung >= 0.0f && ++times[noteOf (k)] > times[best])
                best = noteOf (k);
        std::array<float, 3> off {};
        for (std::int64_t k = i; k <= std::min (count - 1, i + hold); ++k)
            if (const auto& p = at (k); p.sung >= 0.0f && noteOf (k) == best)
            {
                const float weight = p.weight * std::pow ((float) (k - i + 1) / (float) (hold + 1), 0.7f); // a singer gets nearer to it
                for (int n = 0; n < 3; ++n)
                    off[(size_t) n] += weight * std::min (3.0f, std::abs (p.sung - (float) (best + lowest + n - 1)));
            }
        if (! NoteChooser::isAllowed (best + lowest, allowedNotes))
            return best;
        for (int n : { 0, 2 })
            if (off[(size_t) n] < 0.8f * off[1] && best + n > 0 && best + n - 1 < numNotes && NoteChooser::isAllowed (best + lowest + n - 1, allowedNotes))
                return (std::uint8_t) (best + n - 1);
        return best;
    }

    /** Was there no pitch for a while up to point `k`? */
    bool isNewWord (std::int64_t k) noexcept
    {
        for (int n = 0; n < 12; ++n, --k)
            if (k >= oldest() && at (k).sung >= 0.0f)
                return false;
        return true;
    }

    /** Is the pitch somewhere else altogether from one point to the other? Then what came before was a noise, or another word. */
    bool leaps (std::int64_t a, std::int64_t b) noexcept
    {
        for (int n = 0; n < 12 && a > oldest() && at (a).sung < 0.0f; ++n) // over a short break
            --a;
        return a >= oldest() && at (a).sung >= 0.0f && at (b).sung >= 0.0f && std::abs (at (a).sung - at (b).sung) > 4.0f;
    }

    /** A new note begins to play. Going back would be another change, whatever spoke for the old one before. */
    void settleOn (std::uint8_t note) noexcept
    {
        current = note;
        if (! NoteChooser::isAllowed (note + lowest, allowedNotes) && (allowedNotes & NoteChooser::anyNote) != 0)
            return; // the way through the key goes on beside it
        const float least = cost[(size_t) cheapest (cost)];
        for (int k = 0; k < numNotes; ++k)
        {
            auto n = (std::uint8_t) k;
            for (std::int64_t i = decided; i > played; --i)
                n = before (i, n);
            if (n != note)
                cost[(size_t) k] = std::max (cost[(size_t) k], least + 3.0f * price);
        }
    }

    /** The middle one of the pitches around point `i`. */
    float sungAround (std::int64_t i) noexcept
    {
        std::array<float, 7> line {};
        size_t n = 0;
        for (std::int64_t k = std::max (oldest(), i - 3); k <= std::min (count - 1, i + 3); ++k)
            if (at (k).sung >= 0.0f)
                line[n++] = at (k).sung;
        if (n < 2)
            return -1.0f;
        std::sort (line.begin(), line.begin() + (std::ptrdiff_t) n);
        return n % 2 != 0 ? line[n / 2] : 0.5f * (line[n / 2 - 1] + line[n / 2]);
    }

    /** The notes around point `i`, evened out over `glide` seconds. */
    float wayAt (std::int64_t i, float glide) noexcept
    {
        const auto reach = (int) std::min<std::int64_t> ((std::int64_t) (0.5f * glide / seconds + 0.5f), count - 1 - i);
        float sum = (float) current, all = 1.0f, ahead = (float) current;
        bool same = true, on = true;
        const auto beside = [&] (std::uint8_t note) { return (float) (std::abs (note - current) == 12 ? current : (int) note); }; // the way to the same note an octave off is no glide
        for (int k = 1; k < reach; ++k)
        {
            const float weight = 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) k / (float) reach);
            const auto n = i + k;
            on = on && at (n).sung >= 0.0f;
            if (on && lasts (n))
                ahead = beside (noteOf (n));
            same = same && i - k >= oldest() && at (i - k).sung >= 0.0f && i - k > start;
            sum += weight * (ahead + (same ? beside (at (i - k).was) : (float) current));
            all += 2.0f * weight;
        }
        return sum / all + (float) lowest;
    }

    /** Is the voice only away from its note for less than the shortest note? At the start of a word it can still be on the
        way there, and at the end have let go of it. */
    bool comesBack (std::int64_t i) noexcept
    {
        enum { no, end, yes };
        const int most = std::max (hold, 25);
        const auto finds = [&] (int step)
        {
            for (std::int64_t k = i; std::abs (k - i) < most; k += step)
            {
                if (k < oldest() || k >= count || at (k).sung < 0.0f)
                    return k < count ? end : no;
                if (k > i && noteOf (k) + lowest != now.note && staysVoiced (k, hold))
                    return no;
                if (std::abs (at (k).sung - (float) now.note) < 0.8f)
                    return yes;
            }
            return no;
        };
        const auto before = finds (-1);
        if (before == no)
            return false;
        const auto after = finds (1);
        return after != no && (before == yes || after == yes);
    }

    /** Does the word go on for `howLong` points from `i` on? */
    bool staysVoiced (std::int64_t i, int howLong) noexcept
    {
        for (std::int64_t k = i; k < std::min (count, i + howLong); ++k)
            if (at (k).sung < 0.0f)
                return false;
        return true;
    }

    /** How much of a slide the pitch at point `i` belongs to: 1 when the voice moves by several semitones at one go. */
    float slideAt (std::int64_t i) noexcept
    {
        const auto sung = [&] (std::int64_t k) { return k >= oldest() && k < count ? at (k).sung : -1.0f; };
        if (sung (i) < 0.0f)
            return 0.0f;
        std::int64_t a = i, b = i;
        while (i - a < 4 && sung (a - 1) >= 0.0f)
            --a;
        while (b - i < 4 && sung (b + 1) >= 0.0f)
            ++b;
        if (b - a < 3)
            return 0.0f;
        const float slope = (sung (b) - sung (a)) / (seconds * (float) (b - a)), up = slope > 0.0f ? 1.0f : -1.0f;
        float least = std::abs (slope); // a run stops on every note, a slide on none
        for (int step : { -1, 1 })
            for (std::int64_t k = i + step; std::abs (k - i) <= 6 && sung (k - 4) >= 0.0f && sung (k + 4) >= 0.0f; k += step)
                least = std::min (least, std::max (0.0f, up * (sung (k + 4) - sung (k - 4)) / (seconds * 8.0f)));
        const auto goes = [&] (int step) // how far it goes that way without turning back
        {
            float furthest = 0.0f;
            for (std::int64_t k = i + step; std::abs (k - i) < 64 && sung (k) >= 0.0f; k += step)
            {
                const float far = up * (float) step * (sung (k) - sung (i));
                if (far < furthest - 0.3f)
                    break;
                furthest = std::max (furthest, far);
            }
            return furthest;
        };
        const float far = goes (1) + goes (-1);
        return juce::jlimit (0.0f, 1.0f, (far - 2.5f) / 1.5f) * juce::jlimit (0.0f, 1.0f, (least - 8.0f) / 14.0f);
    }

    /** Finds the swings around point `i`, within its note. */
    void followVibrato (std::int64_t i) noexcept
    {
        constexpr int reach = 62; // a quarter of a second to both sides
        std::array<float, 2 * reach + 1> line {};
        const auto belongs = [&] (std::int64_t k) { return k >= oldest() && k < count && noteOf (k) == noteOf (i) && at (k).sung >= 0.0f; };
        if (! belongs (i))
            return;
        std::int64_t first = i, last = i;
        while (i - first < reach && belongs (first - 1))
            --first;
        while (last - i < reach && belongs (last + 1))
            ++last;
        const int n = (int) (last - first) + 1, here = (int) (i - first);
        if (n < 25)
            return;
        for (int k = 0; k < n; ++k) // three points together: single ones are a little off
            line[(size_t) k] = (at (first + std::max (0, k - 1)).sung + at (first + k).sung + at (first + std::min (n - 1, k + 1)).sung) / 3.0f;

        std::array<Turn, 16> turns {};
        int numTurns = 0;
        Turn top { 0, line[0] }, bottom = top;
        int rising = 0;
        for (int k = 1; k < n && numTurns < (int) turns.size(); ++k)
        {
            const float y = line[(size_t) k];
            if (y > top.sung)
                top = { k, y };
            if (y < bottom.sung)
                bottom = { k, y };
            if (rising >= 0 && y < top.sung - back)
            {
                if (rising > 0 || top.when > 0)
                    turns[(size_t) numTurns++] = top;
                rising = -1;
                bottom = { k, y };
            }
            else if (rising <= 0 && y > bottom.sung + back)
            {
                if (rising < 0 || bottom.when > 0)
                    turns[(size_t) numTurns++] = bottom;
                rising = 1;
                top = { k, y };
            }
        }

        // The longest row of even swings that has this point in it.
        for (int a = 0; a + 2 < numTurns;)
        {
            int b = a;
            const auto swing = [&] (int k) { return std::abs (turns[(size_t) k + 1].sung - turns[(size_t) k].sung); };
            const auto fits = [&] (int k)
            {
                const float time = seconds * (float) (turns[(size_t) k + 1].when - turns[(size_t) k].when);
                return time > 0.045f && time < 0.17f && swing (k) > 0.18f && swing (k) < 3.5f;
            };
            const auto took = [&] (int k) { return (float) (turns[(size_t) k + 1].when - turns[(size_t) k].when); };
            const auto even = [] (float x, float y, float times) { return x < times * y && y < times * x; };
            while (b + 1 < numTurns && fits (b) && (b == a || (even (swing (b), swing (b - 1), 2.0f) && even (took (b), took (b - 1), 1.8f))))
                ++b;
            if (b - a >= 3 && vibratoBetween (line, n, turns, a, b, here))
                return;
            a = std::max (a + 1, b);
        }
    }

    /** The vibrato from turn `a` to `b`, from where the voice left the middle to where it came back to it. */
    bool vibratoBetween (const std::array<float, 125>& line, int n, const std::array<Turn, 16>& turns, int a, int b, int here) noexcept
    {
        const auto turn = [&] (int k) { return turns[(size_t) k]; };
        const auto middleAt = [&] (int k) // at a turn, the middle between it and its neighbors
        {
            const float before = k > a ? turn (k - 1).sung : turn (k + 1).sung, after = k < b ? turn (k + 1).sung : turn (k - 1).sung;
            return 0.25f * (before + 2.0f * turn (k).sung + after);
        };
        const auto depthAt = [&] (int k)
        {
            const float before = k > a ? std::abs (turn (k).sung - turn (k - 1).sung) : 0.0f, after = k < b ? std::abs (turn (k + 1).sung - turn (k).sung) : 0.0f;
            return 0.5f * std::max (before, after);
        };
        float middle = 0.0f, depth = 0.0f;
        if (here <= turn (a).when)
        {
            middle = middleAt (a);
            depth = depthAt (a);
            const bool above = turn (a).sung > middle;
            for (int k = turn (a).when; k >= here; --k)
                if ((line[(size_t) k] > middle) != above)
                    return false;
        }
        else if (here >= turn (b).when)
        {
            middle = middleAt (b);
            depth = depthAt (b);
            const bool above = turn (b).sung > middle;
            for (int k = turn (b).when; k <= std::min (here, n - 1); ++k)
                if ((line[(size_t) k] > middle) != above)
                    return false;
        }
        else
        {
            int k = a;
            while (turn (k + 1).when < here)
                ++k;
            const float part = (float) (here - turn (k).when) / (float) (turn (k + 1).when - turn (k).when);
            middle = middleAt (k) + part * (middleAt (k + 1) - middleAt (k));
            depth = depthAt (k) + part * (depthAt (k + 1) - depthAt (k));
        }
        now.vibrato = true;
        now.middle = middle;
        now.depth = depth;
        return true;
    }

    static constexpr float back = 0.09f; // semitones: less than this isn't a turn

    std::array<Point, 128> points {};
    std::int64_t count = 0, played = -1, decided = -1, since = -1000, start = -1000;
    Costs cost {}, closed {};
    float loudest = 0.0f;
    float unsure = 0.25f; // how far off the nearest note the singer has been, in semitones: a quarter is as good as chance
    int hold = 40;       // the shortest note, in points
    float price = 0.06f; // of a new note: as much as a semitone out of tune for 0.06 seconds
    int current = -1, allowedNotes = -1;
    Now now;
};

/** Sings in tune, as it comes in: finds every wave of the voice (WaveMarks) and puts the waves back as far apart as the
    right note wants them. The waves themselves stay as they are, so the singer stays the same person (unless Formant says
    otherwise), and breath and S sounds, which have no note, pass by untouched.

    Up to two more voices sing along in the same key, made of the same waves. */
class Tuner
{
public:
    static constexpr int maxVoices = 3;
    enum class Harmony { off, octaveBelow, octaveAbove, thirdBelow, thirdAbove, fifthAbove, thirdAndFifth, octaves };

    struct Settings
    {
        int notes = NoteChooser::anyNote; // bit 0 is C, bit 11 is B
        bool strict = false;     // otherwise a note outside them gets through where it is clearly sung
        float a4 = 440.0f;
        float speedMs = 40.0f;   // how slowly the voice is pulled to its note; 0 at once
        float correct = 1.0f;    // 0..1, how far
        float humanize = 0.0f;   // 0..1, held notes are pulled more slowly, so their vibrato stays
        float tolerance = 0.0f;  // semitones: this much out of tune is left alone
        float shortestMs = 160.0f; // no note is shorter, without flutter
        bool flutter = false;    // jumps between notes on slides and vibrato, instead of holding one
        float trills = 0.3f;     // 0..1, how easily it jumps with flutter
        float size = 0.0f;       // semitones the resonances go up
        float transpose = 0.0f;  // semitones, after the tuning
        float vibrato = 0.0f;    // semitones, up and down
        float vibratoHz = 5.5f;
        float slur = 0.0f;       // 0..1, how much of the wave of a moment ago is still in this one
        Harmony harmony = Harmony::off;
        float harmonyGain = 0.5f;
        float lowestHz = 65.0f, highestHz = 1000.0f;
    };

    void prepare (double sampleRate, double latencySeconds)
    {
        sr = sampleRate;
        live.prepare (sampleRate, 0.6);
        marks.prepare (sampleRate, true);
        match.prepare (sampleRate, 1.5f);
        for (auto& g : level)
            g.prepare (sampleRate / chunk, 20.0f);
        setLatency (latencySeconds);
        reset();
    }

    void release()
    {
        live.release();
        marks.release();
    }

    /** Takes effect with the next reset(). */
    void setLatency (double seconds) noexcept { wantedLate = juce::roundToInt (seconds * sr); }
    int getLatencySamples() const noexcept { return wantedLate; }

    void reset() noexcept
    {
        late = wantedLate;
        live.clear();
        marks.reset();
        match.reset();
        gain = gainTo = 1.0f;
        for (int v = 0; v < maxVoices; ++v)
        {
            auto& s = voices[(size_t) v];
            s = {};
            s.behind = late + (v == 0 ? 0.0 : (0.004 + 0.007 * v) * sr); // nobody sings together to the sample
            s.next = s.behind;
            level[(size_t) v].snap (v == 0 ? 1.0f : 0.0f);
            levels[(size_t) v] = level[(size_t) v].now;
        }
        path.reset();
        told = 0;
        forget();
        bend = 0.0f;
        led = {};
        leading = 0;
        turn = 0.0;
        noteIn = noteOut = 0.0f;
        first = true;
    }

    void process (float* left, float* right, int n, const Settings& settings) noexcept
    {
        for (int done = 0, k = 0; done < n; done += k)
        {
            const std::int64_t start = live.now();
            const int within = (int) (start % chunk);
            if (within == 0)
                plan (settings);
            k = std::min (n - done, chunk - within);
            float *l = left + done, *r = right + done;
            for (int i = 0; i < k; ++i)
            {
                live.push (l[i], r[i]);
                marks.listen (0.5f * (l[i] + r[i]), start + i);
            }
            std::fill_n (l, k, 0.0f);
            std::fill_n (r, k, 0.0f);
            playVoice (0, l, r, k, start);
            even (l, r, k, start);
            for (int v = 1; v < maxVoices; ++v)
                if (levels[(size_t) v] + level[(size_t) v].now > 0.0f)
                    playVoice (v, l, r, k, start);
            if (levels[1] + levels[2] + level[1].now + level[2].now > 0.0f) // three voices together are as loud as one was
            {
                const auto share = [] (float a, float b) { return 1.0f / std::sqrt (1.0f + a * a + b * b); };
                const float from = share (levels[1], levels[2]), slope = (share (level[1].now, level[2].now) - from) / (float) chunk;
                for (int i = 0; i < k; ++i)
                {
                    const float g = from + slope * (float) (within + i);
                    l[i] *= g;
                    r[i] *= g;
                }
            }
        }
    }

    /** `n` samples of silence that the effect rested through. Nobody plays the grains, but where the next one starts
        depends on the last one. */
    void rest (int n, const Settings& settings) noexcept
    {
        for (int k = 0; n > 0; n -= k)
        {
            const std::int64_t start = live.now();
            const int within = (int) (start % chunk);
            if (within == 0)
                plan (settings);
            k = std::min (n, chunk - within);
            marks.rest (start, k);
            live.rest (k);
            for (auto& s : voices)
                for (auto& g : s.grains)
                    g.on = g.on && (double) live.now() < g.end;
        }
    }

    /** The note that comes in and the note that goes out right now, in Hz. 0: there is none. */
    float getNoteIn() const noexcept { return noteIn; }
    float getNoteOut() const noexcept { return noteOut; }
    /** The note it holds the voice to, in MIDI notes; -1 while there is none. */
    int getNote() const noexcept { return noteIn > 0.0f ? note : -1; }
    /** How much of the sound that came in still is in the one that goes out, 0 to 1. */
    float getLikeness() const noexcept { return match.getLikeness (0.7f); }

    /** The note a harmony sings with a melody note. It stays in the key: a third is a small or a large one, whichever is
        there. Pentatonic keys without either take the nearest note they have. */
    static int harmonyNote (int melody, int interval, int allowed) noexcept
    {
        const auto pick = [&] (std::initializer_list<int> steps)
        {
            for (int s : steps)
                if (NoteChooser::isAllowed (melody + s, allowed))
                    return melody + s;
            return melody + *steps.begin();
        };
        // In a key every other note is a third away. Where all twelve are allowed, nobody knows the key: a major third.
        switch (interval)
        {
            case 3:  return (allowed & NoteChooser::anyNote) == NoteChooser::anyNote ? melody + 4 : pick ({ 4, 3, 5, 2 });
            case -3: return (allowed & NoteChooser::anyNote) == NoteChooser::anyNote ? melody - 3 : pick ({ -3, -4, -5, -2 });
            case 5:  return pick ({ 7, 6, 8, 5 });
            default: return melody + interval;
        }
    }

private:
    static constexpr int chunk = 32;

    struct Grain
    {
        bool on = false;
        double start = 0.0, end = 0.0;    // when it sounds
        double origin = 0.0, place = 0.0; // at the time `origin` it plays what is at `place`
        double speed = 1.0;
        float fadeIn = 1.0f, fadeOut = 1.0f, gain = 1.0f;
        int filter = 0;
    };

    struct Voice
    {
        std::array<Grain, 32> grains {};
        double behind = 0.0;   // how much later than what comes in it plays
        double next = 0.0;     // when the middle of the next grain sounds
        int latest = -1;       // the newest grain
        std::int64_t mark = 0; // the wave in it
        bool following = true; // no note: every piece stays where it was
        float extra = 0.0f;    // harmonies: semitones above the melody, gliding
        bool glides = false;   // `extra` is that of the note before this one
        bool sang = false;     // the newest grain has a note
        double moved = 0.0;    // WaveMarks::Mark::moved of it
        double lasted = 0.0;   // samples from the last wave with a note to this one
    };

    static double ratio (double semitones) noexcept { return std::exp2 (semitones / 12.0); }
    float midiOf (double hz) const noexcept { return 69.0f + 12.0f * (float) std::log2 (hz / now.a4); }

    /** Brings the level back to that of the voice that came in: other notes meet other resonances. */
    void even (float* left, float* right, int n, std::int64_t start) noexcept
    {
        match.listen (live.run (0, start - late), live.run (1, start - late), left, right, n);
        for (int i = 0; i < n; ++i)
        {
            const float g = gain + (gainTo - gain) * ((float) (start % chunk) + (float) i + 1.0f) / (float) chunk;
            left[i] *= g;
            right[i] *= g;
        }
    }

    /** What the two harmonies sing: semitones that are fixed, or steps of the key. */
    static std::array<int, 2> intervalsOf (Harmony h) noexcept
    {
        switch (h)
        {
            case Harmony::octaveBelow:   return { -12, 0 };
            case Harmony::octaveAbove:   return { 12, 0 };
            case Harmony::thirdBelow:    return { -3, 0 };
            case Harmony::thirdAbove:    return { 3, 0 };
            case Harmony::fifthAbove:    return { 5, 0 };
            case Harmony::thirdAndFifth: return { 3, 5 };
            case Harmony::octaves:       return { -12, 12 };
            case Harmony::off:           break;
        }
        return { 0, 0 };
    }

    void plan (const Settings& s) noexcept
    {
        const auto before = now;
        now = s;
        const auto ease = first ? 1.0f : 1.0f - std::exp (-(float) chunk / (0.015f * (float) sr));
        now.size = before.size + ease * (s.size - before.size);
        if (first || std::abs (now.size - s.size) < 0.002f)
            now.size = s.size;
        if (first || ! juce::exactlyEqual (before.lowestHz, s.lowestHz) || ! juce::exactlyEqual (before.highestHz, s.highestHz))
            marks.setRange (s.lowestHz, s.highestHz);
        first = false;
        path.setShortest (s.shortestMs);
        widest = widestStep (s.notes);

        gain = gainTo;
        gainTo = match.update (chunk, LoudnessMatch::Held::nothing, false);
        for (told = std::max (told, marks.numFinds() - 100); told + 1 < marks.numFinds(); ++told) // the newest has to wait for its neighbor
        {
            for (std::int64_t ago = std::min (told, NotePath::canChange) - 1; ago >= 0; --ago) // what was heard may have become clearer
                path.change (ago, marks.getFind (told - 1 - ago).centre, sungAt (told - 1 - ago));
            path.add (marks.getFind (told).centre, sungAt (told), marks.getFind (told).power, s.notes, s.strict || ! looksAhead());
        }
        const auto wanted = intervalsOf (s.harmony);
        const double end = (double) live.now() + chunk;
        for (int v = 0; v < maxVoices; ++v)
        {
            const auto k = (size_t) v;
            if (v > 0)
            {
                if (wanted[k - 1] != 0)
                    intervals[k - 1] = wanted[k - 1]; // one that is switched off fades out on its last interval
                levels[k] = level[k].now;
                const bool was = levels[k] > 0.0f;
                level[k].next (wanted[k - 1] != 0 ? s.harmonyGain : 0.0f);
                if (level[k].now <= 0.0f)
                    continue;
                if (! was) // join in where the song is
                {
                    auto& voice = voices[k];
                    for (auto& g : voice.grains)
                        g.on = false;
                    voice.latest = -1;
                    voice.following = false;
                    voice.sang = voice.glides = false;
                    voice.next = end + 0.012 * sr;
                }
            }
            planVoice (v, end);
        }
    }

    /** The pitch of a find in MIDI notes; less than 0 if there is none. One that is off the two beside it is wrong. */
    float sungAt (std::int64_t k) const noexcept
    {
        float period = marks.getFind (k).period;
        if (period <= 0.0f)
            return -1.0f;
        if (k > 0)
            if (const float a = marks.getFind (k - 1).period, b = marks.getFind (k + 1).period; std::min (a, b) > 0.0f)
                period = std::max (std::min (a, b), std::min (std::max (a, b), period));
        return midiOf (sr / period);
    }

    /** Decides which grains start within the next chunk. */
    void planVoice (int number, double end) noexcept
    {
        auto& s = voices[(size_t) number];
        for (int guard = 0; guard < 64; ++guard)
        {
            WaveMarks::Mark wave;
            std::int64_t at = s.mark;
            double before;
            if (s.following)
            {
                const auto last = marks.get (s.mark);
                marks.reach (live, last.place + 1.0);
                if (s.mark + 1 < marks.numMarks())
                {
                    at = s.mark + 1;
                    wave = marks.get (at);
                }
                else // a note may have begun, which takes a while to be sure of
                {
                    const double period = std::max (0.004 * sr, (double) last.period);
                    if (last.place + s.behind + period - 0.004 * sr > end)
                        return;
                    s.following = false;
                    s.next = last.place + s.behind + period;
                    continue;
                }
                before = wave.place - last.place;
                s.next = wave.place + s.behind;
            }
            else
            {
                const double aim = s.next - s.behind;
                marks.reach (live, aim + 0.001 * sr);
                wave = waveNear (aim, at);
                // As late as possible, when the wave is known, but before the longest one would have to start.
                if (s.next - 2.0 * std::max (wave.period, 0.002f * (float) sr) > end)
                    return;
                before = wave.period;
            }
            if (wave.note)
            {
                // Where a mark has slid along the wave, the grain slides with it: the waves stay evenly apart, to the cent.
                if (s.sang)
                    s.next += wave.moved - s.moved;
                s.moved = wave.moved;
                wave.period = std::max (8.0f, wave.period - wave.slide);
            }
            s.sang = wave.note;
            const double size = ratio (wave.note ? now.size : 0.5f * now.size); // an S moves half as far
            before = std::max (8.0, before) / size;
            if (s.next - before > end)
                return;

            const double step = wave.note ? stepFor (number, wave) : silent (number, wave);
            if (s.latest < 0 && s.next - before < end - chunk) // too late for this one
            {
                s.mark = at;
                s.following = false;
                s.next += step;
                continue;
            }

            Grain g;
            g.origin = s.next;
            g.place = wave.place;
            g.speed = size;
            g.filter = SoundMemory::filterFor (size);
            g.start = std::max (s.next - before, end - chunk); // a long wave after a change of note may be due already
            g.fadeIn = (float) std::max (s.next - g.start, std::min (before, 0.001 * sr));
            g.fadeOut = (float) (wave.period / size);
            g.end = s.next + g.fadeOut;
            g.gain = wave.note ? std::min (1.5f, std::sqrt ((float) (step * size / wave.period)))
                               : std::sqrt ((float) size) * (1.0f + 0.155f * std::min (1.0f, 0.5f * std::abs (now.size)));
            if (number > 0 && ! wave.note)
                g.gain *= 0.35f; // three people saying the same S are two too many
            if (s.following)
                if (auto* last = latestOf (s); last != nullptr && last->end - last->fadeOut >= end - chunk - 1.0)
                {
                    const auto length = (float) ((wave.place - marks.get (s.mark).place) / last->speed);
                    last->fadeOut = length;
                    last->end = last->origin + length;
                }
            if (now.slur > 0.001f && wave.note)
                slur (s, g, wave);
            else
                start (s, g);

            s.mark = at;
            if (! wave.note)
            {
                s.following = at < marks.numMarks();
                if (! s.following)
                    s.next += step;
                continue;
            }
            s.following = false;
            s.next += step;
            if (number == 0 && std::abs (step - wave.period) < 0.0001 * step) // nothing to tune: slide back to where the waves lay
                s.next += juce::jlimit (-0.004 * step, 0.004 * step, wave.place + wave.period + s.behind - s.next);
        }
    }

    /** Leaves some of the wave from a moment ago in this one. Both are cut at the same point of the wave, so they don't
        cancel: the mouth just takes longer to get to the next vowel. */
    void slur (Voice& s, Grain g, const WaveMarks::Mark& wave) noexcept
    {
        static constexpr std::array<float, 2> back { 0.028f, 0.056f };
        const float much = 0.62f * now.slur;
        std::array<WaveMarks::Mark, back.size()> old;
        std::array<float, back.size()> share {};
        float all = 1.0f;
        for (size_t k = 0; k < back.size(); ++k)
        {
            old[k] = marks.get (std::max (marks.oldest(), marks.nearest (wave.place - back[k] * sr)));
            const bool fits = old[k].note && std::abs (old[k].period / wave.period - 1.0f) < 0.2f && old[k].place < wave.place - 1.0;
            share[k] = fits ? much / (1.0f - much) * (k == 0 ? 1.0f : 0.6f) : 0.0f;
            all += share[k];
        }
        const float loud = g.gain;
        for (size_t k = 0; k < back.size(); ++k)
            if (share[k] > 0.0f)
            {
                auto older = g;
                older.place = old[k].place;
                older.gain = loud * share[k] / all * juce::jlimit (0.3f, 3.0f, (wave.level + 1.0e-5f) / (old[k].level + 1.0e-5f)); // as loud as now
                start (s, older);
            }
        g.gain = loud / all;
        start (s, g);
    }

    void start (Voice& s, const Grain& g) noexcept
    {
        size_t k = 0;
        for (size_t j = 0; j < s.grains.size() && s.grains[k].on; ++j) // a free one, or else the one that ends first
            if (! s.grains[j].on || s.grains[j].end < s.grains[k].end)
                k = j;
        s.grains[k] = g;
        s.grains[k].on = true;
        s.latest = (int) k;
    }
    Grain* latestOf (Voice& s) noexcept { return s.latest >= 0 && s.grains[(size_t) s.latest].on ? &s.grains[(size_t) s.latest] : nullptr; }

    /** The wave at a place, or what it will most likely be if it hasn't come in completely. */
    WaveMarks::Mark waveNear (double place, std::int64_t& number) const noexcept
    {
        number = marks.nearest (place);
        if (number < marks.numMarks() - 1)
            return marks.get (number);
        const auto steps = std::max<std::int64_t> (0, std::llround ((place - marks.newest().place) / std::max (1.0f, marks.newest().period)));
        number += steps;
        return marks.expected (steps);
    }

    double silent (int number, const WaveMarks::Mark& wave) noexcept
    {
        if (number == 0)
        {
            noteIn = noteOut = 0.0f;
            breath += wave.period / (float) sr;
            if (breath > 0.06f) // the next word starts afresh; a T in the middle of one doesn't
            {
                forget();
                bend = 0.0f;
            }
        }
        voices[(size_t) number].glides = false;
        voices[(size_t) number].lasted = 0.0;
        return wave.period;
    }

    /** How long after this wave the next one comes. */
    double stepFor (int number, const WaveMarks::Mark& wave) noexcept
    {
        auto& mine = voices[(size_t) number];
        const auto seconds = (float) ((mine.lasted > 0.0 ? mine.lasted : wave.period) / sr); // since the wave before
        if (number == 0)
        {
            tune (midiOf (sr / wave.period), seconds, wave.place, mine.lasted <= 0.0);
            led[(size_t) (++leading % (std::int64_t) led.size())] = { wave.place, bend + shake + wobble };
        }

        double semitones = now.transpose;
        if (number == 0)
            semitones += bend + shake + wobble;
        else
        {
            semitones += bendAt (wave.place);
            auto& s = mine;
            const int melody = std::max (0, note), interval = intervals[(size_t) number - 1];
            const auto wanted = (float) (harmonyNote (melody, interval, now.notes) - melody);
            s.extra = s.glides ? s.extra + (1.0f - std::exp (-seconds / 0.012f)) * (wanted - s.extra) : wanted;
            s.glides = true;
            semitones += s.extra + 0.05f * driftAt ((double) live.now() / sr * 1.3 + 40.0 * number); // two people
        }
        const double step = wave.period / juce::jlimit (0.125, 8.0, ratio (semitones));
        mine.lasted = step;
        if (number == 0)
        {
            noteIn = (float) sr / wave.period;
            noteOut = (float) (sr / step);
        }
        return step;
    }

    /** How far the first voice was moved at this place. The others get there later, when it may have gone on already. */
    float bendAt (double place) const noexcept
    {
        const Led* nearest = &led[(size_t) (leading % (std::int64_t) led.size())];
        for (const auto& l : led)
            if (std::abs (l.place - place) < std::abs (nearest->place - place))
                nearest = &l;
        return nearest->bend;
    }

    /** The heart of it: how far this wave is moved, in semitones (`bend`), and the vibrato that is added (`wobble`). */
    void tune (float sung, float seconds, double place, bool starts) noexcept
    {
        breath = 0.0f;
        float held, off = 0.0f;
        if (now.flutter)
        {
            note = chooser.next (sung, seconds, now.notes, now.trills);
            held = chooser.getHeld();
        }
        else
        {
            chooser.reset();
            const float around = path.sungAt (place);
            starts = starts || NotePath::breaks (sungBefore, around);
            sungBefore = around;
            singing = starts ? 0.0 : singing + seconds * sr;
            // Speed takes its time, so who can look ahead starts that much sooner and is there in time.
            const float glide = 0.001f * std::min (100.0f, 6.0f * now.speedMs);
            const double sooner = looksAhead() ? std::min (0.001 * sr * std::min (30.0f, now.speedMs), 0.5 * singing) : 0.0;
            path.look (path.onwards (place, sooner), glide);
            if (const int to = path.noteAt (place); to != note)
            {
                note = to;
                holding = 0.0f;
            }
            holding += seconds;
            held = holding;
            // A single wave that is far off the ones around it is what makes a voice rough, and no Speed is fast enough for it.
            if (around >= 0.0f && std::abs (sung - around) < 7.0f)
            {
                off = sung - around - juce::jlimit (-0.15f, 0.15f, sung - around);
                sung -= off;
                if (sooner > 0.0 && path.getSung() >= 0.0f)
                    sung = path.getSung();
            }
            // A vibrato stays as it was sung, but no wider than half a semitone each way: more is a wobble.
            const float keep = path.isVibrato() ? std::min (1.0f, 0.5f / std::max (0.01f, path.getDepth())) : 0.0f;
            swing += (1.0f - std::exp (-seconds / 0.012f)) * (keep * (path.getMiddle() - sung) - swing);
            if (path.isVibrato() || std::abs (swing) > 0.01f)
                sung += swing;
        }
        float out = (now.flutter ? (float) note : path.getWay()) - sung;
        if (! now.flutter)
        {
            // Whatever the voice does, it is held to its note, unless it slides a long way.
            const float wantedGrip = 1.0f - path.getSlide();
            grip = starts ? wantedGrip : grip + (1.0f - std::exp (-seconds / 0.012f)) * (wantedGrip - grip);
            const float furthest = looksAhead() ? 12.0f : 0.5f * widest + 1.1f; // who can't look ahead lets go of a voice that has left
            // A creaking voice is heard an octave lower from one wave to the next. That is no reason to pull it up. (A voice that
            // gets as far away by sliding there is.)
            fresh = std::abs (out - away) > 2.0f ? 0.02f : fresh - seconds;
            away = out;
            if (fresh > 0.0f || std::abs (out) < std::abs (out - octave))
                octave = out - NotePath::inOctave (out);
            out -= octave;
            out = grip * juce::jlimit (-furthest, furthest, out);
        }
        const auto corrected = [&] (float by) { return now.correct * std::copysign (std::max (0.0f, std::abs (by) - now.tolerance), by); };
        const float wanted = corrected (out);
        // Held notes: the vibrato comes in after about a fifth of a second, and from there on the pull is slower.
        const float settled = juce::jlimit (0.0f, 1.0f, (held - 0.12f) / 0.25f);
        if (const float share = juce::jlimit (0.0f, 1.0f, (100.0f - now.speedMs) / 60.0f); starts && ! now.flutter && share > 0.0f)
            bend += share * (corrected (grip * path.startsOff (0.002f * now.speedMs)) - bend); // a word can begin on its note
        const float ms = now.speedMs + 350.0f * now.humanize * now.humanize * settled;
        bend += (ms < 0.5f ? 1.0f : 1.0f - std::exp (-1000.0f * seconds / ms)) * (wanted - bend);
        shake = -now.correct * off;

        turn += seconds * now.vibratoHz * (1.0 + 0.06 * driftAt ((double) live.now() / sr * 2.0));
        turn -= std::floor (turn);
        if (held < seconds) // every note starts straight
            turn = 0.0;
        wobble = now.vibrato * juce::jlimit (0.0f, 1.0f, (held - 0.2f) / 0.35f) * (float) std::sin (juce::MathConstants<double>::twoPi * turn);
    }

    /** The most semitones from one of these notes to the next. */
    static float widestStep (int allowed) noexcept
    {
        int widest = 0, last = -1;
        for (int k = 0; k < 24; ++k)
            if (NoteChooser::isAllowed (k, allowed) || (allowed & NoteChooser::anyNote) == 0)
            {
                widest = last >= 0 ? std::max (widest, k - last) : 0;
                last = k;
            }
        return (float) widest;
    }

    /** Is it known what comes next? In Live it isn't. */
    bool looksAhead() const noexcept { return late > 0.1 * sr; }

    void forget() noexcept
    {
        chooser.reset();
        note = -1;
        holding = swing = octave = away = fresh = 0.0f;
    }

    void playVoice (int number, float* left, float* right, int n, std::int64_t begin) noexcept
    {
        const auto v = (size_t) number;
        // Two harmonies stand a little to either side.
        const float pan = number == 0 ? 0.0f : number == 1 ? -0.45f : 0.45f;
        const float l = number == 0 ? 1.0f : std::sqrt (1.0f - pan), r = number == 0 ? 1.0f : std::sqrt (1.0f + pan);
        const float from = number == 0 ? 1.0f : levels[v] * gain, slope = number == 0 ? 0.0f : (level[v].now * gainTo - from) / (float) chunk;
        const auto within = (float) (begin % chunk);
        float* const both[] { left, right };
        const LeftRight out (both, 2);
        for (auto& g : voices[v].grains)
        {
            if (! g.on)
                continue;
            const int a = std::max (0, (int) std::ceil (std::max (g.start - (double) begin, -1.0)));
            const int b = std::min (n, (int) std::ceil (std::min (g.end - (double) begin, (double) n)));
            const double coming = 1.0 / g.fadeIn, going = 1.0 / g.fadeOut;
            const auto fadeAt = [&] (int i)
            {
                const double t = (double) (begin + i);
                return g.gain * soft ((t - g.start) * coming) * soft ((g.end - t) * going) * (from + slope * (within + (float) i));
            };
            const double shift = g.place - g.origin;
            if (a < b && juce::exactlyEqual (g.speed, 1.0) && shift <= -SoundMemory::reach)
            {
                const SoundMemory::Row row (live, (double) (begin + a) + shift, g.filter);
                for (int i = a; i < b; ++i)
                {
                    const float fade = fadeAt (i);
                    out.set (i, out[i] + Four (l * fade, r * fade) * row[i - a]);
                }
            }
            else
                for (int i = a; i < b; ++i)
                {
                    const double t = (double) (begin + i);
                    const float fade = fadeAt (i);
                    const Four x = live.read (std::min (g.place + (t - g.origin) * g.speed, t - SoundMemory::reach), g.filter);
                    out.set (i, out[i] + Four (l * fade, r * fade) * x);
                }
            g.on = (double) (begin + n) < g.end;
        }
    }

    static float soft (double x) noexcept
    {
        if (x >= 1.0)
            return 1.0f;
        const auto y = (float) std::max (0.0, x);
        return y * y * (3.0f - 2.0f * y);
    }

    double sr = 48000.0;
    int late = 1440, wantedLate = 1440;
    SoundMemory live;
    WaveMarks marks;
    LoudnessMatch match;
    float gain = 1.0f, gainTo = 1.0f;
    std::array<Voice, maxVoices> voices {};
    std::array<int, 2> intervals { 12, 12 };
    std::array<Glide, maxVoices> level {};      // per chunk
    std::array<float, maxVoices> levels {};     // where it was a chunk ago
    NoteChooser chooser;
    NotePath path;
    std::int64_t told = 0; // finds that `path` knows
    float holding = 0.0f, swing = 0.0f, sungBefore = -1.0f;
    double singing = 0.0; // samples since the last breath or consonant
    float widest = 1.0f; // semitones
    float octave = 0.0f; // 12 or -12 while the note is heard that far off
    float away = 0.0f, fresh = 0.0f; // from the note, and more than 0 just after the voice or the note went somewhere else at once
    float grip = 1.0f; // 0..1: how firmly the voice is held to its note
    int note = -1;
    float bend = 0.0f, shake = 0.0f, wobble = 0.0f, breath = 0.0f;
    double turn = 0.0; // of the vibrato
    struct Led
    {
        double place = 0.0;
        float bend = 0.0f;
    };
    std::array<Led, 32> led {}; // what the first voice did last
    std::int64_t leading = 0;
    float noteIn = 0.0f, noteOut = 0.0f;
    Settings now;
    bool first = true;
};

} // namespace afax::dsp
