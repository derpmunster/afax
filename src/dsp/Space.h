#pragma once

#include "DspCore.h"

namespace afax::dsp
{

/** One-pole glide for a control, so automation never steps. */
struct Glide
{
    void prepare (double sampleRate, float ms) noexcept { c = 1.0f - msToCoeff (ms, sampleRate); }
    void snap (float v) noexcept { now = v; }
    float next (float target) noexcept
    {
        now += c * (target - now);
        if (std::abs (target - now) < 1.0e-5f)
            now = target;
        return now;
    }
    /** True while there is something to hear, now or soon. */
    bool active (float target) const noexcept { return now > 0.0f || target > 0.0f; }

    float now = 0.0f;

private:
    float c = 1.0f;
};

//==============================================================================
/** Four all-passes in a row, per channel. They keep every frequency and smear time, so a hit
    turns into a soft swell. `Stages` lengths are in milliseconds. */
class Smear
{
public:
    void prepare (double sampleRate, std::array<float, 4> ms)
    {
        for (size_t k = 0; k < 4; ++k)
        {
            for (size_t ch = 0; ch < 2; ++ch)
                len[ch][k] = std::max (1, (int) (ms[k] * 0.001 * sampleRate * (ch == 1 ? 1.07 : 1.0)));
            stage[k].setMaxSamples (len[1][k] + 4, 2);
        }
    }

    void clear() noexcept { for (auto& s : stage) s.clear(); }
    void release() { for (auto& s : stage) s.release(); }

    /** Call once per channel, then advance(). */
    float process (float x, int ch, float g) noexcept
    {
        for (size_t k = 0; k < 4; ++k)
        {
            const float delayed = stage[k].readInt (ch, len[(size_t) ch][k]);
            const float v = x + g * delayed;
            stage[k].push (ch, v);
            x = delayed - g * v;
        }
        return x;
    }
    void advance() noexcept { for (auto& s : stage) s.advance(); }

    /** A run of samples, in place; advance (n) after both channels. Every length must be at least the run. */
    void process (float* x, int n, int ch, float g) noexcept
    {
        float kept[longestRun + 3];
        for (size_t k = 0; k < 4; ++k)
        {
            const float* past = stage[k].run (ch, len[(size_t) ch][k]);
            for (int i = 0; i < n; i += 4)
            {
                const Four delayed = Four::load (past + i), v = Four::load (x + i) + g * delayed;
                v.store (kept + i);
                (delayed - g * v).store (x + i);
            }
            stage[k].push (ch, kept, n);
        }
    }
    void advance (int n) noexcept { for (auto& s : stage) s.advance (n); }
    int shortest() const noexcept { return len[0][0]; }

private:
    std::array<DelayLine, 4> stage;
    std::array<std::array<int, 4>, 2> len {};
};

//==============================================================================
/** Two overlapping read heads that play a delay line at another speed: the octave or fifth in
    a reverb tail or an echo. The heads swing around the delay you ask for, so the shifted
    voice arrives in time with the plain one. */
class PitchHeads
{
public:
    void reset (float startPhase = 0.0f) noexcept
    {
        phase = startPhase;
        jitter[0] = jitter[1] = 0.0f;
    }

    /** `grain` in samples; `base` must be at least half the swing (see swing()). */
    static float swing (float speed, float grain) noexcept { return std::abs (speed - 1.0f) * grain * 0.5f; }

    void step (float speed, float grain) noexcept
    {
        turn (grain);
        const float second = phase >= 0.5f ? phase - 0.5f : phase + 0.5f;
        const float s = std::sin (pi * phase);
        gain[0] = s * s;
        gain[1] = 1.0f - gain[0];
        offset[0] = (speed - 1.0f) * grain * (0.5f - phase) + jitter[0];
        offset[1] = (speed - 1.0f) * grain * (0.5f - second) + jitter[1];
    }

    /** The same for `n` samples nobody hears: where the heads are is worked out with the next one. */
    void rest (float grain, int n) noexcept
    {
        for (; n > 0; --n)
            turn (grain);
    }

    float read (const DelayLine& line, int ch, float base) const noexcept
    {
        return gain[0] * line.read (ch, base + offset[0]) + gain[1] * line.read (ch, base + offset[1]);
    }

    float jitterSamples = 0.0f;

private:
    void turn (float grain) noexcept
    {
        const float before = phase;
        phase += 1.0f / grain;
        // Each head jumps back while it is silent. No two grains line up, so there is no steady buzz.
        if (before < 0.5f && phase >= 0.5f)
            jitter[1] = rng.next() * jitterSamples;
        if (phase >= 1.0f)
        {
            phase -= 1.0f;
            jitter[0] = rng.next() * jitterSamples;
        }
    }

    Noise rng;
    float phase = 0.0f;
    std::array<float, 2> offset {}, gain { 0.0f, 1.0f }, jitter {};
};

/** Playback speed for the shared "Off / Octave Up / Fifth Up / Octave Down" choices (0 is off). */
inline float pitchChoiceSpeed (int choice) noexcept
{
    static constexpr float speeds[] { 1.0f, 2.0f, 1.4983071f, 0.5f };
    return speeds[juce::jlimit (0, 3, choice)];
}

//==============================================================================
/** A reverb tail with a drawn shape: gated (level, then stops) or reversed (swells, then
    stops). Many jittered taps of one delay line, softened by short all-passes, so it reacts
    the same to every hit and needs no threshold. */
class ShapedTail
{
public:
    enum Shape { gated, reversed };
    int shortest() const noexcept { return soft.shortest(); }
    static constexpr int numTaps = 96;
    static constexpr float maxSeconds = 2.0f;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        line.setMaxSamples ((int) (maxSeconds * 1.02 * sampleRate) + 8, 2);
        soft.prepare (sampleRate, { 5.3f, 8.9f, 13.7f, 19.1f });
        fadeStep = (float) (1.0 / (0.05 * sampleRate));
        Noise rng;
        for (auto& set : unit)
            for (int t = 0; t < numTaps; ++t)
                set[(size_t) t] = ((float) t + 0.5f + 0.45f * rng.next()) / numTaps;
        for (auto& set : sign)
            for (auto& s : set)
                s = rng.next() > 0.0f ? 1.0f : -1.0f;
        clear();
    }
    void release() { line.release(); soft.release(); }
    void clear() noexcept
    {
        line.clear();
        soft.clear();
        fade = 1.0f;
        shown = -1.0f;
    }

    void set (Shape shape, float seconds) noexcept
    {
        wantedSeconds = std::min (seconds, maxSeconds);
        wantedShape = shape;
    }

    /** A run of samples of both channels. */
    void process (const float* const (&in)[2], float* const (&out)[2], int n) noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
            line.push (ch, in[ch], n);
        for (int done = 0; done < n;)
        {
            if (fade >= 1.0f && (std::abs (wantedSeconds - shown) > 0.0005f || wantedShape != shownShape))
            {
                const bool first = shown < 0.0f;
                shown = wantedSeconds;
                shownShape = wantedShape;
                current ^= 1;
                place (sets[(size_t) current]);
                fade = first ? 1.0f : 0.0f;
            }
            const int rest = n - done;
            for (int ch = 0; ch < 2; ++ch)
                sum (sets[(size_t) current], ch, done, rest, out[ch] + done);
            if (fade >= 1.0f)
                break;
            // Another length or shape: the new taps fade in over the old ones.
            float old[2][longestRun + 3];
            for (int ch = 0; ch < 2; ++ch)
                sum (sets[(size_t) (current ^ 1)], ch, done, rest, old[ch]);
            for (int i = 0; i < rest && fade < 1.0f; ++i, ++done)
            {
                for (int ch = 0; ch < 2; ++ch)
                    out[ch][done] = old[ch][i] + fade * (out[ch][done] - old[ch][i]);
                fade = std::min (1.0f, fade + fadeStep);
            }
        }
        for (int ch = 0; ch < 2; ++ch)
            soft.process (out[ch], n, ch, 0.55f);
        soft.advance (n);
        line.advance (n);
    }

private:
    struct Taps
    {
        std::array<std::array<int, numTaps>, 2> time {};
        std::array<std::array<float, numTaps>, 2> gain {};
    };

    void place (Taps& taps) const noexcept
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            double power = 0.0;
            for (size_t t = 0; t < (size_t) numTaps; ++t)
            {
                const float u = unit[ch][t];
                taps.time[ch][t] = std::max (1, (int) (u * shown * (float) sr));
                const float g = shownShape == gated ? 1.0f - 0.35f * u : std::pow (10.0f, -1.6f * (1.0f - u));
                taps.gain[ch][t] = sign[ch][t] * g;
                power += (double) g * g;
            }
            const float norm = (float) (1.0 / std::sqrt (power));
            for (auto& g : taps.gain[ch])
                g *= norm;
        }
    }

    /** `n` samples, from `later` samples into the run on. */
    void sum (const Taps& taps, int ch, int later, int n, float* out) const noexcept
    {
        const auto& gain = taps.gain[(size_t) ch];
        const float* from[numTaps];
        for (size_t t = 0; t < (size_t) numTaps; ++t)
            from[t] = line.run (ch, taps.time[(size_t) ch][t]) + later;
        for (int i = 0; i < n; i += 4)
        {
            Four v = 0.0f;
            for (size_t t = 0; t < (size_t) numTaps; ++t)
                v += gain[t] * Four::load (from[t] + i);
            v.store (out + i);
        }
    }

    double sr = 44100.0;
    DelayLine line;
    Smear soft;
    std::array<std::array<float, numTaps>, 2> unit {}, sign {};
    std::array<Taps, 2> sets;
    int current = 0;
    float fade = 1.0f, fadeStep = 0.01f, shown = -1.0f, wantedSeconds = 0.5f;
    Shape shownShape = gated, wantedShape = gated;
};

} // namespace afax::dsp
