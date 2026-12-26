#pragma once

#include "DspCore.h"
#include "Meter.h"
#include <limits>

namespace afax::dsp
{

/** Plays the last beat, half bar, bar or two bars again, in time with the song: for as long as it is
    switched on, or at the same place in every phrase.

    What has just been heard comes again exactly one length later, so a beat 2 is always replaced by a beat 2.
    While a short piece goes round, the memory listens to what comes out instead of what comes in: the piece can
    go on for ever, without a change, and needs no more memory than its own length.

    Every change is a short crossfade that is over just before the beat, so each attack stays whole. */
class BarRepeat
{
public:
    enum Length { off, beat, halfBar, bar, twoBars };
    enum When { untilOff, lastBeat, lastHalf, everyOther, lastTwoOfFour, lastOfFour, lastOfEight };

    static const juce::StringArray& lengthNames()
    {
        static const juce::StringArray names { "Off", "Last Beat", "Last Half Bar", "Last Bar", "Last 2 Bars" };
        return names;
    }
    static const juce::StringArray& whenNames()
    {
        static const juce::StringArray names { "Until Off", "Last Beat of Bar", "Last Half of Bar", "Every 2nd Bar", "Last 2 Bars of 4", "Last Bar of 4", "Last Bar of 8" };
        return names;
    }

    struct Settings
    {
        int length = off, when = untilOff;
        double bpm = 120.0, beats = 0.0; // the place in the song that the first sample comes from
        Meter meter;
    };

    enum class State { idle, waiting, repeating };

    static constexpr double longest = 8.2; // seconds: two bars at 60 BPM

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = (std::int64_t) std::ceil (longest * sr);
        for (auto& side : sides)
            side.assign ((size_t) size, 0.0f);
        reset();
    }

    void release() { sides = {}; }

    void reset() noexcept
    {
        for (auto& side : sides)
            std::fill (side.begin(), side.end(), 0.0f);
        clock = 0;
        write = 0;
        wasPlaying = false;
        pos = offset = 0.0;
        forget();
        repeating = keeping = false;
        delay = oldDelay = 0;
        fade = 1.0f;
        owed = 0.0;
        state.store (State::idle);
        playsNow.store (off);
    }

    /** `right` may be missing. */
    void process (float* left, float* right, int n, const Settings& s) noexcept
    {
        run (n, s, [&] (int from, int count)
        {
            if (! repeating && fade >= 1.0f)
                for (int i = from; i < from + count; ++i)
                    push (left[i], right != nullptr ? right[i] : left[i]);
            else
                for (int i = from; i < from + count; ++i)
                {
                    const float in[2] { left[i], right != nullptr ? right[i] : left[i] };
                    float out[2] { heard (0, delay, in[0]), heard (1, delay, in[1]) };
                    if (fade < 1.0f)
                    {
                        const float a = fade * fade * (3.0f - 2.0f * fade), b = 1.0f - a;
                        const float even = 1.0f / std::sqrt (1.0f - a * b); // the two are half alike, or so
                        for (int ch = 0; ch < 2; ++ch)
                            out[ch] = even * (a * out[ch] + b * heard (ch, oldDelay, in[ch]));
                        fade = std::min (1.0f, fade + 1.0f / (float) (fadeSeconds * sr));
                    }
                    if (keeping)
                        push (out[0], out[1]);
                    else
                        push (in[0], in[1]);
                    left[i] = out[0];
                    if (right != nullptr)
                        right[i] = out[1];
                }
        });
    }

    /** `n` samples of silence that the effect rested through. */
    void rest (int n, const Settings& s) noexcept
    {
        run (n, s, [this] (int, int count)
        {
            for (int i = 0; i < count; ++i)
                push (0.0f, 0.0f);
            fade = std::min (1.0f, fade + (float) count / (float) (fadeSeconds * sr));
        });
    }

    /** Nothing is left in here that could still be heard. */
    bool isSilent (int length) const noexcept { return length == off && ! repeating ? true : clock - lastSound > size; }

    bool isRepeating() const noexcept { return repeating; }

    // Any thread.
    State getState() const noexcept { return state.load (std::memory_order_relaxed); }
    /** What fits into the memory at this tempo: below 60 BPM one bar instead of two. */
    Length getLength() const noexcept { return playsNow.load (std::memory_order_relaxed); }

    /** The part of a phrase in which it repeats, in quarter notes: how often it comes, where it starts and how long it is. */
    struct Window { double every, from, length; };
    static Window windowFor (int when, const Meter& m) noexcept
    {
        switch (when)
        {
            case lastBeat:      return { m.bar, m.bar - m.beat, m.beat };
            case lastHalf:      return { m.bar, m.bar - m.halfBar(), m.halfBar() };
            case everyOther:    return { 2.0 * m.bar, m.bar, m.bar };
            case lastTwoOfFour: return { 4.0 * m.bar, 2.0 * m.bar, 2.0 * m.bar };
            case lastOfFour:    return { 4.0 * m.bar, 3.0 * m.bar, m.bar };
            case lastOfEight:   return { 8.0 * m.bar, 7.0 * m.bar, m.bar };
            default:            return { m.bar, 0.0, m.bar };
        }
    }

private:
    static constexpr int step = 16; // it decides this often, in samples
    static constexpr double fadeSeconds = 0.008, lead = 0.0095; // over a millisecond before the beat
    static constexpr double reach = 0.060; // a switch that is turned this shortly before a beat means the beat

    static double lengthOf (int length, const Meter& m) noexcept
    {
        return length == beat ? m.beat : length == halfBar ? m.halfBar() : length == bar ? m.bar : 2.0 * m.bar;
    }

    template <typename Play>
    void run (int n, const Settings& s, Play&& play) noexcept
    {
        const double perBeat = 60.0 * sr / juce::jlimit (10.0, 999.0, s.bpm);
        const double perSample = follow (n, s, perBeat);
        int wanted = s.length;
        while (wanted > beat && lengthOf (wanted, s.meter) * perBeat > (double) size)
            --wanted;
        if (wanted != off && lengthOf (wanted, s.meter) * perBeat > (double) size)
            wanted = off;
        const bool idle = wanted == off && ! repeating;
        if (idle)
            current = off;
        // A silence of that length ends whatever was there before.
        longSilence = (std::int64_t) (std::min ((double) size, lengthOf (wanted == off ? (int) bar : wanted, s.meter) * perBeat));
        for (int done = 0; done < n;)
        {
            const int within = (int) (clock % step), count = std::min (n - done, step - within);
            if (within == 0 && ! idle && fade >= 1.0f) // one change after the other
                decide (s, wanted, perBeat, pos + done * perSample);
            play (done, count);
            done += count;
        }
        pos += n * perSample;
        const bool asks = wanted != off && s.meter.playing;
        state.store (repeating ? State::repeating : asks && s.when == untilOff ? State::waiting : State::idle, std::memory_order_relaxed);
        playsNow.store ((Length) wanted, std::memory_order_relaxed);
    }

    /** Keeps an eye on the host's place in the song. Returns how far a sample gets in it. */
    double follow (int n, const Settings& s, double perBeat) noexcept
    {
        const double perSample = 1.0 / perBeat;
        if (s.meter.playing != wasPlaying)
        {
            wasPlaying = s.meter.playing;
            forget();
            offset = 0.0;
            pos = s.beats;
        }
        const double apart = s.beats + offset - pos;
        if (std::abs (apart) * perBeat > 0.020 * sr) // it jumps
        {
            const double bars = apart / s.meter.bar;
            const bool whole = std::abs (bars - std::round (bars)) * s.meter.bar * perBeat < 0.005 * sr;
            if (whole && bars < 0.0 && -bars < windowFor (s.when, s.meter).every / s.meter.bar - 0.5)
                offset -= std::round (bars) * s.meter.bar; // a short loop goes round: count on, or bar 4 would never come
            else
                offset = 0.0;
            if (! whole)
                forget();
            pos = s.beats + offset;
        }
        else if (std::abs (apart) < 1.0e-6)
            pos = s.beats + offset;
        else // some hosts count in rough steps: no beat may come twice
            return perSample + juce::jlimit (-0.5 * perSample, 0.5 * perSample, 0.1 * apart / std::max (1, n));
        return perSample;
    }

    /** What came before has nothing to do with what comes now. */
    void forget() noexcept
    {
        since = clock;
        firstSound = clock;
        lastSound = std::numeric_limits<std::int64_t>::min() / 2;
        window = none;
        letGo = true;
    }

    void decide (const Settings& s, int wanted, double perBeat, double place) noexcept
    {
        const double ahead = place - s.meter.shift + lead * sr / perBeat + 1.0e-6;
        const bool broken = std::exchange (letGo, false);
        if (broken && repeating)
            stop();
        if (! s.meter.playing || (wanted == off && ! repeating))
            return;

        const double beats = ahead / s.meter.beat, toLine = (std::floor (beats) + 1.0 - beats) * s.meter.beat * perBeat;
        const auto line = (std::int64_t) std::floor (beats);
        const bool newLine = line != lastLine;
        lastLine = line;
        const bool changed = wanted != current || s.when != currentWhen;
        const bool aboutToTurn = toLine < reach * sr;

        if (wanted == off || s.when == untilOff)
        {
            if (changed && aboutToTurn && ! broken)
                return; // on the beat, then
            current = wanted;
            currentWhen = s.when;
            window = none;
            if (wanted == off)
                return stop();
            const double exact = lengthOf (wanted, s.meter) * perBeat;
            if (repeating && ! changed)
                return keepTime (exact, newLine, lengthOf (wanted, s.meter) / s.meter.beat);
            const auto wait = (std::int64_t) (exact - lead * sr);
            if ((repeating && keeping) || (! aboutToTurn && clock - since >= wait && clock - firstSound >= wait && clock - lastSound < wait))
                start (exact, true);
            return;
        }

        const auto w = windowFor (s.when, s.meter);
        const double round = std::floor (ahead / w.every), t = ahead - round * w.every;
        const auto now = t >= w.from ? (std::int64_t) round : none;
        const double exact = lengthOf (wanted, s.meter) * perBeat;
        if (now == window && ! changed)
        {
            if (repeating && keeping)
                keepTime (exact, newLine, lengthOf (wanted, s.meter) / s.meter.beat);
            return;
        }
        window = now;
        current = wanted;
        currentWhen = s.when;
        if (now == none)
            return stop();
        // Decided once for each time: there has to be something to play again, all of it from this place
        // in the song, give or take a hundredth of a second by which the host may be off.
        const auto length = (std::int64_t) exact;
        if ((double) (clock - since) >= exact - (lead + 0.010) * sr && clock - lastSound < length)
            start (exact, lengthOf (wanted, s.meter) < w.length - 1.0e-6);
        else
            stop();
    }

    void start (double exact, bool keepIt) noexcept
    {
        owed = 0.0;
        tempoWas = exact;
        evening = false;
        repeating = true;
        keeping = keepIt;
        turnTo ((int) std::min ((double) size, std::round (exact)));
    }

    void stop() noexcept
    {
        repeating = keeping = false;
        turnTo (0);
    }

    /** A beat is hardly ever a whole number of samples long, and the tempo may change while a piece goes round. */
    void keepTime (double exact, bool newLine, double beatsLong) noexcept
    {
        if (! newLine)
            return;
        const auto turn = [this] (double to) { turnTo ((int) std::min ((double) size, std::round (to))); };
        if (std::abs (exact - tempoWas) > 0.5)
        {
            tempoWas = exact;
            owed = 0.0;
            evening = false;
            return turn (exact);
        }
        owed += (exact - (double) delay) / beatsLong;
        if (evening && std::abs (owed) < 0.0001 * sr) // one round of another length made up for it
        {
            evening = false;
            turn (exact);
        }
        else if (! evening && std::abs (owed) > 0.0005 * sr)
        {
            evening = true;
            turn (exact + owed);
        }
    }

    void turnTo (int newDelay) noexcept
    {
        if (newDelay == delay)
            return;
        oldDelay = delay;
        delay = newDelay;
        fade = 0.0f;
    }

    float heard (int ch, int behind, float in) const noexcept
    {
        if (behind == 0)
            return in;
        const auto at = write - behind;
        return sides[(size_t) ch][(size_t) (at < 0 ? at + size : at)];
    }

    void push (float l, float r) noexcept
    {
        sides[0][(size_t) write] = l;
        sides[1][(size_t) write] = r;
        if (++write >= size)
            write = 0;
        if (std::max (std::abs (l), std::abs (r)) > 1.0e-4f)
        {
            if (clock - lastSound > longSilence)
                firstSound = clock;
            lastSound = clock;
        }
        ++clock;
    }

    static constexpr std::int64_t none = std::numeric_limits<std::int64_t>::min();

    double sr = 48000.0;
    std::array<std::vector<float>, 2> sides;
    std::int64_t size = 0, write = 0, clock = 0;
    std::int64_t since = 0, firstSound = 0, lastSound = 0, longSilence = 0; // on `clock`: the song started or jumped, and what there was to hear
    bool wasPlaying = false, letGo = false;
    double pos = 0.0, offset = 0.0; // the place in the song, and how much of it are rounds of a loop
    int current = off, currentWhen = untilOff;
    std::int64_t window = none, lastLine = none;
    bool repeating = false, keeping = false; // keeping: the memory hears what comes out
    int delay = 0, oldDelay = 0;             // in samples; 0 is the sound itself
    double owed = 0.0, tempoWas = 0.0;       // how many samples too short all rounds so far were
    bool evening = false;
    float fade = 1.0f;
    std::atomic<State> state { State::idle };
    std::atomic<Length> playsNow { off };
};

} // namespace afax::dsp
