#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** Plays the last beat, half bar, bar or two bars again, in time with the song (Peikko).

    When it does follows from the song position, so a bounce sounds like the playback. Only Hold starts
    at once: it holds on to the last length of the song that has gone by, whatever the time is.

    A repeat is remembered like the song itself. So the next one after it is the same sound once more, however
    often it comes, and always one length back. Where a piece starts, the sounds cross over just before the beat and
    not on it, which leaves the attack of whatever comes on the beat whole.

    It can also cut the song into notes and play some of them in place of others (Shuffle). */
class BarRepeat
{
public:
    enum Length { off, beat, halfBar, bar, twoBars };
    enum When { everyOther, everyFourth, threeOfFour, endOfFourBars, endOfEightBars, hold };

    static const juce::StringArray& lengthNames()
    {
        static const juce::StringArray names { "Off", "Last Beat", "Last Half Bar", "Last Bar", "Last 2 Bars" };
        return names;
    }
    static const juce::StringArray& whenNames()
    {
        static const juce::StringArray names { "Every 2nd Time", "Every 4th Time", "3 Times out of 4", "End of 4 Bars", "End of 8 Bars", "Hold" };
        return names;
    }

    struct Settings
    {
        int length = off, when = everyOther;
        double shuffleNote = 0.0; // in beats; 0: no shuffle
        float shuffle = 0.0f;     // 0..1, how many of the notes are swapped
        double bpm = 120.0, beats = 0.0;           // tempo, and song position of the first sample in quarter notes
        double barLength = 4.0, barOffset = 0.0;   // a bar in quarter notes, and where one of them starts
        bool playing = false;                      // the host's transport
    };

    static constexpr double longest = 8.0; // seconds. Two bars are longer than that below 60 BPM: then the last one comes twice.

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = (std::int64_t) std::ceil ((longest + 0.1) * sr);
        for (auto& side : sides)
            side.assign ((size_t) size, 0.0f);
        fadeLength = juce::roundToInt (0.008 * sr);
        reset();
    }
    void release() { sides = {}; }

    void reset() noexcept
    {
        for (auto& side : sides)
            std::fill (side.begin(), side.end(), 0.0f);
        written = 0;
        since = from = oldFrom = soundSince = pause = 0;
        lastSound = lastTrace = none;
        delay = oldDelay = 0;
        fadeLeft = 0;
        piece = none;
        holding = shuffled = wasRepeat = wasPlaying = false;
        expected = 0.0;
        both = in2 = out2 = 0.0f;
        likeness.store (1.0f);
        repeating.store (false);
        reach.store (0.0);
    }

    /** `right` may be null. */
    void process (float* left, float* right, int n, const Settings& s) noexcept { run (left, right, n, s); }
    /** `n` samples of silence that the effect rested through. */
    void rest (int n, const Settings& s) noexcept { run (nullptr, nullptr, n, s); }

    /** Nothing that has been heard is still to come. */
    bool canRest() const noexcept { return (double) (written - lastTrace) > (reach.load (std::memory_order_relaxed) + 0.05) * sr; }

    /** The last sound may come back after so many seconds. Any thread. */
    double getReach() const noexcept { return reach.load (std::memory_order_relaxed); }
    /** What plays now has been heard before. Any thread. */
    bool isRepeating() const noexcept { return repeating.load (std::memory_order_relaxed); }
    /** How much what plays has in common with what comes in: 1 all, 0 nothing. */
    float getLikeness() const noexcept { return likeness.load (std::memory_order_relaxed); }

    /** The length of a repeat in quarter notes. Where the bar isn't made of whole ones, as in 7/8, a beat is an eighth. */
    static double beatsOf (int length, double barLength) noexcept
    {
        const bool whole = std::abs (barLength - std::round (barLength)) < 1.0e-6;
        return length == beat ? (whole ? 1.0 : 0.5) : length == halfBar ? 0.5 * barLength : length == bar ? barLength : 2.0 * barLength;
    }

    /** Is the piece that is `t` quarter notes into the song a repeat? */
    static bool repeatsAt (int when, double t, double length, double barLength) noexcept
    {
        auto within = [&] (double span) { return t - span * std::floor (t / span) >= span - length - 1.0e-6; };
        const auto k = (std::int64_t) std::floor (t / length + 1.0e-6);
        switch (when)
        {
            case everyOther:     return (k & 1) == 1;
            case everyFourth:    return (k & 3) == 3;
            case threeOfFour:    return (k & 3) != 0;
            case endOfFourBars:  return within (4.0 * barLength);
            case endOfEightBars: return within (8.0 * barLength);
            default:             return true;
        }
    }

private:
    static constexpr int step = 32;
    static constexpr std::int64_t none = -(std::int64_t (1) << 60);

    void run (float* left, float* right, int n, const Settings& s) noexcept
    {
        const double perSample = s.bpm / (60.0 * sr);
        // The host has gone to another place, or its transport was switched on or off: what was heard before that is another story.
        const bool started = s.playing != wasPlaying;
        if (started || std::abs (s.beats - expected) > 0.05)
        {
            since = written;
            piece = none;
            holding = holding && ! started;
        }
        wasPlaying = s.playing;
        expected = s.beats + n * perSample;

        const bool on = s.length != off, cuts = s.shuffleNote > 0.0 && s.shuffle > 0.001f;
        const double barLength = s.barLength >= 0.5 && s.barLength <= 32.0 ? s.barLength : 4.0;
        const double length = on ? beatsOf (s.length, barLength) : 0.0;
        double back = std::round (length / perSample);
        while (back > longest * sr)
            back = std::round (0.5 * back);
        reach.store (juce::jmin (longest, juce::jmax (back / sr, cuts ? furthest (s, barLength) * 60.0 / s.bpm : 0.0)), std::memory_order_relaxed);

        for (int done = 0; done < n;)
        {
            int k = juce::jmin (n - done, step - (int) (written % step));
            if (on || cuts)
            {
                // A little ahead of the beat, so that every change is over when it comes.
                const double t = s.beats - s.barOffset + (done + early()) * perSample;
                if (fadeLeft == 0)
                    decide (s, t, on, cuts, length, barLength, (std::int64_t) back, perSample);
                // The next piece may start within this run.
                for (double note : { on ? length : 0.0, cuts ? s.shuffleNote : 0.0, cuts ? barLength : 0.0 })
                    if (note > 0.0)
                    {
                        const double left2 = (note * (std::floor (t / note + hair) + 1.0) - t) / perSample;
                        k = juce::jlimit (1, k, (int) std::ceil (left2 - 0.01));
                    }
            }
            else
            {
                holding = false;
                piece = none;
                if (fadeLeft == 0)
                    goTo (0);
            }
            if (fadeLeft > 0)
                k = juce::jmin (k, fadeLeft);
            play (left != nullptr ? left + done : nullptr, right != nullptr ? right + done : nullptr, k);
            done += k;
        }
        repeating.store (delay > 0, std::memory_order_relaxed);
        likeness.store (delay > 0 || fadeLeft > 0 ? alike() : 1.0f, std::memory_order_relaxed);
    }

    double early() const noexcept { return 0.012 * sr; }

    /** What the piece that starts here plays, `t` quarter notes into the song. */
    void decide (const Settings& s, double t, bool on, bool cuts, double length, double barLength, std::int64_t back, double perSample) noexcept
    {
        if (on && s.when == hold)
        {
            // It needs a whole length to hold on to. If there was only silence for so long, that starts with the first sound.
            const auto start = pause >= back ? juce::jmax (since, soundSince) : since;
            holding = holding || (written - start + juce::roundToInt (early()) >= back && written - lastSound < back);
            piece = none;
            if (holding)
                return goTo (back);
        }
        else
            holding = false;

        const bool repeats = on && s.when != hold;
        const auto part = repeats ? (std::int64_t) std::floor (t / length + hair) : 0, note = cuts ? (std::int64_t) std::floor (t / s.shuffleNote + hair) : 0;
        const auto number = ((((part * 64 + s.length) * 8 + s.when) * 1024 + (note & 1023)) * 2 + (cuts ? 1 : 0));
        if (number == piece)
            return;
        // Whatever repeats must have been heard from its start, not from the middle of the song before a jump.
        const auto heard = written - since + juce::roundToInt (early()) + 2;
        const bool same = repeats && delay > 0 && ! shuffled && part == lastPart;
        lastPart = part;
        piece = number;
        if (same)
            return;
        if (repeats && repeatsAt (s.when, t + hair, length, barLength) && heard >= back)
            return goTo (back);
        if (cuts)
            if (const int far = swapped (s, note, t, barLength); far > 0)
                if (const auto wanted = std::llround (far * s.shuffleNote / perSample); wanted <= juce::jmin (heard, (std::int64_t) (longest * sr)))
                    return goTo (wanted, true);
        goTo (0);
    }

    /** How far back a swapped note may come from, in quarter notes: half a bar, and two notes at least. */
    static double furthest (const Settings& s, double barLength) noexcept { return juce::jmax (2.0 * s.shuffleNote, 0.5 * barLength); }

    /** How many notes back the one that plays here comes from. The first one of each bar stays. */
    int swapped (const Settings& s, std::int64_t note, double t, double barLength) const noexcept
    {
        const double inBar = t - barLength * std::floor (t / barLength + hair);
        if (inBar < s.shuffleNote - 1.0e-6 || 0.5f * (randomAt (3 * note + 1) + 1.0f) >= s.shuffle)
            return 0;
        const int most = juce::jmax (2, (int) (furthest (s, barLength) / s.shuffleNote + 1.0e-6));
        return 1 + juce::jmin (most - 1, (int) (0.5f * (randomAt (3 * note + 2) + 1.0f) * (float) most));
    }

    /** From here on it plays what was heard `samples` ago; 0 is the song itself. */
    void goTo (std::int64_t samples, bool isShuffled = false) noexcept
    {
        const bool wasShuffled = std::exchange (shuffled, isShuffled);
        if (samples == delay && (samples == 0 || isShuffled == wasShuffled))
            return;
        if (delay == 0 && fadeLeft == 0)
            both = in2 = out2 = 0.0f;
        wasRepeat = delay > 0 && ! wasShuffled;
        oldDelay = delay;
        oldFrom = from;
        delay = samples;
        from = since;
        fadeLeft = fadeLength;
        cross = likenessOfPieces();
    }

    /** How alike the two sounds are that cross over now. */
    float likenessOfPieces() const noexcept
    {
        if (delay == 0)
            return alike(); // to what comes in, which isn't remembered while it isn't heard
        float xy = 0.0f, xx = 1.0e-9f, yy = 1.0e-9f;
        for (std::int64_t i = juce::roundToInt (0.02 * sr); i > 0; i -= 2)
            for (int side = 0; side < 2; ++side)
            {
                const float x = at (side, written - i - oldDelay), y = at (side, written - i - delay);
                xy += x * y;
                xx += x * x;
                yy += y * y;
            }
        return juce::jlimit (0.0f, 1.0f, xy / std::sqrt (xx * yy));
    }

    float alike() const noexcept { return juce::jlimit (0.0f, 1.0f, (both + 1.0e-9f) / (std::sqrt (in2 * out2) + 1.0e-9f)); }

    void play (float* left, float* right, int n) noexcept
    {
        const bool plain = delay == 0 && fadeLeft == 0, isRepeat = delay > 0 && ! shuffled;
        const float share = isRepeat ? 1.0f : 0.0f, shareBefore = wasRepeat ? 1.0f : 0.0f;
        const float slow = 1.0f / (0.1f * (float) sr);
        auto *ringL = sides[0].data(), *ringR = sides[1].data();
        auto to = (size_t) (written % size), now = placeOf (delay), before = placeOf (oldDelay);
        float loudest = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float l = left != nullptr ? left[i] : 0.0f, r = right != nullptr ? right[i] : l;
            float a = l, b = r, keepL = l, keepR = r;
            if (! plain)
            {
                if (delay > 0)
                {
                    const bool there = written + i - delay >= from; // nothing from before a jump
                    a = there ? ringL[now] : 0.0f;
                    b = there ? ringR[now] : 0.0f;
                }
                keepL += share * (a - l);
                keepR += share * (b - r);
                if (fadeLeft > 0)
                {
                    const bool there = written + i - oldDelay >= oldFrom;
                    const float x = 1.0f - (float) fadeLeft / (float) fadeLength, y = x * x * (3.0f - 2.0f * x);
                    const float all = 1.0f / std::sqrt (1.0f - 2.0f * (1.0f - cross) * y * (1.0f - y)); // two sounds that have nothing in common need more
                    const float oldL = oldDelay == 0 ? l : there ? ringL[before] : 0.0f, oldR = oldDelay == 0 ? r : there ? ringR[before] : 0.0f;
                    a = all * (y * a + (1.0f - y) * oldL);
                    b = all * (y * b + (1.0f - y) * oldR);
                    // What is remembered has to cross over too, or the seam would come back as a click.
                    if (isRepeat != wasRepeat)
                    {
                        keepL = all * (y * keepL + (1.0f - y) * (l + shareBefore * (oldL - l)));
                        keepR = all * (y * keepR + (1.0f - y) * (r + shareBefore * (oldR - r)));
                    }
                    --fadeLeft;
                }
                both += slow * (l * a + r * b - both);
                in2 += slow * (l * l + r * r - in2);
                out2 += slow * (a * a + b * b - out2);
                if (left != nullptr)
                    left[i] = a;
                if (right != nullptr)
                    right[i] = b;
            }
            ringL[to] = keepL;
            ringR[to] = keepR;
            loudest = juce::jmax (loudest, std::abs (ringL[to]), std::abs (ringR[to]));
            for (auto* place : { &to, &now, &before })
                if (++*place == (size_t) size)
                    *place = 0;
        }
        written += n;
        if (loudest > 1.0e-7f)
            lastTrace = written;
        if (loudest > 1.0e-3f) // -60 dB
        {
            if (written - n - lastSound > (std::int64_t) sr)
            {
                pause = written - n - lastSound;
                soundSince = written - n;
            }
            lastSound = written;
        }
    }

    /** Where in the memory lies what was heard `back` samples before the next one. */
    size_t placeOf (std::int64_t back) const noexcept { return (size_t) (((written - back) % size + size) % size); }
    float at (int side, std::int64_t place) const noexcept { return place < 0 || place <= written - size ? 0.0f : sides[(size_t) side][(size_t) (place % size)]; }

    static constexpr double hair = 1.0e-6; // so that rounding never puts a beat into the wrong sample

    double sr = 48000.0;
    std::array<std::vector<float>, 2> sides;
    std::int64_t size = 1, written = 0;
    std::int64_t since = 0;                          // the song has been playing without a jump from here on
    std::int64_t lastSound = none;                   // when it was last louder than -60 dB
    std::int64_t soundSince = 0, pause = 0;          // when the last long pause was over, and how long it was
    std::int64_t lastTrace = none;                   // the last sample that wasn't silent
    std::int64_t delay = 0, oldDelay = 0;            // what plays, and what fades away under it
    std::int64_t from = 0, oldFrom = 0;              // and the first place that belongs to it
    int fadeLength = 384, fadeLeft = 0;
    float cross = 1.0f;
    std::int64_t piece = none, lastPart = none;
    double expected = 0.0;
    bool holding = false, shuffled = false, wasRepeat = false, wasPlaying = false;
    float both = 0.0f, in2 = 0.0f, out2 = 0.0f;
    std::atomic<float> likeness { 1.0f };
    std::atomic<bool> repeating { false };
    std::atomic<double> reach { 0.0 };
};

} // namespace afax::dsp
