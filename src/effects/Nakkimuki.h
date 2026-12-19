#pragma once

#include "EffectBase.h"
#include "dsp/Dynamics.h"

namespace afax
{

/** Nakkimuki — the fattener. Two macros (Fat, Grease) drive multiband saturation,
    psychoacoustic bass, parallel squash and a harmonic exciter, loudness-matched so
    "fatter" never just means "louder". */
class Nakkimuki final : public EffectBase
{
public:
    Nakkimuki() : EffectBase (EffectId::nakkimuki) {}

    enum P { fat, grease, source, autoGain, low, mid, high, sub, squash, ceiling, monoBass, numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "fat", "Fat", 0.0f, 100.0f, 35.0f, Unit::percent, true);
        addFloat (g, "grease", "Grease", 0.0f, 100.0f, 20.0f, Unit::percent, true);
        addChoice (g, "source", "Source", { "Drums", "Bass", "Vocal", "Synth", "Mix Bus" }, 0, true);
        addBool (g, "autogain", "Auto Gain", true, true);
        addFloat (g, "low", "Low Drive", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "mid", "Mid Drive", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "high", "Exciter", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "sub", "Sub Weight", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "squash", "Squash", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addBool (g, "ceiling", "Ceiling Clip", true, false);
        addBool (g, "monobass", "Mono Bass", true, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        const juce::dsp::ProcessSpec s2 { sr, spec.maximumBlockSize, 2 };
        for (auto* f : { &x1, &x2, &ap2 })
            f->prepare (s2);
        ap2.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
        squashComp.prepare (sr);
        ag.prepare (sr, (int) spec.maximumBlockSize);
    }

    void reset() override
    {
        for (auto* f : { &x1, &x2, &ap2 })
            f->reset();
        lowSat.reset(); midSat.reset(); highSat.reset(); clip.reset();
        subLp.reset(); subHp.reset();
        squashComp.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const float inRms = dsp::blockRms (b, n);

        // Source re-maps the crossovers and how hard each region is pushed.
        struct Voicing { float f1, f2, low, mid, high, sub, squash; };
        static constexpr Voicing voicings[] {
            { 150.0f, 2500.0f, 1.0f, 0.8f, 0.8f, 1.0f, 1.0f },  // Drums
            { 110.0f, 1500.0f, 1.2f, 0.9f, 0.4f, 1.3f, 0.6f },  // Bass
            { 220.0f, 3500.0f, 0.5f, 1.0f, 0.9f, 0.2f, 0.8f },  // Vocal
            { 160.0f, 3000.0f, 0.9f, 1.0f, 1.0f, 0.8f, 0.7f },  // Synth
            { 120.0f, 4000.0f, 0.6f, 0.5f, 0.5f, 0.6f, 0.5f },  // Mix bus (gentle)
        };
        const auto& v = voicings[juce::jlimit (0, 4, pi (source))];
        x1.setCutoffFrequency (v.f1);
        x2.setCutoffFrequency (v.f2);
        ap2.setCutoffFrequency (v.f2);
        subLp.setCutoff (sr, v.f1 * 0.8f);
        subHp.setCutoff (sr, 30.0f);

        const float F = p (fat) / 100.0f, G = p (grease) / 100.0f;
        const float lowDrive = 1.0f + 5.0f * F * v.low * p (low) / 100.0f;
        const float midDrive = 1.0f + 4.0f * (0.4f * F + G) * v.mid * p (mid) / 100.0f;
        const float midBias = 0.35f * G;
        const float exciter = 0.35f * (0.6f * F + 0.4f * G) * v.high * p (high) / 100.0f;
        const float subAmt = 0.6f * F * v.sub * p (sub) / 100.0f;
        const float squashMix = 0.6f * F * v.squash * p (squash) / 100.0f;
        const bool mono = pb (monoBass);
        const bool clipOn = pb (ceiling);

        dsp::Compressor::Settings cs;
        cs.threshold = -30.0f; cs.ratio = 6.0f; cs.knee = 6.0f; cs.attackMs = 3.0f; cs.releaseMs = 80.0f; cs.link = 1.0f;
        squashComp.setSettings (cs);

        for (int i = 0; i < n; ++i)
        {
            float lo[2] {}, mi[2] {}, hi[2] {};
            for (int ch = 0; ch < nch; ++ch)
            {
                float rest;
                x1.processSample (ch, b.getReadPointer (ch)[i], lo[ch], rest);
                x2.processSample (ch, rest, mi[ch], hi[ch]);
                lo[ch] = ap2.processSample (ch, lo[ch]);
            }
            if (mono && nch == 2)
                lo[0] = lo[1] = 0.5f * (lo[0] + lo[1]);

            float g0, g1;
            squashComp.process (mi[0], nch > 1 ? mi[1] : mi[0], g0, g1, nch);
            const float sg[2] { g0, g1 };

            for (int ch = 0; ch < nch; ++ch)
            {
                // Low: warm saturation plus psychoacoustic harmonics of the sub.
                float l = lowSat.process (lo[ch] * lowDrive, ch) / std::sqrt (lowDrive);
                const float harm = subHp.highPass (std::abs (subLp.lowPass (lo[ch], ch)) * 2.0f, ch);
                l += subAmt * harm;

                // Mid: asymmetric "grease" saturation and parallel squash.
                float m = (midSat.process (mi[ch] * midDrive + midBias, ch) - std::tanh (midBias)) / std::sqrt (midDrive);
                m += squashMix * mi[ch] * sg[ch] * 2.0f;

                // High: keep the original, add saturated harmonics on top (exciter).
                const float h = hi[ch] + exciter * highSat.process (hi[ch] * 4.0f, ch);

                float y = l + m + h;
                if (clipOn)
                    y = 0.98f * clip.process (y / 0.98f, ch);
                b.getWritePointer (ch)[i] = y;
            }
        }

        if (pb (autoGain))
            b.applyGain (0, n, ag.update (inRms, dsp::blockRms (b, n)));
    }

private:
    double sr = 44100.0;
    juce::dsp::LinkwitzRileyFilter<float> x1, x2, ap2;
    dsp::Adaa<dsp::shapers::Tanh> lowSat, midSat;
    dsp::Adaa<dsp::shapers::Atan> highSat;
    dsp::Adaa<dsp::shapers::Cubic> clip;
    dsp::OnePole subLp, subHp;
    dsp::Compressor squashComp;
    dsp::AutoGain ag;
};

} // namespace afax
