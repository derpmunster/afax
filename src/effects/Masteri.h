#pragma once

#include "EffectBase.h"
#include "Limitteri.h"
#include "dsp/Dynamics.h"

namespace afax
{

/** Maisteri — mastering chain (tone, glue, warmth, width, maximizer) with an
    assistant that listens to the track and proposes settings for a loudness target. */
class Masteri final : public EffectBase
{
public:
    Masteri() : EffectBase (EffectId::masteri) {}

    enum P { loudness, intensity, tone, glue, width, target, assistant,
             bass, air, warmth, monoBass, ceiling, releaseMs, numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "loudness", "Loudness", 0.0f, 24.0f, 3.0f, Unit::dB, true);
        addFloat (g, "intensity", "Intensity", 0.0f, 100.0f, 60.0f, Unit::percent, true);
        addFloat (g, "tone", "Tone", -100.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "glue", "Glue", 0.0f, 100.0f, 30.0f, Unit::percent, true);
        addFloat (g, "width", "Width", 0.0f, 200.0f, 100.0f, Unit::percent, true);
        addChoice (g, "target", "Target", Limitteri::targetNames(), 1, true);
        addBool (g, "assistant", "Assistant", false, true);
        addFloat (g, "bass", "Bass", -6.0f, 6.0f, 0.0f, Unit::dB, false);
        addFloat (g, "air", "Air", -6.0f, 6.0f, 0.0f, Unit::dB, false);
        addFloat (g, "warmth", "Warmth", 0.0f, 100.0f, 15.0f, Unit::percent, false);
        addFloat (g, "monobass", "Mono Bass", 20.0f, 300.0f, 120.0f, Unit::Hz, false, 100.0f);
        addFloat (g, "ceiling", "Ceiling", -3.0f, 0.0f, -1.0f, Unit::dB, false);
        addFloat (g, "release", "Release", 10.0f, 500.0f, 60.0f, Unit::ms, false, 80.0f);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        glueComp.prepare (sr);
        limiter.prepare (sr, 2.0f, (int) spec.numChannels);
        limiter.setLookahead (1.5f);
        loud.prepare (sr);
        inputLoud.prepare (sr);
    }

    void reset() override
    {
        lowShelf.reset(); highShelf.reset(); warm.reset(); sideLp.reset();
        glueComp.reset(); limiter.reset(); loud.reset(); inputLoud.reset();
        for (auto& f : analysisLp) f.reset();
        for (auto& f : analysisHp) f.reset();
        acc = {};
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());

        if (analysisReset.exchange (false))
        {
            acc = {};
            inputLoud.reset();
        }
        if (pb (assistant))
            analyse (b, n, nch);

        const float I = p (intensity) / 100.0f * 1.25f;
        const float t = p (tone) / 100.0f * I;
        lowShelf.setup (dsp::Svf::Type::lowShelf, sr, 120.0f, 0.6f, p (bass) - 3.0f * t);
        highShelf.setup (dsp::Svf::Type::highShelf, sr, 6000.0f, 0.6f, p (air) + 3.0f * t);

        const float gl = p (glue) / 100.0f * I;
        dsp::Compressor::Settings cs;
        cs.threshold = -8.0f - 22.0f * gl;
        cs.ratio = 1.5f + 1.0f * gl;
        cs.knee = 10.0f;
        cs.attackMs = 15.0f;
        cs.releaseMs = 150.0f;
        cs.rmsBlend = 0.7f;
        cs.autoRelease = true;
        glueComp.setSettings (cs);
        const float glueMakeup = dsp::dbToGain (0.6f * dsp::Compressor::autoMakeupDb (cs));

        const float warmAmt = p (warmth) / 100.0f * I;
        const float warmDrive = 1.0f + 2.0f * warmAmt;
        const float sideGain = 1.0f + (p (width) / 100.0f - 1.0f) * std::min (1.0f, I);
        sideLp.setCutoff (sr, p (monoBass));
        const bool monoOn = p (monoBass) > 21.0f;

        for (int i = 0; i < n; ++i)
        {
            float l = b.getReadPointer (0)[i];
            float r = nch > 1 ? b.getReadPointer (1)[i] : l;

            l = highShelf.process (lowShelf.process (l, 0), 0);
            r = highShelf.process (lowShelf.process (r, 1), 1);

            float g0, g1;
            glueComp.process (l, r, g0, g1, nch);
            l *= g0 * glueMakeup;
            r *= g1 * glueMakeup;

            if (warmAmt > 0.001f)
            {
                l = l + warmAmt * (warm.process (l * warmDrive, 0) / warmDrive - l);
                r = r + warmAmt * (warm.process (r * warmDrive, 1) / warmDrive - r);
            }

            if (nch > 1)
            {
                const float m = 0.5f * (l + r);
                float s = 0.5f * (l - r);
                if (monoOn)
                    s -= sideLp.lowPass (s, 0); // no stereo below the mono-bass frequency
                s *= sideGain;
                l = m + s;
                r = m - s;
            }

            b.getWritePointer (0)[i] = l;
            if (nch > 1)
                b.getWritePointer (1)[i] = r;
        }

        b.applyGain (0, n, dsp::dbToGain (p (loudness)));
        limiter.setParams (p (ceiling), p (releaseMs), true);
        limiter.process (b, n);

        loud.process (b, n);
        lufs.store (loud.shortTerm);
        integrated.store (loud.integrated);
        grNow.store (limiter.takeGainReduction());
    }

    void messageThreadTick (juce::AudioProcessorValueTreeState& state) override
    {
        const bool on = pb (assistant);
        if (on && ! wasOn)
        {
            analysisReset = true;
            ticks = 0;
            assistantText = "LISTENING...";
        }
        wasOn = on;
        if (! on || ++ticks < 160) // ~8 s of listening
            return;

        const auto snap = snapshot();
        if (snap.seconds < 3.0f)
        {
            assistantText = "NEED MORE AUDIO";
            setParam (state, "assistant", 0.0f);
            return;
        }

        // Spectral balance against a broad "finished master" reference.
        const float lowRel = snap.lowDb - snap.midDb, highRel = snap.highDb - snap.midDb;
        const float bassFix = juce::jlimit (-4.0f, 4.0f, (2.0f - lowRel) * 0.6f);
        const float airFix = juce::jlimit (-4.0f, 4.0f, (-9.0f - highRel) * 0.5f);
        const float glueSet = snap.crestDb > 16.0f ? 45.0f : (snap.crestDb > 12.0f ? 30.0f : 15.0f);
        const float widthSet = snap.sideDb < -20.0f ? 125.0f : (snap.sideDb > -8.0f ? 90.0f : 110.0f);
        const int t = pi (target);
        float loudSet = p (loudness);
        if (t > 0 && snap.lufs > -60.0f)
            loudSet = juce::jlimit (0.0f, 18.0f, Limitteri::targetLufs (t) - snap.lufs + 1.0f); // +1: glue/limiter losses

        setParam (state, "bass", bassFix);
        setParam (state, "air", airFix);
        setParam (state, "glue", glueSet);
        setParam (state, "width", widthSet);
        setParam (state, "loudness", loudSet);
        setParam (state, "assistant", 0.0f);

        assistantText = "SET: BASS " + juce::String (bassFix, 1) + " AIR " + juce::String (airFix, 1)
                        + " GLUE " + juce::String ((int) glueSet) + "% LOUD +" + juce::String (loudSet, 1);
    }

    int getLatencySamples() const override { return limiter.getLatency(); }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }

    juce::String getStatusText() const override
    {
        juce::String s = lufsText (lufs.load()) + " LUFS";
        if (assistantText.isNotEmpty())
            s = assistantText + "  |  " + s;
        return s;
    }

private:
    struct Accum
    {
        double low = 0, mid = 0, high = 0, mid2 = 0, side2 = 0, peak = 0, sumSq = 0;
        long samples = 0;
    };
    struct Snapshot { float lowDb, midDb, highDb, sideDb, crestDb, lufs, seconds; };

    void analyse (const juce::AudioBuffer<float>& b, int n, int nch) noexcept
    {
        for (auto& f : analysisLp) f.setCutoff (sr, 200.0f);
        for (auto& f : analysisHp) f.setCutoff (sr, 5000.0f);
        for (int i = 0; i < n; ++i)
        {
            const float l = b.getReadPointer (0)[i];
            const float r = nch > 1 ? b.getReadPointer (1)[i] : l;
            const float m = 0.5f * (l + r), s = 0.5f * (l - r);
            const float lo = analysisLp[0].lowPass (m, 0);
            const float hi = analysisHp[0].highPass (m, 0);
            const float md = m - lo - hi;
            acc.low += lo * lo; acc.high += hi * hi; acc.mid += md * md;
            acc.mid2 += m * m; acc.side2 += s * s;
            acc.peak = std::max (acc.peak, (double) std::max (std::abs (l), std::abs (r)));
            ++acc.samples;
        }
        inputLoud.process (b, n);
        snapLufs.store (inputLoud.integrated);
        // Publish a cheap snapshot for the message thread.
        const auto db = [] (double v, long count) { return 10.0f * (float) std::log10 (std::max (1.0e-12, v / std::max (1L, count))); };
        snapLow.store (db (acc.low, acc.samples));
        snapMid.store (db (acc.mid, acc.samples));
        snapHigh.store (db (acc.high, acc.samples));
        snapSide.store (db (acc.side2, acc.samples) - db (acc.mid2, acc.samples));
        const float rmsDb = db (acc.mid2 + acc.side2, acc.samples);
        snapCrest.store (20.0f * std::log10 ((float) std::max (1.0e-6, acc.peak)) - rmsDb);
        snapSeconds.store ((float) acc.samples / (float) sr);
    }

    Snapshot snapshot() const
    {
        return { snapLow.load(), snapMid.load(), snapHigh.load(), snapSide.load(), snapCrest.load(), snapLufs.load(), snapSeconds.load() };
    }

    double sr = 44100.0;
    dsp::Svf lowShelf, highShelf;
    dsp::Compressor glueComp;
    dsp::Adaa<dsp::shapers::Tanh> warm;
    dsp::OnePole sideLp;
    dsp::Limiter limiter;
    dsp::LoudnessMeter loud, inputLoud;
    std::array<dsp::OnePole, 1> analysisLp, analysisHp;
    Accum acc;
    std::atomic<float> snapLow { -100 }, snapMid { -100 }, snapHigh { -100 }, snapSide { -100 }, snapCrest { 0 },
        snapLufs { -70 }, snapSeconds { 0 };
    std::atomic<bool> analysisReset { false };
    std::atomic<float> grNow { 0.0f }, lufs { -70.0f }, integrated { -70.0f };
    bool wasOn = false;
    int ticks = 0;
    juce::String assistantText;
};

} // namespace afax
