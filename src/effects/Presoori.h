#pragma once

#include "EffectBase.h"
#include "dsp/Dynamics.h"

namespace afax
{

/** PaineKompura — single-band compressor in the spirit of FL Pressure. */
class Presoori final : public EffectBase
{
public:
    Presoori() : EffectBase (EffectId::presoori) {}

    enum P { threshold, ratio, attack, releaseTime, makeup, character,
             knee, autoMakeup, autoRelease, rmsBlend, link, lookahead, scSource, scHighPass, saturation, numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "threshold", "Threshold", -60.0f, 0.0f, -18.0f, Unit::dB, true);
        addFloat (g, "ratio", "Ratio", 1.0f, 20.0f, 4.0f, Unit::ratio, true, 4.0f);
        addFloat (g, "attack", "Attack", 0.05f, 200.0f, 10.0f, Unit::ms, true, 10.0f);
        addFloat (g, "release", "Release", 5.0f, 2000.0f, 120.0f, Unit::ms, true, 150.0f);
        addFloat (g, "makeup", "Gain", -12.0f, 24.0f, 0.0f, Unit::dB, true);
        addChoice (g, "character", "Character", { "Clean", "Opto", "FET", "VCA", "Vari-Mu" }, 0, true);
        addFloat (g, "knee", "Knee", 0.0f, 24.0f, 6.0f, Unit::dB, false);
        addBool (g, "automakeup", "Auto Gain", true, false);
        addBool (g, "autorelease", "Auto Release", false, false);
        addFloat (g, "rms", "Peak/RMS", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addFloat (g, "link", "Stereo Link", 0.0f, 100.0f, 100.0f, Unit::percent, false);
        addFloat (g, "lookahead", "Lookahead", 0.0f, 10.0f, 0.0f, Unit::ms, false);
        addChoice (g, "scsource", "Sidechain", { "Internal", "External" }, 0, false);
        addFloat (g, "schp", "SC High-Pass", 20.0f, 1000.0f, 20.0f, Unit::Hz, false, 120.0f);
        addFloat (g, "saturation", "Saturation", 0.0f, 100.0f, 0.0f, Unit::percent, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        comp.prepare (sr);
        lookaheadLine.setMaxSamples ((int) std::ceil (0.011 * sr), 2);
    }

    void release() override { lookaheadLine.release(); }

    void reset() override
    {
        comp.reset();
        lookaheadLine.clear();
        scFilter.reset();
        sat.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());

        dsp::Compressor::Settings s;
        s.threshold = p (threshold);
        s.ratio = p (ratio);
        s.knee = p (knee);
        s.attackMs = p (attack);
        s.releaseMs = p (releaseTime);
        s.rmsBlend = p (rmsBlend) / 100.0f;
        s.link = p (link) / 100.0f;
        s.autoRelease = pb (autoRelease);
        s.character = static_cast<dsp::Compressor::Character> (pi (character));
        comp.setSettings (s);

        // External listens only to the key: with no key input, nothing is compressed (and
        // there is nothing for Auto Gain to make up for).
        const bool external = pi (scSource) == 1;
        const int keyCh = external && c.sidechain != nullptr ? c.sidechain->getNumChannels() : 0;
        const bool noInput = external && keyCh == 0;
        keyWatch.update (external, c.sidechain, n, sr);
        const float makeupDb = p (makeup) + (pb (autoMakeup) && ! noInput ? dsp::Compressor::autoMakeupDb (s) : 0.0f);
        const float makeupGain = dsp::dbToGain (makeupDb);
        const float hp = p (scHighPass);
        const bool useHp = hp > 21.0f;
        if (useHp)
            scFilter.setup (true, sr, hp, 2);
        latency.store ((int) std::round (p (lookahead) * 0.001 * sr));
        const int la = latency.load();
        const float satAmt = p (saturation) / 100.0f;
        const float drive = 1.0f + satAmt * 4.0f;
        const bool fet = s.character == dsp::Compressor::Character::fet;

        for (int i = 0; i < n; ++i)
        {
            float det[2] {};
            for (int ch = 0; ch < nch; ++ch)
            {
                float d = noInput ? 0.0f
                                  : external ? c.sidechain->getReadPointer (std::min (ch, keyCh - 1))[i]
                                             : b.getReadPointer (ch)[i];
                if (useHp)
                    d = scFilter.process (d, ch);
                det[ch] = d;
            }
            float g[2];
            comp.process (det[0], det[1], g[0], g[1], nch);

            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                float v = x[i];
                if (la > 0)
                {
                    lookaheadLine.push (ch, v);
                    v = lookaheadLine.readInt (ch, la);
                }
                v *= g[ch];
                if (satAmt > 0.0f || fet)
                {
                    const float d = fet ? drive * 1.3f : drive;
                    v = sat.process (v * d, ch) / d;
                }
                x[i] = v * makeupGain;
            }
            if (la > 0)
                lookaheadLine.advance();
        }
        grNow.store (comp.takeGainReduction());
    }

    int getLatencySamples() const override { return latency.load(); }
    bool usesSidechain() const override { return true; }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }
    juce::String getStatusText() const override
    {
        return keyWatch.isMissing() ? juce::String ("NO KEY: ROUTE A SIDECHAIN IN") : "GR -" + juce::String (grNow.load(), 1) + " dB";
    }
    bool isWarning() const override { return keyWatch.isMissing(); }

private:
    double sr = 44100.0;
    dsp::Compressor comp;
    dsp::CutFilter scFilter;
    dsp::Adaa<dsp::shapers::Tanh> sat;
    dsp::DelayLine lookaheadLine;
    dsp::KeyWatch keyWatch;
    std::atomic<int> latency { 0 };
    std::atomic<float> grNow { 0.0f };
};

} // namespace afax
