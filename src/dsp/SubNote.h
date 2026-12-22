#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** A clean low tone under the note being played, for kicks and basses whose own low end is thin.

    The note is found by sliding the sound along itself: the shift at which it repeats is one
    period, even when the note's own lowest tone is missing. A sine locks onto the sound's phase
    at that note, so it adds to the low end that is there instead of fighting it, and it plays
    only as loud as what is missing. Listening happens about 3000 times a second, the sine
    itself runs at the full rate. */
class SubNote
{
public:
    /** What to listen for in one kind of sound. */
    struct Voice
    {
        float lowHz = 0.0f, highHz = 0.0f; // the notes it can play; lowHz 0 = it has none
        float listenHz = 0.0f;             // nothing above this helps to find the note
        float followHz = 0.0f;             // how quickly the sine follows the sound's phase
        float releaseMs = 0.0f;            // how long the sub rings after the sound
        bool drum = false;                 // plays one note: a hit may start with the last one's

        bool operator== (const Voice&) const = default;
    };
    enum class Octave { automatic, same, below };

    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        every = juce::jlimit (1, 128, juce::roundToInt (sampleRate / 3000.0));
        rate = (float) (sampleRate / every);
        rumble.setup (true, rate, 25.0f, 2);
        voice = {};
        reset();
    }

    void reset() noexcept
    {
        listen.reset();
        rumble.reset();
        past = {};
        head = wait = untilSearch = 0;
        foundHz = clarity = 0.0f;
        sinceClear = 1.0e6f;
        both[0] = both[1] = own[0] = own[1] = {};
        fast = slow = open = level = levelStep = speedHz = 0.0f;
        wave = { 1.0f, 0.0f };
        turn = { 1.0f, 0.0f };
        halved = false;
    }

    /** `crossovers`: the effect's own band splits, which turn the phase of the lows that the sub joins. */
    void setup (const Voice& v, Octave o, std::array<float, 2> crossovers) noexcept
    {
        octave = o;
        splits = crossovers;
        if (v == voice)
            return;
        voice = v;
        listen.setup (false, sr, v.listenHz, 4);
        shortest = std::max (highest, (int) (rate / v.highHz));
        longest = std::min (maxShift, (int) std::ceil (rate / v.lowHz));
        keep = std::exp (-2.0f * pi * v.followHz / rate);
        fall = pace (v.releaseMs);
    }

    /** One sample of the sound in, one sample of the sub out, at the size that fills the low end up. */
    float process (float x) noexcept
    {
        const float heard = listen.process (x, 0);
        if (--wait <= 0)
        {
            wait = every;
            tick (heard);
        }
        level += levelStep;
        wave *= turn;
        return level * wave.real();
    }

    /** The note that sounds now, or 0 while there is none. */
    float getNoteHz() const noexcept { return level > 0.002f ? speedHz : 0.0f; }

private:
    static constexpr int maxShift = 124, size = 256;
    static constexpr int highest = 3; // the shortest shift to look at: 1 kHz
    using Complex = std::complex<float>;

    float pace (float ms) const noexcept { return 1.0f - std::exp (-1000.0f / (ms * rate)); }

    void tick (float x) noexcept
    {
        past[(size_t) head] = rumble.process (x, 0);
        head = (head + 1) % size;
        if (--untilSearch <= 0)
        {
            untilSearch = 12; // every 4 ms
            search();
        }
        sinceClear = clarity > clear ? 0.0f : sinceClear + 1.0f / rate;
        if (foundHz <= 0.0f)
            return;

        // The sound's phase at the note. Half-wave rectified, it has the note's own tone in it
        // even when the sound has only overtones. `own` is how much of that tone is there already.
        const Complex step = std::polar (keep, 2.0f * pi * foundHz / rate);
        both[0] = step * both[0] + (1.0f - keep) * std::max (0.0f, x);
        both[1] = step * both[1] + (1.0f - keep) * both[0];
        own[0] = step * own[0] + (1.0f - keep) * x;
        own[1] = step * own[1] + (1.0f - keep) * own[0];

        // How loud the lows are, without the ripple of single waves.
        fast += pace (8.0f) * (x * x - fast);
        slow += (fast > slow ? pace (3.0f) : fall) * (fast - slow);
        const float lows = std::sqrt (2.0f * slow);

        // Automatic keeps the sub where subs are: a note above 78 Hz gets one an octave down.
        halved = octave == Octave::below || (octave == Octave::automatic && foundHz > (halved ? 72.0f : 78.0f));
        const float toHz = halved ? 0.5f * foundHz : foundHz;

        const float sure = voice.drum && sinceClear < 1.5f ? 1.0f : juce::jlimit (0.0f, 1.0f, (clarity - 0.7f) / 0.15f);
        open += pace (sure > open ? 8.0f : 20.0f) * (sure - open);
        const float target = open * (halved ? 0.8f * lows : std::max (0.0f, lows - 2.0f * std::abs (own[1])));

        const Complex aim = both[1] * std::polar (1.0f, lag (foundHz));
        float off = std::arg (aim * std::conj (halved ? wave * wave : wave));
        if (halved)
            off *= 0.5f;
        if (level < 0.05f * target) // starting from silence: nobody hears it jump into place
        {
            wave *= std::polar (1.0f, off);
            speedHz = toHz;
            off = 0.0f;
        }
        speedHz += pace (10.0f) * (toHz - speedHz);
        wave /= std::max (1.0e-6f, std::abs (wave));
        turn = std::polar (1.0f, (2.0f * pi * speedHz / rate + pace (12.0f) * off) / (float) every);
        levelStep = pace (4.0f) * (target - level) / (float) every;
    }

    /** How far the listening filter is behind the effect's own lows at this frequency. */
    float lag (float hz) const noexcept
    {
        const float w = hz / voice.listenHz;
        float a = std::atan2 (w / 0.5412f, 1.0f - w * w) + std::atan2 (w / 1.3066f, 1.0f - w * w);
        for (float f : splits)
            a -= 2.0f * std::atan2 (1.4142f * hz / f, 1.0f - (hz / f) * (hz / f));
        return a;
    }

    void search() noexcept
    {
        // Newest first, with the energy of the first n samples.
        std::array<float, size> s;
        std::array<float, size + 1> energy;
        energy[0] = 0.0f;
        const int n = 2 * (longest + 1);
        for (int i = 0; i < n; ++i)
        {
            s[(size_t) i] = past[(size_t) ((head - 1 - i + size) % size)];
            energy[(size_t) i + 1] = energy[(size_t) i] + s[(size_t) i] * s[(size_t) i];
        }
        clarity = 0.0f;
        if (energy[(size_t) longest] < 1.0e-7f * (float) longest)
            return;

        // 1 where the sound repeats exactly after `shift` samples.
        std::array<float, maxShift + 2> match {};
        for (int shift = highest - 1; shift <= longest + 1; ++shift)
        {
            const int w = std::min (std::max (shift, 24), n - shift);
            float cross = 0.0f;
            for (int i = 0; i < w; ++i)
                cross += s[(size_t) i] * s[(size_t) (i + shift)];
            match[(size_t) shift] = 2.0f * cross / (energy[(size_t) w] + energy[(size_t) (w + shift)] - energy[(size_t) shift] + 1.0e-12f);
        }
        // The shortest shift that matches nearly as well as the best: longer ones are whole multiples of it.
        auto peak = [&] (int k) { return match[(size_t) k] > 0.0f && match[(size_t) k] >= match[(size_t) k - 1] && match[(size_t) k] >= match[(size_t) k + 1]; };
        float best = 0.0f;
        for (int k = highest; k <= longest; ++k)
            if (peak (k))
                best = std::max (best, match[(size_t) k]);
        for (int k = highest; k <= longest; ++k)
            if (peak (k) && match[(size_t) k] > 0.88f * best)
            {
                if (k < shortest)
                    return; // a note above the range: better no sub than one on another note
                const float a = match[(size_t) k - 1], b = match[(size_t) k], c = match[(size_t) k + 1], bend = a - 2.0f * b + c;
                clarity = b;
                if (b > clear)
                    foundHz = rate / ((float) k + (std::abs (bend) > 1.0e-9f ? 0.5f * (a - c) / bend : 0.0f));
                return;
            }
    }

    static constexpr float clear = 0.75f;
    double sr = 48000.0;
    float rate = 3000.0f;
    int every = 16;
    Voice voice;
    Octave octave = Octave::automatic;
    std::array<float, 2> splits { 150.0f, 2500.0f };
    CutFilter listen, rumble;
    std::array<float, size> past {};
    int head = 0, wait = 0, untilSearch = 0, shortest = 14, longest = 107;
    float foundHz = 0.0f, clarity = 0.0f, sinceClear = 0.0f, keep = 0.98f, fall = 0.01f;
    std::array<Complex, 2> both {}, own {};
    float fast = 0.0f, slow = 0.0f, open = 0.0f, level = 0.0f, levelStep = 0.0f, speedHz = 0.0f;
    Complex wave { 1.0f, 0.0f }, turn { 1.0f, 0.0f };
    bool halved = false;
};

} // namespace afax::dsp
