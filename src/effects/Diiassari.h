#pragma once

#include "EffectBase.h"
#include "dsp/Dynamics.h"

namespace afax
{

/** Shhh! (internal key "diiassari") — de-esser with a level-independent (relative) detector, split-band or
    wideband reduction, and automatic frequency tracking. */
class Diiassari final : public EffectBase
{
public:
    Diiassari() : EffectBase (EffectId::diiassari) {}

    enum P { threshold, frequency, range, mode, listen, tracking, detection, attack, releaseTime,
             scSource, numParams }; // v0.5.0: scSource appended

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "threshold", "Threshold", -40.0f, 0.0f, -14.0f, Unit::dB, true);
        addFloat (g, "freq", "Frequency", 2000.0f, 16000.0f, 6500.0f, Unit::Hz, true, 6000.0f);
        addFloat (g, "range", "Max Reduction", 0.0f, 24.0f, 10.0f, Unit::dB, true);
        addChoice (g, "mode", "Mode", { "Split-band", "Wideband" }, 0, true);
        addBool (g, "listen", "Listen", false, true);
        addBool (g, "tracking", "Auto-Track", true, false);
        addChoice (g, "detection", "Detection", { "Relative", "Absolute" }, 0, false);
        addFloat (g, "attack", "Attack", 0.1f, 10.0f, 0.5f, Unit::ms, false);
        addFloat (g, "release", "Release", 5.0f, 300.0f, 50.0f, Unit::ms, false, 50.0f);
        // v0.5.0 (appended): the detector listens to the sidechain (key) input when External,
        // for example a dry vocal keying the de-essing of its reverb or doubles.
        addChoice (g, "scsource", "Sidechain", { "Internal", "External" }, 0, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        trackedFreq = 6500.0f;
    }

    void reset() override
    {
        split.reset();
        detBand.reset();
        for (auto& f : probe)
            f.reset();
        bandEnv.reset();
        fullEnv.reset();
        grEnv = 0.0f;
        probeEnv = {};
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());

        const float userFreq = p (frequency);
        const bool track = pb (tracking);
        float f = track ? trackedFreq : userFreq;
        f = juce::jlimit (userFreq * 0.6f, userFreq * 1.6f, f);

        split.setup (dsp::Svf::Type::highPass, sr, f, 0.707f);
        detBand.setup (dsp::Svf::Type::bandPass, sr, f * 1.2f, 1.0f);
        if (track)
            for (int k = 0; k < 5; ++k)
                probe[(size_t) k].setup (dsp::Svf::Type::bandPass, sr, userFreq * probeRatios[(size_t) k], 3.0f);

        bandEnv.setup (sr, 0.5f, 30.0f);
        fullEnv.setup (sr, 0.5f, 30.0f);
        const float att = dsp::msToCoeff (p (attack), sr);
        const float rel = dsp::msToCoeff (p (releaseTime), sr);
        const float thr = p (threshold);
        const float maxGr = p (range);
        const bool relative = pi (detection) == 0;
        const bool wide = pi (mode) == 1;
        const bool listenOn = pb (listen);
        // External listens only to the key: with no key connected, nothing is de-essed.
        const bool external = pi (scSource) == 1;
        const int keyCh = external && c.sidechain != nullptr ? std::min (2, c.sidechain->getNumChannels()) : 0;
        float blockGr = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            // Detector on the mono sum (of the key input when External).
            float mono = 0.0f;
            if (keyCh > 0)
            {
                for (int ch = 0; ch < keyCh; ++ch)
                    mono += c.sidechain->getReadPointer (ch)[i];
                mono /= (float) keyCh;
            }
            else if (! external)
            {
                for (int ch = 0; ch < nch; ++ch)
                    mono += b.getReadPointer (ch)[i];
                mono /= (float) nch;
            }

            const float band = detBand.process (mono, 0);
            const float be = bandEnv.process (std::abs (band), 0);
            const float fe = fullEnv.process (std::abs (mono), 0);
            const float level = relative ? dsp::gainToDb (be) - dsp::gainToDb (fe) // ≈0 dB when sibilance dominates, -20..-30 dB on vowels
                                         : dsp::gainToDb (be);
            const float over = level - thr;
            const float target = (be > 1.0e-4f && over > 0.0f) ? std::min (maxGr, over * 0.75f) : 0.0f;
            grEnv = target + (target > grEnv ? att : rel) * (grEnv - target);
            const float g = dsp::dbToGain (-grEnv);
            blockGr = std::max (blockGr, grEnv);

            if (track && target > 0.0f)
                for (int k = 0; k < 5; ++k)
                {
                    const float v = std::abs (probe[(size_t) k].process (mono, 0));
                    probeEnv[(size_t) k] = v + 0.999f * (probeEnv[(size_t) k] - v);
                }

            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                const float hi = split.process (x[i], ch);
                const float lo = x[i] - hi; // complementary split: lo + hi == x exactly
                if (listenOn)
                    x[i] = wide ? x[i] * (1.0f - g) : hi * (1.0f - g); // hear only what is removed
                else
                    x[i] = wide ? x[i] * g : lo + hi * g;
            }
        }

        if (track)
        {
            int best = 0;
            for (int k = 1; k < 5; ++k)
                if (probeEnv[(size_t) k] > probeEnv[(size_t) best])
                    best = k;
            if (probeEnv[(size_t) best] > 1.0e-4f)
                trackedFreq += 0.05f * (userFreq * probeRatios[(size_t) best] - trackedFreq);
        }
        else
        {
            trackedFreq = userFreq;
        }
        grNow.store (blockGr);
        freqNow.store (f);
    }

    bool usesSidechain() const override { return true; }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }
    juce::String getStatusText() const override
    {
        return "GR -" + juce::String (grNow.load(), 1) + " dB  @ " + juce::String (freqNow.load() / 1000.0f, 1) + " kHz";
    }

private:
    double sr = 44100.0;
    dsp::Svf split, detBand;
    std::array<dsp::Svf, 5> probe;
    std::array<float, 5> probeEnv {};
    static constexpr std::array<float, 5> probeRatios { 0.7f, 0.85f, 1.0f, 1.2f, 1.45f };
    dsp::EnvelopeFollower bandEnv, fullEnv;
    float grEnv = 0.0f;
    float trackedFreq = 6500.0f;
    std::atomic<float> grNow { 0.0f }, freqNow { 6500.0f };
};

} // namespace afax
