#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** A machine wearing out (Löyly's Worn). The top end sags and comes back, a little differently on
    each side, the lows thin out, the tape loses contact now and then, and near the end the
    connection itself flickers. */
class Wear
{
public:
    void reset() noexcept
    {
        now = 0.0f;
        clock = 0.0;
        rng = {};
        left = 0;
        held = level = { 1.0f, 1.0f };
        clearFilters();
        countdown = 0;
        fresh = true;
    }

    /** `amount` 0..1. Costs nothing at 0. `turns` (EffectBase::turnsAt): the machine has to fail at the same moments at
        every sample rate, so it throws its dice that many times as rarely. */
    void process (juce::AudioBuffer<float>& b, int n, int numChannels, float amount, double sampleRate, int turns) noexcept
    {
        if (amount <= 0.0f && now <= 0.0f)
        {
            fresh = false;
            return;
        }
        if (now <= 0.0f) // it starts, without what it heard when it last ran
            clearFilters();
        if (fresh)
            now = amount;
        fresh = false;
        const Pace pace = paceFor (sampleRate, turns);
        for (int i = 0; i < n; ++i)
        {
            goOn (pace, amount);
            const float makeup = 1.0f + 0.68f * now * now; // about what the duller top and the gaps take away
            const float in = std::min (1.0f, now * 12.0f); // fades in, because even a wide-open filter changes the sound
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& x = b.getWritePointer (ch)[i];
                const float y = bottom.highPass (top[1].lowPass (top[0].lowPass (x, ch), ch), ch) * level[(size_t) ch] * makeup;
                x += in * (y - x);
            }
        }
    }

    /** `n` samples of silence that the effect rested through. */
    void rest (int n, float amount, double sampleRate, int turns) noexcept
    {
        if (now > 0.0f)
            for (const Pace pace = paceFor (sampleRate, turns); n > 0; --n)
                goOn (pace, amount);
    }

private:
    void clearFilters() noexcept
    {
        for (auto& f : top)
            f.reset();
        bottom.reset();
    }

    static constexpr int controlStep = 16;
    struct Pace { float glide, edge; double sampleRate; int every; };
    static Pace paceFor (double sampleRate, int turns) noexcept
    {
        return { 1.0f / (0.05f * (float) sampleRate), 1.0f - msToCoeff (9.0f, sampleRate), sampleRate, turns * controlStep };
    }

    /** One sample on: what fails now, and how far it has got. */
    void goOn (const Pace& pace, float amount) noexcept
    {
        now += juce::jlimit (-pace.glide, pace.glide, amount - now);
        if (--countdown < 0)
        {
            countdown = pace.every - 1;
            update (pace.sampleRate, pace.every);
        }
        for (size_t ch = 0; ch < 2; ++ch)
            level[ch] += pace.edge * (held[ch] - level[ch]);
    }

    void update (double sampleRate, int samples) noexcept
    {
        const float w = now, seconds = (float) samples / (float) sampleRate;
        clock += seconds;
        auto chance = [this] { return 0.5f + 0.5f * rng.next(); };

        // Lost contact: more often and deeper as it wears.
        if (left > 0)
            left -= samples;
        else
        {
            held = { 1.0f, 1.0f };
            if (chance() < (0.05f + 1.7f * w * std::sqrt (w)) * seconds)
            {
                left = (int) ((0.03f + 0.27f * chance()) * (float) sampleRate);
                const float to = 1.0f - std::sqrt (w) * (0.45f + 0.5f * chance()), side = chance();
                held = { side < 0.2f ? 1.0f : to, side > 0.8f ? 1.0f : to };
            }
        }
        // A failing connector, from half way on.
        const float bad = std::max (0.0f, 2.0f * w - 1.0f), flicker = 1.0f - 0.6f * bad * std::max (0.0f, driftAt (17.0 * clock));

        // The top: always duller, and wandering; it goes first when contact is lost.
        const float shared = driftAt (0.7 * clock);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float sag = 0.5f + 0.5f * (0.6f * shared + 0.4f * driftAt (4000.0 * (ch + 1) + 1.1 * clock));
            const float hz = 24000.0f * std::exp2 (-w * (1.2f + 2.6f * sag) - 2.0f * (1.0f - level[(size_t) ch]));
            for (auto& f : top)
                f.setCutoff (ch, sampleRate, hz);
            if (left <= 0)
                held[(size_t) ch] = flicker;
        }
        bottom.setCutoff (sampleRate, 10.0f + 190.0f * w * w);
    }

    /** A one-pole low-pass with a cutoff for each side. */
    struct Side
    {
        void setCutoff (int ch, double sampleRate, float hz) noexcept { c[(size_t) ch] = 1.0f - std::exp (-twoPi * std::min (hz, 0.45f * (float) sampleRate) / (float) sampleRate); }
        float lowPass (float x, int ch) noexcept { return z[(size_t) ch] += c[(size_t) ch] * (x - z[(size_t) ch]); }
        void reset() noexcept { z = {}; }
        std::array<float, 2> c { 1.0f, 1.0f }, z {};
    };

    float now = 0.0f;
    double clock = 0.0;
    Noise rng;
    int left = 0, countdown = 0;
    std::array<float, 2> held { 1.0f, 1.0f }, level { 1.0f, 1.0f };
    std::array<Side, 2> top;
    OnePole bottom;
    bool fresh = true;
};

//==============================================================================
/** Glitches in time with the song (Murskaaja): stutters, tape stops, reversed slices and gates.
    Everything follows from the song position, so a bounce sounds like the playback, and every
    jump is a short crossfade. */
class BeatGlitch
{
public:
    enum Mode { off, stutter, tapeStop, reverse, gate };

    static const juce::StringArray& modeNames()
    {
        static const juce::StringArray names { "Off", "Stutter", "Tape Stop", "Reverse", "Gate" };
        return names;
    }
    static const juce::StringArray& whenNames()
    {
        static const juce::StringArray names { "All the Time", "Every 2nd Beat", "Last Beat", "Last 2 Beats", "Last Beat of 2 Bars", "Last Bar of 4", "Now and Then" };
        return names;
    }
    static const juce::StringArray& patternNames()
    {
        static const juce::StringArray names { "Straight", "Off-Beat", "Gallop", "Trance", "Stabs", "Double", "Broken", "Long and Short" };
        return names;
    }

    struct Settings
    {
        int mode = off, when = 0, pattern = 0;
        double slice = 0.25;             // in beats
        double bpm = 120.0, beats = 0.0; // of the first sample
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        ring.setMaxSamples ((int) std::ceil (4.0 * sr), 2);
        reset();
    }
    void release() { ring.release(); }
    void reset() noexcept
    {
        filled = rested = 0;
        segment = live;
        now = old = {};
        fade = 1.0f;
        open = 1.0f;
    }

    /** `n` samples of silence that the effect rested through. */
    void rest (int n) noexcept { rested = std::min (rested + n, 1 << 30); }

    void process (juce::AudioBuffer<float>& b, int n, int numChannels, const Settings& s) noexcept
    {
        if (rested > 0)
        {
            filled = 0; // what is in there is older than the rest
            // Every jump and every gate is over within 3 ms, so the last 4 ms of the rest tell where it would be without one.
            for (int i = -std::min (std::exchange (rested, 0), (int) (0.004 * sr)); i < 0; ++i)
            {
                follow (s, i);
                advance();
            }
        }
        if (s.mode == off && fade >= 1.0f && segment == live && open >= 1.0f)
        {
            filled = 0; // what was recorded long ago must not come back
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            follow (s, i);
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& x = b.getWritePointer (ch)[i];
                ring.push (ch, x);
                float y = read (ch, now, x);
                if (fade < 1.0f)
                    y = fade * y + (1.0f - fade) * read (ch, old, x);
                x = y * open;
            }
            ring.advance();
            advance();
        }
    }

    /** Is the glitch on at `pos` (beats), and where does its window start and how long is it? */
    static bool windowAt (int when, double pos, double& start, double& length) noexcept
    {
        const double beat = std::floor (pos);
        auto inBars = [&] (double every, double from, double len)
        {
            const double t = pos - every * std::floor (pos / every);
            start = pos - t + from;
            length = len;
            return t >= from;
        };
        start = beat;
        length = 1.0;
        switch (when)
        {
            case 1: return inBars (2.0, 1.0, 1.0);
            case 2: return inBars (4.0, 3.0, 1.0);
            case 3: return inBars (4.0, 2.0, 2.0);
            case 4: return inBars (8.0, 7.0, 1.0);
            case 5: return inBars (16.0, 12.0, 4.0);
            case 6: return randomAt ((std::int64_t) beat + 77) > 0.45f; // about every fourth beat
            default: return true;
        }
    }

    /** Whether step `step` of a gate pattern is open. */
    static bool gateOpen (int pattern, std::int64_t step) noexcept
    {
        static constexpr const char* patterns[] { "x.x.x.x.x.x.x.x.", "..xx..xx..xx..xx", "x.xxx.xxx.xxx.xx", "x.xx.xx.x.xx.x.x",
                                                  "x...x..x..x.x...", "xx.xxx.xxx.xxx.x", "x..x.xx...x.xx.x", "xxx.x.x.xxx.xx.x" };
        return patterns[juce::jlimit (0, (int) std::size (patterns) - 1, pattern)][(size_t) (((step % 16) + 16) % 16)] == 'x';
    }

private:
    struct Tap { double delay = 0.0, slope = 0.0; }; // samples behind, and how much further each sample
    static constexpr std::int64_t live = -1;

    /** Where to read at sample `i`, seen from the song position. */
    void follow (const Settings& s, int i) noexcept
    {
        const double perSample = s.bpm / (60.0 * sr);
        const double pos = s.beats + i * perSample + 1.0e-6; // a hair late, so rounding never puts an edge in the wrong sample
        std::int64_t id = live;
        Tap want;
        float gateTo = 1.0f;
        if (double start = 0.0, length = 1.0; s.mode != off && windowAt (s.when, pos, start, length))
            place (s, pos - start, start, length, 1.0 / std::max (1.0e-9, perSample), want, id, gateTo);

        if (id != segment)
        {
            old = now; // the last bit goes on under the new one while they cross
            segment = id;
            fade = 0.0f;
        }
        now = want;
        const float step = 1.0f / (0.002f * (float) sr);
        open += juce::jlimit (-step, step, gateTo - open);
    }
    void advance() noexcept
    {
        filled = std::min (filled + 1, ring.capacity() - 8);
        old.delay = std::max (0.0, old.delay + old.slope);
        fade = std::min (1.0f, fade + 1.0f / (0.003f * (float) sr));
    }

    void place (const Settings& s, double t, double start, double length, double samplesPerBeat, Tap& tap, std::int64_t& id, float& gateTo) const noexcept
    {
        const double slice = std::min (s.slice, length), longest = (double) ring.capacity() - 16.0;
        const auto window = (std::int64_t) std::llround (start * 16.0) * 4096;
        const auto k = (std::int64_t) std::floor (t / slice);
        switch (s.mode)
        {
            case stutter: // the first slice again and again
            {
                const auto fits = std::max<std::int64_t> (1, (std::int64_t) (longest / (slice * samplesPerBeat)));
                id = window + k + 1;
                tap.delay = std::round ((double) (k % (fits + 1)) * slice * samplesPerBeat);
                if (k == 0)
                    id = live; // still the sound itself
                break;
            }
            case reverse: // every slice plays the one before it backwards
                id = window + k + 1;
                tap.delay = std::min (longest, std::round (2.0 * (t - (double) k * slice) * samplesPerBeat)); // whole samples: nothing gets duller
                tap.slope = 2.0;
                break;
            case tapeStop: // the speed falls evenly to a standstill
            {
                const double x = t / length;
                id = window + 1;
                tap.delay = std::min (longest, 0.5 * t * x * samplesPerBeat);
                tap.slope = x;
                gateTo = (float) (1.0 - std::pow (x, 6.0));
                break;
            }
            case gate:
            {
                const double at = (start + t) / s.slice;
                const auto step = (std::int64_t) std::floor (at);
                gateTo = gateOpen (s.pattern, step) && (gateOpen (s.pattern, step + 1) || at - (double) step < 0.85) ? 1.0f : 0.0f;
                break;
            }
            default: break;
        }
    }

    float read (int ch, const Tap& tap, float x) const noexcept
    {
        if (tap.delay <= 0.0)
            return x;
        if (tap.delay > (double) filled)
            return 0.0f;
        if (tap.delay < 1.0)
            return x + (float) tap.delay * (ring.readInt (ch, 1) - x);
        return ring.read (ch, (float) tap.delay);
    }

    double sr = 44100.0;
    DelayLine ring;
    int filled = 0, rested = 0;
    std::int64_t segment = live;
    Tap now, old;
    float fade = 1.0f, open = 1.0f;
};

//==============================================================================
/** Moves every frequency by the same number of Hz, or multiplies by a tone (ring modulation).
    The shift needs the sound twice, a quarter turn apart: two chains of all-passes do that. */
class Carrier
{
public:
    void reset() noexcept { *this = {}; }

    /** x times a sine at `step` cycles per sample, made up for the level that loses. */
    float ring (float x, float step) noexcept
    {
        turn (step);
        return 1.41421f * x * std::sin (twoPi * phase);
    }

    /** All frequencies up by `step` cycles per sample; down when negative. `which`: at higher sample rates several pairs of
        chains take the samples in turns (see InTurns), so that the sound turns the same way through them at every rate. */
    float shift (float x, float step, int which = 0) noexcept
    {
        turn (step);
        // Olli Niemitalo's pair of chains: 90 degrees apart from about 20 Hz to nearly Nyquist.
        static constexpr float a[4] { 0.6923878f * 0.6923878f, 0.9360654322959f * 0.9360654322959f, 0.9882295226860f * 0.9882295226860f, 0.9987488452737f * 0.9987488452737f };
        static constexpr float c[4] { 0.4021921162426f * 0.4021921162426f, 0.8561710882420f * 0.8561710882420f, 0.9722909545651f * 0.9722909545651f, 0.9952884791278f * 0.9952884791278f };
        auto& p = pairs[(size_t) which];
        const float one = p.late, two = chain (p.second, c, x);
        p.late = chain (p.first, a, x);
        return one * std::cos (twoPi * phase) + two * std::sin (twoPi * phase);
    }

    /** The tone goes on for a sample nobody hears. */
    void turn (float step) noexcept
    {
        phase += step;
        phase -= std::floor (phase);
    }

private:
    struct Stage { float x1 = 0, x2 = 0, y1 = 0, y2 = 0; };

    static float chain (Stage (&stages)[4], const float (&coef)[4], float x) noexcept
    {
        for (int k = 0; k < 4; ++k)
        {
            auto& s = stages[k];
            const float y = coef[k] * (x + s.y2) - s.x2;
            s.x2 = s.x1; s.x1 = x;
            s.y2 = s.y1; s.y1 = y;
            x = y;
        }
        return x;
    }

    struct Pair { Stage first[4], second[4]; float late = 0.0f; };
    std::array<Pair, InTurns<Pair>::most> pairs;
    float phase = 0.0f;
};

} // namespace afax::dsp
