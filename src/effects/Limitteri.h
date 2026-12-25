#pragma once

#include "EffectBase.h"
#include "MasterMetered.h"
#include "dsp/Dynamics.h"
#include "dsp/PeakClip.h"

namespace afax
{

/** Kuri-Kalle (internal key "limitteri") — lookahead true-peak limiter for mastering, with loudness targets.

    Gain, then (in the Loud style) a soft clipper, then Clip, which shaves short peaks so that the
    limiter behind it has less to turn down. */
class Limitteri final : public EffectBase, public MasterMetered
{
public:
    Limitteri() : EffectBase (EffectId::limitteri) {}

    enum P { gain, ceiling, releaseTime, style, target, learn, lookaheadMs, truePeak, dither,
             clip, stereoLink, // v0.8.0
             numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        const juce::String main ("Main"), loudness ("Loudness"), detection ("Detection"), output ("Output");
        setGroup (main);
        addFloat (g, "gain", "Gain", 0.0f, 24.0f, 0.0f, Unit::dB, true);
        addFloat (g, "ceiling", "Ceiling", -12.0f, 0.0f, -1.0f, Unit::dB, true);
        addFloat (g, "release", "Release", 1.0f, 1000.0f, 80.0f, Unit::ms, true, 80.0f);
        addChoice (g, "style", "Style", { "Transparent", "Punchy", "Loud", "Safe" }, 0, true);
        setGroup (loudness);
        addChoice (g, "target", "Target", targetNames(), 1, true);
        addBool (g, "learn", "Learn Gain", false, true);
        setGroup (detection);
        addFloat (g, "lookahead", "Lookahead", 0.5f, 10.0f, 2.0f, Unit::ms, false);
        addBool (g, "truepeak", "True Peak", true, false);
        setGroup (output);
        addChoice (g, "dither", "Dither", { "Off", "16-bit", "24-bit" }, 0, false);
        // v0.8.0 (appended).
        setVersionHint (4);
        setGroup (main);
        addFloat (g, "clip", "Clip", 0.0f, 6.0f, 0.0f, Unit::dB, true);
        setGroup (detection);
        addFloat (g, "link", "Stereo Link", 0.0f, 100.0f, 100.0f, Unit::percent, false);
        orderUiGroups ({ main, loudness, detection, output });
        showBehind ("clip", "gain");
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        clipper.prepare (sr);
        limiter.prepare (sr, 10.0f, (int) spec.numChannels);
        meter.prepare (sr);
        setLimiter(); // so that the latency is right before the first block
    }

    void reset() override
    {
        clipper.reset();
        limiter.reset();
        meter.reset();
        loudClip.reset();
        lastGain = -1.0f;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        if (n == 0)
            return;
        const float inPeak = b.getMagnitude (0, n);

        const float ceil = setLimiter();

        const float g = dsp::dbToGain (p (gain)), gFrom = lastGain < 0.0f ? g : lastGain; // ramped, so automation has no steps
        lastGain = g;
        for (int ch = 0; ch < nch; ++ch)
            b.applyGainRamp (ch, 0, n, gFrom, g);
        const bool loud = pi (style) == 2; // soft-clip the top 2 dB before the limiter to keep peaks short
        if (loudOn.starts (loud))
            loudClip.reset(); // it stood still until now (D102)
        if (loud)
        {
            const dsp::LeftRight sound (b, nch);
            const float k = dsp::dbToGain (ceil + 2.0f);
            dsp::inRuns (n, [&] (int start, int len)
            {
                dsp::Run x;
                for (int i = 0; i < len; ++i)
                    x[(size_t) i] = sound[start + i] / k;
                loudClip.process (x, len);
                for (int i = 0; i < len; ++i)
                    sound.set (start + i, k * x[(size_t) i]);
            });
        }

        clipper.process (b, n, dsp::dbToGain (ceil), dsp::dbToGain (p (clip)));
        limiter.process (b, n);

        const int dith = pi (dither);
        if (dith > 0)
        {
            const float lsb = dith == 1 ? 1.0f / 32768.0f : 1.0f / 8388608.0f;
            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                for (int i = 0; i < n; ++i)
                    x[i] = std::round ((x[i] + (noise.next() + noise.next()) * 0.5f * lsb) / lsb) * lsb;
            }
        }

        meter.process (b, n, inPeak);
        grNow.store (limiter.takeGainReduction());
        clippedNow.store (std::max (clipper.takeReduction(), clippedNow.load() - 12.0f * (float) (n / sr))); // falls 12 dB a second, to be read
    }

    bool canRest() const noexcept override { return limiter.hasLetGo(); }
    void rest (const ProcessContext& c) noexcept override
    {
        clipper.rest (c.main.getNumSamples());
        meter.rest (c.main.getNumSamples());
    }

    void messageThreadTick (juce::AudioProcessorValueTreeState& state) override
    {
        const bool learning = pb (learn);
        if (learning && ! wasLearning)
        {
            meter.restart();
            learnTicks = 0;
        }
        wasLearning = learning;
        if (! learning)
            return;

        const int t = pi (target);
        if (t == 0)
        {
            setParam (state, "learn", 0.0f);
            return;
        }
        // Listen for ~6 s of music, then set Gain so integrated loudness hits the target.
        const float integrated = getMeters().integrated;
        if (++learnTicks >= 120 && integrated > -60.0f)
        {
            const float newGain = juce::jlimit (0.0f, 24.0f, p (gain) + (targetLufs (t) - integrated));
            setParam (state, "gain", newGain);
            setParam (state, "learn", 0.0f);
            meter.restart();
        }
    }

    int getLatencySamples() const override { return latency.load(); }
    bool isWarning() const override { return codecWarning().isNotEmpty(); }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }
    /** The most Clip has just taken off a peak, in dB. */
    float getClippedDb() const { return clippedNow.load(); }

    juce::String getStatusText() const override
    {
        const auto m = getMeters();
        juce::String s = lufsText (m.integrated) + " LUFS integrated, " + lufsText (m.shortTerm) + " short term";
        const int t = pi (target);
        if (pb (learn))
            return "Learning: " + s;
        if (t > 0 && m.integrated > -60.0f)
        {
            const float diff = m.integrated - targetLufs (t);
            s << ", " << (diff >= 0 ? "+" : "") << juce::String (diff, 1) << " from the target";
        }
        return s;
    }

private:
    /** Hands the controls to the limiter; returns the ceiling to keep, in dB. */
    float setLimiter() noexcept
    {
        const int st = pi (style);
        float rel = p (releaseTime);
        float ceil = p (ceiling);
        float la = p (lookaheadMs);
        if (st == 1) { rel *= 0.6f; la = std::max (la, 1.0f); }
        if (st == 2) rel *= 0.5f;
        if (st == 3) { rel *= 1.6f; ceil -= 0.3f; la = std::max (la, 3.0f); }

        limiter.setLookahead (la);
        limiter.setParams (ceil, rel, pb (truePeak));
        limiter.setLink (p (stereoLink) / 100.0f);
        latency.store (dsp::PeakClip::latency + limiter.getLatency()); // Clip is always in the path, so moving it doesn't move the latency
        return ceil;
    }

    int getTarget() const override { return pi (target); }

    double sr = 44100.0;
    float lastGain = -1.0f; // below 0 after a reset
    dsp::PeakClip clipper;
    dsp::Limiter limiter;
    dsp::Adaa<dsp::shapers::Tanh> loudClip;
    dsp::Switch loudOn;
    dsp::Noise noise;
    std::atomic<int> latency { 0 };
    std::atomic<float> grNow { 0.0f }, clippedNow { 0.0f };
    bool wasLearning = false;
    int learnTicks = 0;
};

} // namespace afax
