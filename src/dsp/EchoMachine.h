#pragma once

#include "Space.h"
#include <array>
#include <bit>
#include <tuple>
#include <vector>

namespace afax::dsp
{

/** The moving parts of a tape echo with three heads and a drum echo with four (DECISIONS.md D151).

    Tape and drum run past the heads at the speed of one motor, so the delay of a head is the time in which the
    motor has moved it by the distance to that head. Nothing else bends the pitch: not a glide of the delay, but a
    motor that speeds up and slows down between the moment a sound was recorded and the moment it is played.

    The sound itself lies in the DelayLine of the effect, one sample after the other. This class knows where in it
    each head is. Distances are parts of the way to the last head. */
class EchoMachine
{
public:
    static constexpr std::array<float, 4> tapeHeads { 0.363f, 0.691f, 1.0f, 0.0f }; // 69, 131 and 189 ms at full speed
    static constexpr std::array<float, 4> drumHeads { 0.25f, 0.5f, 0.75f, 1.0f };

    /** Which heads play, one bit for each, for the choices of the Heads control. */
    static constexpr std::array<int, 15> headChoices { 15, 1, 2, 4, 8, 3, 5, 9, 6, 10, 12, 7, 11, 13, 14 };
    /** The tape has no fourth head: there it is left out, or the third plays when it would be alone. */
    static int headsFor (int choice, bool drum) noexcept
    {
        const int heads = headChoices[(size_t) juce::jlimit (0, (int) headChoices.size() - 1, choice)];
        return drum ? heads : (heads & 7) != 0 ? heads & 7 : 4;
    }

    /** What goes round again. Feedback says what is left after a whole way to the last head, whichever heads play: a
        near head sends its echo round more often, so it has to keep more of it each time. Heads at uneven distances
        rarely agree on a tone, so above 100 % they get a good push, or nothing would sing. */
    static float loopGain (float feedback, int heads, bool drum) noexcept
    {
        if (feedback >= 1.0f)
            return 1.0f + 6.0f * (feedback - 1.0f);
        const auto& at = drum ? drumHeads : tapeHeads;
        float sum = 0.0f;
        for (size_t k = 0; k < at.size(); ++k)
            sum += (heads >> k & 1) != 0 ? at[k] : 0.0f;
        return std::pow (feedback, sum / (float) std::max (1, std::popcount ((unsigned) heads)));
    }

    struct Settings
    {
        bool drum = false;
        int heads = 1;
        float delay = 24000.0f; // samples to the last head
        float motorMs = 400.0f; // until a new speed is reached, give or take
        float wobble = 0.0f, drive = 0.0f; // 0 to 1
        float feedback = 0.0f; // 1 is 100 %
    };

    void prepare (double sampleRate, float longestSeconds)
    {
        sr = sampleRate;
        every = 16 * juce::jlimit (1, 4, juce::roundToInt (sampleRate / 48000.0));
        size_t size = 1;
        while ((double) size * every < (double) longestSeconds * sampleRate + 4.0 * every)
            size *= 2;
        way.assign (size, 0.0);
        headPace = 1.0f - msToCoeff (6.0f, sr / every);
        rumbleG = OnePole::coefficient (sr, 25.0f);
        started = false;
    }
    void release()
    {
        way = {};
        started = false;
    }
    void reset() noexcept { started = false; }
    bool hasStarted() const noexcept { return started; }

    /** From standing still: at full speed at once, as if it had always run like this. */
    void start (const Settings& to) noexcept
    {
        set (to);
        started = true;
        speed = 1.0 / to.delay;
        const auto size = way.size();
        for (size_t k = 0; k < size; ++k)
            way[k] = -speed * every * (double) (size - 1 - k);
        at = size - 1;
        steady = (int) size;
        wobble = to.wobble;
        drive = to.drive;
        drumness = to.drum ? 1.0f : 0.0f;
        wowAt = 0.0f;
        flutterAt = 0.3f;
        tapeOn = tapeWas = ! to.drum;
        drumOn = drumWas = to.drum;
        const Four g = shareOfHeads();
        tapeGain.snap (to.drum ? Four (0.0f) : g);
        drumGain.snap (to.drum ? g : Four (0.0f));
        lift.snap (liftOfHeads());
        loop.snap (loopGain (now.feedback, now.heads, now.drum));
        for (size_t k = 0; k < ages.size(); ++k)
        {
            ages[k] = (size_t) (distances[k] * to.delay / (float) every);
            solved[k] = distances[k] * to.delay;
        }
        tapeDelay.snap (tapeDelays());
        drumDelay.snap (drumDelays());
        shelf = back = dull = rumble = Four (0.0f);
        sat.reset();
        body.reset();
        curves = { -1.0, 0.0, 0.0 };
        shapeCurves();
        count = every;
    }

    void set (const Settings& to) noexcept { now = to; }

    /** Before every sample. */
    void step() noexcept
    {
        if (count >= every)
            turn();
        ++count;
        const Four part ((float) count / (float) every);
        for (auto* r : { &tapeGain, &drumGain, &lift, &loop, &tapeDelay, &drumDelay })
            r->move (part);
    }

    /** `n` samples that nobody hears: the motor goes on. */
    void rest (int n) noexcept
    {
        while (n > 0)
        {
            if (count >= every)
                turn();
            const int k = std::min (n, every - count);
            count += k;
            n -= k;
        }
    }

    /** What the heads play together. They share the loop, so that more heads don't make the echo grow. */
    float play (const DelayLine& line, int ch, float scale) const noexcept
    {
        Four sum = 0.0f;
        if (tapeOn)
            sum += tapeGain.now * line.readFour (ch, tapeDelay.now * scale);
        if (drumOn)
            sum += drumGain.now * line.readFour (ch, drumDelay.now * scale);
        float s[4];
        sum.store (s);
        return s[0] + s[1] + s[2] + s[3];
    }

    /** The same through heads that play at another pitch. */
    float play (const DelayLine& line, int ch, float scale, const PitchHeads& heads, float shortest) const noexcept
    {
        float sum = 0.0f;
        for (const auto& [on, gain, delay] : { std::tuple { tapeOn, tapeGain.now, tapeDelay.now }, std::tuple { drumOn, drumGain.now, drumDelay.now } })
        {
            if (! on)
                continue;
            float g[4], d[4];
            gain.store (g);
            delay.store (d);
            for (size_t k = 0; k < 4; ++k)
                if (g[k] > 0.0f)
                    sum += g[k] * heads.read (line, ch, std::max (d[k], shortest) * scale);
        }
        return sum;
    }

    /** The last head alone, for Freeze: any other would play the held piece at the wrong length. */
    float playLast (const DelayLine& line, int ch, float scale) const noexcept { return line.read (ch, getDelay() * scale); }

    /** Makes up for the sharing: all heads together are as loud as one would be. */
    float getLift() const noexcept { return lift.now.first(); }
    float getLoopGain() const noexcept { return loop.now.first(); }
    /** Samples to the last head right now. */
    float getDelay() const noexcept { return lastHead (drumDelay.now); }

    /** What tape, or the tubes and the drum, make of a sound on its way in. Never louder than it came. */
    Four record (Four x) noexcept
    {
        x += boost * (x - OnePole::lowPass (x, shelf, shelfG));
        x = (sat.process (x * drv + bias) - lean) * undo;
        x = x - cut * (x - OnePole::lowPass (x, back, backG));
        x = OnePole::lowPass (x, dull, dullG);
        return x - OnePole::lowPass (x, rumble, rumbleG);
    }

    /** The playback heads and what comes after them, for what is heard and not for the loop. */
    float colour (float x, int ch) noexcept { return body.process (x, ch); }

private:
    /** Something that is worked out every so many samples and goes there in a straight line. */
    struct Ramp
    {
        void snap (Four v) noexcept { from = to = now = v; }
        void head (Four v) noexcept { from = to; to = v; }
        void move (Four part) noexcept { now = from + part * (to - from); }
        Four from, to, now;
    };

    static constexpr std::array<double, 6> distances { 0.363, 0.691, 0.25, 0.5, 0.75, 1.0 };
    Four tapeDelays() const noexcept { return { solved[0], solved[1], solved[5], solved[5] }; }
    Four drumDelays() const noexcept { return { solved[2], solved[3], solved[4], solved[5] }; }
    static float lastHead (Four d) noexcept
    {
        float all[4];
        d.store (all);
        return all[3];
    }

    Four shareOfHeads() const noexcept
    {
        const float g = 1.0f / (float) std::max (1, std::popcount ((unsigned) now.heads));
        return { (now.heads & 1) != 0 ? g : 0.0f, (now.heads & 2) != 0 ? g : 0.0f, (now.heads & 4) != 0 ? g : 0.0f, (now.heads & 8) != 0 ? g : 0.0f };
    }
    float liftOfHeads() const noexcept { return std::sqrt ((float) std::max (1, std::popcount ((unsigned) now.heads))); }

    /** Goes there in a few milliseconds, and arrives. */
    Four towards (Four from, Four to) const noexcept
    {
        const Four next = from + headPace * (to - from);
        return choose (abs (to - next) < 1.0e-4f, to, next);
    }
    float towards (float from, float to) const noexcept { return towards (Four (from), Four (to)).first(); }

    void turn() noexcept
    {
        count = 0;

        // The motor. It goes by ratios, so an octave up takes as long as an octave down.
        const double wanted = 1.0 / now.delay;
        if (speed != wanted)
        {
            const double pace = 1.0 - std::exp (-3.0 * every / (0.001 * std::max (1.0f, now.motorMs) * sr));
            speed *= std::pow (wanted / speed, pace);
            if (std::abs (speed / wanted - 1.0) < 1.0e-6)
                speed = wanted;
            steady = 0;
        }
        wobble = towards (wobble, now.wobble);
        drumness = towards (drumness, now.drum ? 1.0f : 0.0f);
        const auto turned = [this] (float& phase, float hz)
        {
            phase += hz * (float) (every / sr);
            phase -= std::floor (phase);
            return std::sin (juce::MathConstants<float>::twoPi * phase);
        };
        const float wow = turned (wowAt, 0.6f), flutter = turned (flutterAt, 6.5f);
        double moves = speed * every;
        if (wobble > 0.0f)
        {
            // A heavy drum turns more evenly than tape is pulled.
            moves *= 1.0 + (double) (wobble * (1.0f - 0.65f * drumness) * (0.0057f * wow + 0.0061f * flutter));
            steady = 0;
        }

        const size_t mask = way.size() - 1;
        const double here = way[at] + moves;
        at = (at + 1) & mask;
        way[at] = here;
        ++steady;

        const Four share = shareOfHeads();
        tapeGain.head (towards (tapeGain.to, now.drum ? Four (0.0f) : share));
        drumGain.head (towards (drumGain.to, now.drum ? share : Four (0.0f)));
        lift.head (towards (lift.to, liftOfHeads()));
        loop.head (towards (loop.to, loopGain (now.feedback, now.heads, now.drum)));
        tapeOn = largest (max (tapeGain.from, tapeGain.to)) > 0.0f;
        drumOn = largest (max (drumGain.from, drumGain.to)) > 0.0f;

        // How long ago was what a head plays now at the recording head?
        const bool even = (float) steady * (float) every > now.delay + 2.0f * (float) every;
        for (size_t k = 0; k < distances.size(); ++k)
        {
            if ((k < 2 && ! tapeOn) || (k >= 2 && k < 5 && ! drumOn))
                continue;
            if (even)
            {
                solved[k] = (float) (distances[k] * now.delay);
                ages[k] = (size_t) (solved[k] / (float) every);
                continue;
            }
            const double mark = here - distances[k];
            auto age = std::min (ages[k], mask - 1);
            while (age > 0 && way[(at - age) & mask] <= mark)
                --age;
            while (age < mask - 1 && way[(at - age - 1) & mask] > mark)
                ++age;
            const double later = way[(at - age) & mask], before = way[(at - age - 1) & mask];
            solved[k] = (float) (every * ((double) age + juce::jlimit (0.0, 1.0, (later - mark) / (later - before))));
            ages[k] = age;
        }
        tapeDelay.head (tapeDelays());
        drumDelay.head (drumDelays());
        if (! drumWas && drumOn) // these heads stood still: no way to where they are now
            drumDelay.from = drumDelay.to;
        if (! tapeWas && tapeOn)
            tapeDelay.from = tapeDelay.to;
        drumWas = drumOn;
        tapeWas = tapeOn;

        drive = towards (drive, now.drive);
        shapeCurves();
    }

    /** Tape squashes highs first. Tubes lean to one side, and the lows fill them up first. The slower either runs, the
        duller it gets, because the waves get shorter than the gap of a head. */
    void shapeCurves() noexcept
    {
        const std::array<double, 3> is { drive, drumness, speed };
        if (std::exchange (curves, is) == is)
            return;
        const auto between = [this] (float tape, float drum) { return tape + drumness * (drum - tape); };
        boost = between (1.0f, -0.4f);
        cut = boost / (1.0f + boost);
        const float g = std::tan (juce::MathConstants<float>::pi * std::min (0.45f, between (2500.0f, 500.0f) / (float) sr));
        shelfG = g / (1.0f + g);
        const float b = g / (1.0f + boost);
        backG = b / (1.0f + b);
        drv = between (1.0f + 3.0f * drive, 1.3f + 4.0f * drive);
        bias = between (0.0f, 0.3f);
        sat.leanTo (bias);
        lean = shapers::Tanh::at (bias).y.first();
        undo = 1.0f / (drv * (1.0f - lean * lean));
        const float pace = (float) (0.4 * speed * sr); // 1 with 400 ms to the last head
        dullG = OnePole::coefficient (sr, between (juce::jlimit (2500.0f, 14000.0f, 9000.0f * std::sqrt (pace)),
                                                   juce::jlimit (3000.0f, 11000.0f, 7500.0f * std::sqrt (std::sqrt (pace)))));
        if (std::exchange (bodyFor, drumness) != drumness || ! bodySet)
            body.setup (Svf::Type::bell, sr, between (95.0f, 260.0f), 0.7f, between (2.5f, 2.0f));
        bodySet = true;
    }

    double sr = 44100.0;
    int every = 16, count = 16, steady = 0;
    Settings now;
    bool started = false, tapeOn = true, drumOn = true, tapeWas = true, drumWas = true, bodySet = false;

    std::vector<double> way; // how far the motor had moved, once every so many samples
    size_t at = 0;
    double speed = 1.0; // ways to the last head per sample
    float wobble = 0.0f, drive = 0.0f, drumness = 0.0f, wowAt = 0.0f, flutterAt = 0.3f, headPace = 1.0f;
    std::array<size_t, 6> ages {};
    std::array<float, 6> solved {};
    Ramp tapeGain, drumGain, lift, loop, tapeDelay, drumDelay;

    std::array<double, 3> curves {}; // what they were last worked out for
    float bodyFor = 0.0f;
    float boost = 0.0f, cut = 0.0f, drv = 1.0f, bias = 0.0f, lean = 0.0f, undo = 1.0f;
    float shelfG = 0.5f, backG = 0.5f, dullG = 0.5f, rumbleG = 0.0f;
    Four shelf, back, dull, rumble;
    Adaa<shapers::Tanh> sat;
    Svf body;
};

} // namespace afax::dsp
