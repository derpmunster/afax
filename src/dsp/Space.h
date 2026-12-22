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
        const float second = phase >= 0.5f ? phase - 0.5f : phase + 0.5f;
        const float s = std::sin (pi * phase);
        gain[0] = s * s;
        gain[1] = 1.0f - gain[0];
        offset[0] = (speed - 1.0f) * grain * (0.5f - phase) + jitter[0];
        offset[1] = (speed - 1.0f) * grain * (0.5f - second) + jitter[1];
    }

    float read (const DelayLine& line, int ch, float base) const noexcept
    {
        return gain[0] * line.read (ch, base + offset[0]) + gain[1] * line.read (ch, base + offset[1]);
    }

    float jitterSamples = 0.0f;

private:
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

    void process (const float (&in)[2], float (&out)[2]) noexcept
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
        for (int ch = 0; ch < 2; ++ch)
            line.push (ch, in[ch]);
        const bool fading = fade < 1.0f;
        for (int ch = 0; ch < 2; ++ch)
        {
            float v = sum (sets[(size_t) current], ch);
            if (fading)
            {
                const float old = sum (sets[(size_t) (current ^ 1)], ch);
                v = old + fade * (v - old);
            }
            out[ch] = soft.process (v, ch, 0.55f);
        }
        soft.advance();
        line.advance();
        fade = std::min (1.0f, fade + fadeStep);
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

    float sum (const Taps& taps, int ch) const noexcept
    {
        float v = 0.0f;
        for (size_t t = 0; t < (size_t) numTaps; ++t)
            v += taps.gain[(size_t) ch][t] * line.readInt (ch, taps.time[(size_t) ch][t]);
        return v;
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
