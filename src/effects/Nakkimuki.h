#pragma once

#include "EffectBase.h"
#include "dsp/Dynamics.h"

namespace afax
{

/** Nakkimuki — the fattener. Two macros (Fat, Grease) drive multiband saturation,
    psychoacoustic bass, parallel squash and a harmonic exciter, loudness-matched so
    "fatter" never just means "louder". Lard adds punch on top: a transient shaper
    that lifts every hit, a heavily squashed parallel layer and extra low-end weight. */
class Nakkimuki final : public EffectBase
{
public:
    Nakkimuki() : EffectBase (EffectId::nakkimuki) {}

    enum P { fat, grease, lard, source, autoGain, low, mid, high, sub, squash, ceiling, monoBass,
             quality, // v0.5.0
             level,   // v0.6.0
             numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "fat", "Fat", 0.0f, 100.0f, 35.0f, Unit::percent, true);
        addFloat (g, "grease", "Grease", 0.0f, 100.0f, 20.0f, Unit::percent, true);
        addFloat (g, "lard", "Lard", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        // New sources are appended so saved projects keep their source.
        addChoice (g, "source", "Source", { "Drums", "Bass", "Vocal", "Synth", "Mix Bus", "Kick", "Snare", "Hat", "Cymbals" }, 0, true);
        addBool (g, "autogain", "Auto Gain", true, true);
        addFloat (g, "low", "Low Drive", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "mid", "Mid Drive", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "high", "Exciter", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "sub", "Sub Weight", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "squash", "Squash", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addBool (g, "ceiling", "Ceiling Clip", true, false);
        addBool (g, "monobass", "Mono Bass", true, false);
        // v0.5.0 (appended): High runs the saturation at twice the sample rate.
        addChoice (g, "quality", "Quality", { "Eco", "High (2x)" }, 0, false);
        // v0.6.0 (appended).
        setVersionHint (2);
        addFloat (g, "level", "Level", -24.0f, 12.0f, 0.0f, Unit::dB, true);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampler->initProcessing (spec.maximumBlockSize);
        cores[0].prepare (sr, spec.maximumBlockSize, false);
        cores[1].prepare (sr * 2.0, spec.maximumBlockSize * 2, true);
        ag.prepare (sr);
    }

    void release() override { oversampler.reset(); }

    void reset() override
    {
        for (auto& k : cores)
            k.reset();
        if (oversampler != nullptr)
            oversampler->reset();
        lastGain = 1.0f;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const float inRms = dsp::blockRms (b, n);

        // Source re-maps the crossovers, how hard each region is pushed, and how Lard
        // finds the hits (punch = transient lift, slowMs = how long a hit's attack lasts).
        struct Voicing { float f1, f2, low, mid, high, sub, squash, punch, slowMs; };
        static constexpr Voicing voicings[] {
            { 150.0f, 2500.0f, 1.0f, 0.8f, 0.8f, 1.0f, 1.0f, 1.0f, 14.0f },  // Drums (whole kit)
            { 110.0f, 1500.0f, 1.2f, 0.9f, 0.4f, 1.3f, 0.6f, 0.6f, 20.0f },  // Bass
            { 220.0f, 3500.0f, 0.5f, 1.0f, 0.9f, 0.2f, 0.8f, 0.4f, 20.0f },  // Vocal
            { 160.0f, 3000.0f, 0.9f, 1.0f, 1.0f, 0.8f, 0.7f, 0.7f, 16.0f },  // Synth
            { 120.0f, 4000.0f, 0.6f, 0.5f, 0.5f, 0.6f, 0.5f, 0.5f, 25.0f },  // Mix bus (gentle)
            {  90.0f, 2200.0f, 1.4f, 0.7f, 0.6f, 1.5f, 0.9f, 1.2f, 12.0f },  // Kick: thump, weight and beater click
            { 180.0f, 3200.0f, 0.8f, 1.3f, 0.9f, 0.3f, 1.2f, 1.1f, 10.0f },  // Snare: body, crack and ring
            { 450.0f, 6500.0f, 0.2f, 0.6f, 1.3f, 0.0f, 0.5f, 0.9f,  4.0f },  // Hat: tight tick and sizzle
            { 300.0f, 5000.0f, 0.2f, 0.5f, 1.1f, 0.0f, 0.8f, 0.5f,  8.0f },  // Cymbals: wash and shimmer
        };
        constexpr int numSources = (int) std::size (voicings);
        const auto& v = voicings[juce::jlimit (0, numSources - 1, pi (source))];
        const float F = p (fat) / 100.0f, G = p (grease) / 100.0f, L = p (lard) / 100.0f;
        const float lowDrive = 1.0f + 9.0f * F * v.low * (p (low) / 100.0f) * (1.0f + 0.6f * L);
        const float midDrive = 1.0f + 7.0f * (0.4f * F + G) * v.mid * p (mid) / 100.0f;
        const float midBias = 0.45f * G;
        const float exciter = 0.55f * (0.6f * F + 0.4f * G) * v.high * p (high) / 100.0f;
        const float subAmt = F * v.sub * (p (sub) / 100.0f) * (1.0f + 0.5f * L);
        const float squashMix = F * v.squash * p (squash) / 100.0f;

        // Lard: up to +12 dB on each attack, plus a squashed, saturated parallel layer.
        const float punchAmt = 1.6f * L * v.punch;
        const float lardMix = 0.4f * L;
        const bool clipOn = pb (ceiling);
        // The whole saturation core runs on `data` at `rate`: the plugin rate (Eco), or
        // twice that inside the oversampler (High), which keeps harmonics from folding back.
        auto runCore = [&] (Core& k, float* const* data, int num, double rate)
        {
            k.x1.setCutoffFrequency (v.f1);
            k.x2.setCutoffFrequency (v.f2);
            k.ap2.setCutoffFrequency (v.f2);
            k.subLp.setCutoff (rate, v.f1 * 0.8f);
            k.subHp.setCutoff (rate, 30.0f);

            k.punchFast.setup (rate, 0.3f, 90.0f);
            k.punchSlow.setup (rate, v.slowMs, 90.0f);
            const bool mono = pb (monoBass);

            dsp::Compressor::Settings cs;
            cs.threshold = -30.0f; cs.ratio = 6.0f; cs.knee = 6.0f; cs.attackMs = 3.0f; cs.releaseMs = 80.0f; cs.link = 1.0f;
            k.squashComp.setSettings (cs);
            dsp::Compressor::Settings ls;
            ls.threshold = -30.0f; ls.ratio = 10.0f; ls.knee = 6.0f; ls.attackMs = 6.0f; ls.releaseMs = 40.0f; ls.link = 1.0f;
            k.lardComp.setSettings (ls);
            const float lardMakeup = dsp::dbToGain (6.0f);

            for (int i = 0; i < num; ++i)
            {
                // Transient detector on the dry input, linked across channels.
                float punchGain = 1.0f;
                if (punchAmt > 0.0f)
                {
                    float d = std::abs (data[0][i]);
                    if (nch > 1)
                        d = std::max (d, std::abs (data[1][i]));
                    const float fastEnv = k.punchFast.process (d, 0);
                    const float slowEnv = k.punchSlow.process (d, 0);
                    const float liftDb = dsp::gainToDb ((fastEnv + 1.0e-6f) / (slowEnv + 1.0e-6f));
                    punchGain = dsp::dbToGain (juce::jlimit (0.0f, 12.0f, liftDb * punchAmt));
                }

                float lo[2] {}, mi[2] {}, hi[2] {};
                for (int ch = 0; ch < nch; ++ch)
                {
                    float rest;
                    k.x1.processSample (ch, data[ch][i], lo[ch], rest);
                    k.x2.processSample (ch, rest, mi[ch], hi[ch]);
                    lo[ch] = k.ap2.processSample (ch, lo[ch]);
                }
                if (mono && nch == 2)
                    lo[0] = lo[1] = 0.5f * (lo[0] + lo[1]);

                float g0, g1;
                k.squashComp.process (mi[0], nch > 1 ? mi[1] : mi[0], g0, g1, nch);
                const float sg[2] { g0, g1 };

                float y[2] {};
                for (int ch = 0; ch < nch; ++ch)
                {
                    // Low: warm saturation plus psychoacoustic harmonics of the sub.
                    float l = k.lowSat.process (lo[ch] * lowDrive, ch) / std::sqrt (lowDrive);
                    const float harm = k.subHp.highPass (std::abs (k.subLp.lowPass (lo[ch], ch)) * 2.0f, ch);
                    l += subAmt * harm;

                    // Mid: asymmetric "grease" saturation and parallel squash.
                    float m = (k.midSat.process (mi[ch] * midDrive + midBias, ch) - std::tanh (midBias)) / std::sqrt (midDrive);
                    m += squashMix * mi[ch] * sg[ch] * 2.0f;

                    // High: keep the original, add saturated harmonics on top (exciter).
                    const float h = hi[ch] + exciter * k.highSat.process (hi[ch] * 4.0f, ch);

                    y[ch] = l + m + h;
                }

                if (lardMix > 0.0f)
                {
                    float lg0, lg1;
                    k.lardComp.process (y[0], nch > 1 ? y[1] : y[0], lg0, lg1, nch);
                    const float lg[2] { lg0, lg1 };
                    for (int ch = 0; ch < nch; ++ch)
                        y[ch] += lardMix * k.lardSat.process (y[ch] * lg[ch] * lardMakeup, ch);
                }

                for (int ch = 0; ch < nch; ++ch)
                    data[ch][i] = y[ch] * punchGain;
            }
        };

        // Loudness match first, then the ceiling, so the clip guards the real output
        // and Lard's lifted hits are not shaved off before Auto Gain brings them down.
        auto finish = [&] (Core& k, float* const* data, int num)
        {
            const float outRms = dsp::blockRms (juce::AudioBuffer<float> (data, nch, num), num);
            const float gStart = lastGain;
            const float gEnd = (pb (autoGain) ? ag.update (inRms, outRms, n) : 1.0f) * dsp::dbToGain (p (level));
            lastGain = gEnd;
            for (int ch = 0; ch < nch; ++ch)
                for (int i = 0; i < num; ++i)
                {
                    float out = data[ch][i] * (gStart + (gEnd - gStart) * (float) (i + 1) / (float) num);
                    if (clipOn)
                        out = 0.98f * k.clip.process (out / 1.47f, ch); // unity gain below the knee, 0.98 at most (v0.5.0: was +3.5 dB)
                    data[ch][i] = out;
                }
        };

        const bool useHigh = pi (quality) == 1 && oversampler != nullptr;
        if (useHigh != lastHigh)
        {
            cores[useHigh ? 0 : 1].reset(); // the idle core starts clean next time
            lastHigh = useHigh;
        }
        if (! useHigh)
        {
            runCore (cores[0], b.getArrayOfWritePointers(), n, sr);
            finish (cores[0], b.getArrayOfWritePointers(), n);
            return;
        }
        juce::dsp::AudioBlock<float> block (b.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
        auto up = oversampler->processSamplesUp (block);
        float* ptrs[2] { up.getChannelPointer (0), up.getChannelPointer (nch > 1 ? 1 : 0) };
        runCore (cores[1], ptrs, (int) up.getNumSamples(), sr * 2.0);
        finish (cores[1], ptrs, (int) up.getNumSamples());
        oversampler->processSamplesDown (block);
        if (clipOn) // the filter on the way down can swing a clipped edge a little over
            for (int ch = 0; ch < nch; ++ch)
                juce::FloatVectorOperations::clip (b.getWritePointer (ch), b.getReadPointer (ch), -1.0f, 1.0f, n);
    }

    int getLatencySamples() const override
    {
        return pi (quality) == 1 && oversampler != nullptr ? (int) std::round (oversampler->getLatencyInSamples()) : 0;
    }

    juce::String getStatusText() const override
    {
        static const char* names[] = { "Drums", "Bass", "Vocal", "Synth", "Mix bus", "Kick", "Snare", "Hat", "Cymbals" };
        auto text = juce::String (names[juce::jlimit (0, 8, pi (source))]) + ", fat " + juce::String (juce::roundToInt (p (fat)))
                    + " %, grease " + juce::String (juce::roundToInt (p (grease))) + " %";
        if (p (lard) > 0.5f)
            text << ", lard " << juce::roundToInt (p (lard)) << " %";
        return text;
    }

private:
    double sr = 44100.0;
    /** Everything that depends on the rate it runs at: one core for Eco, one for High. */
    struct Core
    {
        juce::dsp::LinkwitzRileyFilter<float> x1, x2, ap2;
        dsp::Adaa<dsp::shapers::Tanh> lowSat, midSat;
        dsp::Adaa<dsp::shapers::Atan> highSat;
        dsp::Adaa<dsp::shapers::Tanh> lardSat;
        dsp::Adaa<dsp::shapers::Cubic> clip;
        dsp::OnePole subLp, subHp;
        dsp::Compressor squashComp, lardComp;
        dsp::EnvelopeFollower punchFast, punchSlow;

        void prepare (double rate, juce::uint32 maxBlock, bool oversampled)
        {
            for (auto* sat : { &lowSat, &midSat, &lardSat })
                sat->stepInEarly (true); // each works on part of the sound, or beside it
            highSat.stepInEarly (true);
            clip.stepInEarly (oversampled);
            const juce::dsp::ProcessSpec s2 { rate, maxBlock, 2 };
            for (auto* f : { &x1, &x2, &ap2 })
                f->prepare (s2);
            ap2.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
            squashComp.prepare (rate);
            lardComp.prepare (rate);
        }
        void reset()
        {
            for (auto* f : { &x1, &x2, &ap2 })
                f->reset();
            lowSat.reset(); midSat.reset(); highSat.reset(); lardSat.reset(); clip.reset();
            subLp.reset(); subHp.reset();
            squashComp.reset(); lardComp.reset();
            punchFast.reset(); punchSlow.reset();
        }
    };
    std::array<Core, 2> cores;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    bool lastHigh = false;
    dsp::AutoGain ag;
    float lastGain = 1.0f;
};

} // namespace afax
