#pragma once

#include "EffectBase.h"
#include "dsp/Dynamics.h"

namespace afax
{

/** Kuri-Kalle (internal key "limitteri") — lookahead true-peak limiter for mastering, with loudness targets. */
class Limitteri final : public EffectBase
{
public:
    Limitteri() : EffectBase (EffectId::limitteri) {}

    enum P { gain, ceiling, releaseTime, style, target, learn, lookaheadMs, truePeak, dither, numParams };

    static const juce::StringArray& targetNames()
    {
        static const juce::StringArray t { "Off", "Streaming -14", "Apple Music -16", "Podcast -16", "CD -9", "Club -8" };
        return t;
    }
    static float targetLufs (int index)
    {
        static const float v[] { 0.0f, -14.0f, -16.0f, -16.0f, -9.0f, -8.0f };
        return v[juce::jlimit (0, 5, index)];
    }

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "gain", "Gain", 0.0f, 24.0f, 0.0f, Unit::dB, true);
        addFloat (g, "ceiling", "Ceiling", -12.0f, 0.0f, -1.0f, Unit::dB, true);
        addFloat (g, "release", "Release", 1.0f, 1000.0f, 80.0f, Unit::ms, true, 80.0f);
        addChoice (g, "style", "Style", { "Transparent", "Punchy", "Loud", "Safe" }, 0, true);
        addChoice (g, "target", "Target", targetNames(), 1, true);
        addBool (g, "learn", "Learn Gain", false, true);
        addFloat (g, "lookahead", "Lookahead", 0.5f, 10.0f, 2.0f, Unit::ms, false);
        addBool (g, "truepeak", "True Peak", true, false);
        addChoice (g, "dither", "Dither", { "Off", "16-bit", "24-bit" }, 0, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        limiter.prepare (sr, 10.0f, (int) spec.numChannels);
        loudness.prepare (sr);
    }

    void reset() override
    {
        limiter.reset();
        loudness.reset();
        clip.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());

        if (resetMeterRequest.exchange (false))
            loudness.reset();

        const int st = pi (style);
        float rel = p (releaseTime);
        float ceil = p (ceiling);
        float la = p (lookaheadMs);
        if (st == 1) { rel *= 0.6f; la = std::max (la, 1.0f); }
        if (st == 2) rel *= 0.5f;
        if (st == 3) { rel *= 1.6f; ceil -= 0.3f; la = std::max (la, 3.0f); }

        limiter.setLookahead (la);
        limiter.setParams (ceil, rel, pb (truePeak));
        latency.store (limiter.getLatency());

        const float g = dsp::dbToGain (p (gain));
        for (int ch = 0; ch < nch; ++ch)
        {
            b.applyGain (ch, 0, n, g);
            if (st == 2) // Loud: soft-clip the top 2 dB before the limiter to keep peaks short
            {
                auto* x = b.getWritePointer (ch);
                const float k = dsp::dbToGain (ceil + 2.0f);
                for (int i = 0; i < n; ++i)
                    x[i] = k * clip.process (x[i] / k, ch);
            }
        }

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

        loudness.process (b, n);
        integrated.store (loudness.integrated);
        shortTerm.store (loudness.shortTerm);
        grNow.store (limiter.takeGainReduction());
    }

    void messageThreadTick (juce::AudioProcessorValueTreeState& state) override
    {
        const bool learning = pb (learn);
        if (learning && ! wasLearning)
        {
            resetMeterRequest = true;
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
        if (++learnTicks >= 120 && integrated.load() > -60.0f)
        {
            const float newGain = juce::jlimit (0.0f, 24.0f, p (gain) + (targetLufs (t) - integrated.load()));
            setParam (state, "gain", newGain);
            setParam (state, "learn", 0.0f);
            resetMeterRequest = true;
        }
    }

    int getLatencySamples() const override { return latency.load(); }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }

    juce::String getStatusText() const override
    {
        juce::String s = "I " + lufsText (integrated.load()) + "  S " + lufsText (shortTerm.load()) + " LUFS";
        const int t = pi (target);
        if (pb (learn))
            return "LEARNING...  " + s;
        if (t > 0 && integrated.load() > -60.0f)
        {
            const float diff = integrated.load() - targetLufs (t);
            s << "  " << (diff >= 0 ? "+" : "") << juce::String (diff, 1) << " vs " << juce::String (targetLufs (t), 0);
        }
        return s;
    }

private:
    double sr = 44100.0;
    dsp::Limiter limiter;
    dsp::LoudnessMeter loudness;
    dsp::Adaa<dsp::shapers::Tanh> clip;
    dsp::Noise noise;
    std::atomic<int> latency { 0 };
    std::atomic<float> grNow { 0.0f }, integrated { -70.0f }, shortTerm { -70.0f };
    std::atomic<bool> resetMeterRequest { false };
    bool wasLearning = false;
    int learnTicks = 0;
};

} // namespace afax
