#pragma once

#include "EffectBase.h"
#include "dsp/Dynamics.h"

namespace afax
{

/** MultiKompro — 3-band compressor with downward and upward ("both ways") compression
    on phase-coherent Linkwitz-Riley crossovers. */
class Moltibandi final : public EffectBase
{
public:
    Moltibandi() : EffectBase (EffectId::moltibandi) {}

    static constexpr int numBands = 3;
    enum P { lowAmount, midAmount, highAmount, speed, upward, lowX, highX,
             lowThr, lowGain, midThr, midGain, highThr, highGain,
             autoGain, scSource, numParams }; // v0.5.0: autoGain, scSource appended

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        setGroup ("Main");
        addFloat (g, "lowamount", "Low Amount", 0.0f, 100.0f, 30.0f, Unit::percent, true);
        addFloat (g, "midamount", "Mid Amount", 0.0f, 100.0f, 30.0f, Unit::percent, true);
        addFloat (g, "highamount", "High Amount", 0.0f, 100.0f, 30.0f, Unit::percent, true);
        addFloat (g, "speed", "Speed", 0.0f, 100.0f, 50.0f, Unit::percent, true);
        addFloat (g, "upward", "Upward", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        setGroup ("Crossovers");
        addFloat (g, "lowx", "Low/Mid", 40.0f, 1000.0f, 200.0f, Unit::Hz, false, 200.0f);
        addFloat (g, "highx", "Mid/High", 1000.0f, 12000.0f, 3000.0f, Unit::Hz, false, 3000.0f);
        setGroup ("Low band");
        addFloat (g, "lowthr", "Low Threshold", -60.0f, 0.0f, -24.0f, Unit::dB, false);
        addFloat (g, "lowgain", "Low Gain", -12.0f, 12.0f, 0.0f, Unit::dB, false);
        setGroup ("Mid band");
        addFloat (g, "midthr", "Mid Threshold", -60.0f, 0.0f, -24.0f, Unit::dB, false);
        addFloat (g, "midgain", "Mid Gain", -12.0f, 12.0f, 0.0f, Unit::dB, false);
        setGroup ("High band");
        addFloat (g, "highthr", "High Threshold", -60.0f, 0.0f, -24.0f, Unit::dB, false);
        addFloat (g, "highgain", "High Gain", -12.0f, 12.0f, 0.0f, Unit::dB, false);
        // v0.5.0 (appended). Projects saved before 0.5.0 load with Auto Gain off (see legacyDefaults).
        setGroup ("Main");
        addBool (g, "autogain", "Auto Gain", true, true);
        setGroup ("Sidechain");
        addChoice (g, "scsource", "Sidechain", { "Internal", "External" }, 0, false);
        orderUiGroups ({ "Main", "Crossovers", "Low band", "Mid band", "High band", "Sidechain" });
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        const juce::dsp::ProcessSpec s2 { spec.sampleRate, spec.maximumBlockSize, 2 };
        for (auto* f : { &x1, &x2, &ap2, &k1, &k2, &kap2 })
            f->prepare (s2);
        ap2.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
        kap2.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
        ag.prepare (sr, (int) spec.maximumBlockSize);
    }

    void reset() override
    {
        for (auto* f : { &x1, &x2, &ap2, &k1, &k2, &kap2 })
            f->reset();
        env = {};
        gainDb = {};
        lastGain = 1.0f;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const float inRms = dsp::blockRms (b, n);

        const float f1 = p (lowX);
        const float f2 = std::max (p (highX), f1 * 1.5f);
        x1.setCutoffFrequency (f1);
        x2.setCutoffFrequency (f2);
        ap2.setCutoffFrequency (f2);

        // External key: split it with its own crossovers so each band listens to the
        // same band of the key (kick ducks the lows, vocal ducks the mids).
        // External listens only to the key: with no key connected, nothing is compressed.
        const bool external = pi (scSource) == 1;
        const int kch = external && c.sidechain != nullptr ? std::min (2, c.sidechain->getNumChannels()) : 0;
        if (kch > 0)
        {
            k1.setCutoffFrequency (f1);
            k2.setCutoffFrequency (f2);
            kap2.setCutoffFrequency (f2);
        }

        const float sp = p (speed) / 100.0f;
        const float attackMs = 30.0f * std::pow (1.0f / 30.0f, sp);   // 30 ms .. 1 ms
        const float releaseMs = 400.0f * std::pow (0.1f, sp);         // 400 ms .. 40 ms
        const float envAtt = dsp::msToCoeff (attackMs * 0.5f, sr), envRel = dsp::msToCoeff (releaseMs * 0.5f, sr);
        const float gAtt = dsp::msToCoeff (attackMs, sr), gRel = dsp::msToCoeff (releaseMs, sr);
        const float up = p (upward) / 100.0f;

        const float amount[numBands] { p (lowAmount), p (midAmount), p (highAmount) };
        const float thr[numBands] { p (lowThr), p (midThr), p (highThr) };
        const float makeup[numBands] { p (lowGain), p (midGain), p (highGain) };
        float ratio[numBands];
        for (int k = 0; k < numBands; ++k)
            ratio[k] = 1.0f + amount[k] / 100.0f * 7.0f;

        float blockGr[numBands] {};

        for (int i = 0; i < n; ++i)
        {
            float bands[numBands][2] {};
            for (int ch = 0; ch < nch; ++ch)
            {
                const float x = b.getReadPointer (ch)[i];
                float lo, rest, mid, hi;
                x1.processSample (ch, x, lo, rest);
                x2.processSample (ch, rest, mid, hi);
                lo = ap2.processSample (ch, lo); // keep the low band phase-aligned with mid + high
                bands[0][ch] = lo;
                bands[1][ch] = mid;
                bands[2][ch] = hi;
            }

            float keyBands[numBands] {};
            for (int ch = 0; ch < kch; ++ch)
            {
                float lo, rest, mid, hi;
                k1.processSample (ch, c.sidechain->getReadPointer (ch)[i], lo, rest);
                k2.processSample (ch, rest, mid, hi);
                lo = kap2.processSample (ch, lo);
                keyBands[0] = std::max (keyBands[0], std::abs (lo));
                keyBands[1] = std::max (keyBands[1], std::abs (mid));
                keyBands[2] = std::max (keyBands[2], std::abs (hi));
            }

            for (int k = 0; k < numBands; ++k)
            {
                float lvl = 0.0f;
                if (external)
                    lvl = keyBands[k];
                else
                    for (int ch = 0; ch < nch; ++ch)
                        lvl = std::max (lvl, std::abs (bands[k][ch]));
                auto& e = env[(size_t) k];
                e = lvl + (lvl > e ? envAtt : envRel) * (e - lvl);
                const float db = dsp::gainToDb (e);

                float target = 0.0f;
                if (db > thr[k])
                    target = (thr[k] - db) * (1.0f - 1.0f / ratio[k]);
                else if (up > 0.0f && db > -80.0f)
                    target = std::min (12.0f, (thr[k] - db) * up * 0.5f * (amount[k] / 100.0f))
                             * juce::jlimit (0.0f, 1.0f, (db + 70.0f) / 20.0f);

                auto& gd = gainDb[(size_t) k];
                gd = target + (target < gd ? gAtt : gRel) * (gd - target);
                blockGr[k] = std::min (blockGr[k], gd);

                const float g = dsp::dbToGain (gd + makeup[k]);
                for (int ch = 0; ch < nch; ++ch)
                    bands[k][ch] *= g;
            }

            for (int ch = 0; ch < nch; ++ch)
                b.getWritePointer (ch)[i] = bands[0][ch] + bands[1][ch] + bands[2][ch];
        }

        // Auto Gain (v0.5.0): keep the output as loud as the input, so the
        // compression is judged by its sound, not by being quieter.
        const float gStart = lastGain;
        const float gEnd = pb (autoGain) ? ag.update (inRms, dsp::blockRms (b, n)) : 1.0f;
        lastGain = gEnd;
        if (std::abs (gStart - 1.0f) > 1.0e-6f || std::abs (gEnd - 1.0f) > 1.0e-6f)
            for (int ch = 0; ch < nch; ++ch)
            {
                auto* d = b.getWritePointer (ch);
                for (int i = 0; i < n; ++i)
                    d[i] *= gStart + (gEnd - gStart) * (float) (i + 1) / (float) n;
            }

        float worst = 0.0f;
        for (int k = 0; k < numBands; ++k)
        {
            bandGr[(size_t) k].store (-blockGr[k]);
            worst = std::max (worst, -blockGr[k]);
        }
        grNow.store (worst);
    }

    bool usesSidechain() const override { return true; }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }
    juce::String getStatusText() const override
    {
        return "L -" + juce::String (bandGr[0].load(), 1) + "  M -" + juce::String (bandGr[1].load(), 1)
               + "  H -" + juce::String (bandGr[2].load(), 1) + " dB";
    }

private:
    double sr = 44100.0;
    juce::dsp::LinkwitzRileyFilter<float> x1, x2, ap2, k1, k2, kap2;
    dsp::AutoGain ag;
    float lastGain = 1.0f;
    std::array<float, numBands> env {}, gainDb {};
    std::array<std::atomic<float>, numBands> bandGr {};
    std::atomic<float> grNow { 0.0f };
};

} // namespace afax
