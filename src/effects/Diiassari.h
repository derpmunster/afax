#pragma once

#include "EffectBase.h"
#include "dsp/Dynamics.h"

namespace afax
{

/** Shhh! (internal key "diiassari") — de-esser with a level-independent (relative) detector, reduction of
    the highs only (split-band) or of everything (wideband), and automatic frequency tracking.

    Full Mix finds the S sounds of a singer in front of a band. Harsh Mids is a second, softer hand on
    the hard edge that some vowels have around 3 kHz. */
class Diiassari final : public EffectBase
{
public:
    Diiassari() : EffectBase (EffectId::diiassari) {}

    enum P { threshold, frequency, range, mode, listen, tracking, detection, attack, releaseTime,
             scSource,                              // v0.5.0
             harsh, harshFreq, part, lookahead,     // v0.8.0
             numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        const juce::String main ("S sounds"), mids ("Harsh mids"), finding ("Listens to"), timing ("Timing");
        setGroup (main);
        addFloat (g, "threshold", "Threshold", -40.0f, 0.0f, -14.0f, Unit::dB, true);
        addFloat (g, "freq", "Frequency", 2000.0f, 16000.0f, 6500.0f, Unit::Hz, true, 6000.0f);
        addFloat (g, "range", "Max Reduction", 0.0f, 24.0f, 10.0f, Unit::dB, true);
        addChoice (g, "mode", "Mode", { "Split-band", "Wideband" }, 0, true);
        addBool (g, "listen", "Listen", false, true);
        addBool (g, "tracking", "Auto-Track", true, false);
        setGroup (finding);
        addChoice (g, "detection", "Detection", { "Relative", "Absolute", "Full Mix" }, 0, false, 2);
        setGroup (timing);
        addFloat (g, "attack", "Attack", 0.1f, 10.0f, 0.5f, Unit::ms, false);
        addFloat (g, "release", "Release", 5.0f, 300.0f, 50.0f, Unit::ms, false, 50.0f);
        // v0.5.0 (appended): the detector listens to the sidechain (key) input when External,
        // for example a dry vocal keying the de-essing of its reverb or doubles.
        setGroup (finding);
        addChoice (g, "scsource", "Sidechain", { "Internal", "External" }, 0, false);
        // v0.8.0 (appended).
        setVersionHint (4);
        setGroup (mids);
        addFloat (g, "harsh", "Harsh Mids", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "harshfreq", "Mids Frequency", 1500.0f, 6000.0f, 3200.0f, Unit::Hz, false, 3000.0f);
        setGroup (finding);
        addChoice (g, "part", "Part", { "All", "Mid", "Side" }, 0, false);
        setGroup (timing);
        addFloat (g, "lookahead", "Lookahead", 0.0f, 5.0f, 0.0f, Unit::ms, false);
        orderUiGroups ({ main, mids, finding, timing });
        showBehind ("harsh", "range");
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        trackedFreq = 6500.0f;
        early.setMaxSamples ((int) std::ceil (0.006 * sr), 2);
        latency.store (juce::roundToInt (set (lookahead) * 0.001 * sr)); // right before the first block
    }

    void release() override { early.release(); }

    void reset() override
    {
        filters.reset();
        bandEnv.reset();
        fullEnv.reset();
        grEnv = 0.0f;
        probeEnv = {};
        singer.reset();
        body.reset();
        edge.reset();
        midsDet.reset();
        midsCut.reset();
        midsEnv = usualEdge = 0.0f;
        early.clear();
        untilLook = lookEvery;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());

        const float userFreq = p (frequency);
        const bool track = pb (tracking);
        // v1.0.0 looked for the S once a block, so a de-esser with Auto-Track worked harder or less hard with another
        // buffer size or sample rate. It was tuned with 256 samples at 48 kHz.
        const bool onceABlock = isFromV1();
        const int turns = turnsAt (sr);
        filters.setCount (turns);
        const float forget = turns > 1 ? std::pow (0.999f, 1.0f / (float) turns) : 0.999f;
        float f = tune (userFreq, track);
        if (track)
            for (auto& set : filters)
                for (size_t k = 0; k < set.probe.size(); ++k)
                    set.probe[k].setup (dsp::Svf::Type::bandPass, sr / turns, userFreq * probeRatios[k], 3.0f);

        const bool absolute = pi (detection) == 1, fullMix = pi (detection) == 2;
        bandEnv.setup (sr, 0.5f, fullMix ? 15.0f : 30.0f);
        fullEnv.setup (sr, 0.5f, 30.0f);
        const float att = dsp::msToCoeff (p (attack), sr);
        const float rel = dsp::msToCoeff (p (releaseTime), sr);
        const float thr = p (threshold);
        const float maxGr = p (range);
        const bool wide = pi (mode) == 1;
        const bool listenOn = pb (listen);
        const int only = nch > 1 ? pi (part) : 0; // 1: only the middle, 2: only the sides
        // External listens only to the key: with no key connected, nothing is de-essed.
        const bool external = pi (scSource) == 1;
        const int keyCh = external && c.sidechain != nullptr ? std::min (2, c.sidechain->getNumChannels()) : 0;
        const float* const* heard = external ? (keyCh > 0 ? c.sidechain->getArrayOfReadPointers() : nullptr) : b.getArrayOfReadPointers();
        const int heardCh = external ? keyCh : nch;
        const int ahead = juce::roundToInt (set (lookahead) * 0.001 * sr);
        latency.store (ahead);

        const float midsWanted = p (harsh) / 100.0f;
        const bool soften = midsWanted > 0.0f || midsEnv > 0.01f;
        const float midsAtt = dsp::msToCoeff (4.0f, sr), midsRel = dsp::msToCoeff (90.0f, sr), midsLearn = 1.0f - dsp::msToCoeff (2000.0f, sr);
        if (midsOn.starts (soften))
        {
            body.reset();
            edge.reset();
            midsDet.reset();
            midsCut.reset();
        }
        if (soften)
        {
            body.setup (sr, 700.0f, 10.0f);
            edge.setup (sr, 4.0f);
            for (auto* band : { &midsDet, &midsCut })
                band->setup (dsp::Svf::Type::bandPass, sr, p (harshFreq), 1.2f);
        }
        if (fullMix)
            singer.setup (sr, 1500.0f, 10.0f);
        float blockGr = 0.0f, blockMids = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            if (! onceABlock && --untilLook < 0)
            {
                untilLook = turns * lookEvery - 1;
                look (userFreq, track);
                f = tune (userFreq, track);
            }

            auto& filter = filters.now();
            filters.next();
            // The detector hears both sides together, or their difference when only the sides are worked on.
            const float left = heardCh > 0 ? heard[0][i] : 0.0f, right = heardCh > 1 ? heard[1][i] : left;
            const float mono = only == 2 ? 0.5f * (left - right) : (left + right) / 2.0f;

            const float band = filter.band.process (mono, 0);
            const float be = bandEnv.process (std::abs (band), 0);
            const float fe = fullEnv.process (std::abs (mono), 0);
            float level = dsp::gainToDb (be);
            if (fullMix)
            {
                // Against the singer's range, so that kick and bass don't hide an S. A singer stands in the
                // middle: what is as loud at the sides is more likely a hat.
                const float beside = only == 2 ? 0.0f : bandEnv.process (std::abs (filter.band.process (0.5f * (left - right), 1)), 1);
                level -= dsp::gainToDb (singer.process (mono)) + 12.0f + 0.5f * std::max (0.0f, 12.0f - level + dsp::gainToDb (beside));
            }
            else if (! absolute)
                level -= dsp::gainToDb (fe); // ≈0 dB when sibilance dominates, -20..-30 dB on vowels
            const float over = level - thr;
            const float target = (be > 1.0e-4f && over > 0.0f) ? std::min (maxGr, over * 0.75f) : 0.0f;
            grEnv = target + (target > grEnv ? att : rel) * (grEnv - target);
            const float g = dsp::dbToGain (-grEnv);
            blockGr = std::max (blockGr, grEnv);

            if (track && target > (fullMix ? 2.5f : 0.0f)) // in a mix, only a clear S shows where to go
                for (size_t k = 0; k < probeEnv.size(); ++k)
                {
                    const float v = std::abs (filter.probe[k].process (mono, 0));
                    probeEnv[k] = v + forget * (probeEnv[k] - v);
                }

            float midsGain = 1.0f;
            if (soften)
            {
                // How far the edge stands out over the body. A vowel's edge is 11 dB below it at most; a sound that
                // is brighter by nature is met halfway. An S has an edge too, but that is the S band's to judge.
                const float e = edge.process (midsDet.process (mono, 0)), edgeDb = dsp::gainToDb (e);
                const float bright = edgeDb - dsp::gainToDb (body.process (mono)) + 11.0f;
                const bool sounding = e > 1.0e-4f;
                if (sounding)
                    usualEdge += midsLearn * (juce::jlimit (0.0f, 12.0f, bright) - usualEdge);
                const float hard = bright - 0.5f * usualEdge - 2.0f * std::max (0.0f, dsp::gainToDb (be) - edgeDb - 2.0f);
                const float to = sounding ? midsWanted * juce::jlimit (0.0f, 10.0f, 1.5f * hard) : 0.0f;
                midsEnv = to + (to > midsEnv ? midsAtt : midsRel) * (midsEnv - to);
                midsGain = dsp::dbToGain (-midsEnv);
                blockMids = std::max (blockMids, midsEnv);
            }

            float x[2] { b.getReadPointer (0)[i], nch > 1 ? b.getReadPointer (1)[i] : 0.0f };
            for (int ch = 0; ch < nch; ++ch) // also without Lookahead, so that nothing old is in there when it starts (D102)
            {
                early.push (ch, x[ch]);
                x[ch] = early.readInt (ch, ahead);
            }
            early.advance();
            if (only > 0)
            {
                const float middle = 0.5f * (x[0] + x[1]);
                x[1] = 0.5f * (x[0] - x[1]);
                x[0] = middle;
            }
            filter.highs.setGain (g);
            float result[2] { x[0], x[1] };
            for (int ch = only == 2 ? 1 : 0; ch < (only == 1 ? 1 : nch); ++ch)
            {
                float in = x[ch];
                if (soften)
                    in -= (1.0f - midsGain) * midsCut.process (in, ch);
                const float cut = filter.highs.process (in, ch);
                result[ch] = wide ? in * g : cut;
            }
            if (listenOn) // hear only what is removed
                for (int ch = 0; ch < 2; ++ch)
                    result[ch] = x[ch] - result[ch];
            if (only > 0)
            {
                const float right2 = result[0] - result[1];
                result[0] += result[1];
                result[1] = right2;
            }
            for (int ch = 0; ch < nch; ++ch)
                b.getWritePointer (ch)[i] = result[ch];
        }

        if (onceABlock)
            look (userFreq, track);
        grNow.store (blockGr);
        midsNow.store (blockMids);
        freqNow.store (f);
    }

    bool canRest() const noexcept override { return grEnv + midsEnv < 1.0e-6f; }
    void rest (const ProcessContext& c) noexcept override
    {
        const int n = c.main.getNumSamples();
        filters.skip (n);
        untilLook = juce::negativeAwareModulo (untilLook - n, filters.getCount() * lookEvery);
    }

    bool changedSinceV1() const noexcept override { return true; } // D84
    int getLatencySamples() const override { return latency.load(); }
    bool usesSidechain() const override { return true; }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }
    juce::String getStatusText() const override
    {
        auto down = [] (float db) { return (db >= 0.05f ? "-" : "") + juce::String (db, 1) + " dB"; };
        return "GR " + down (grNow.load()) + " at " + juce::String (freqNow.load() / 1000.0f, 1) + " kHz"
             + (p (harsh) > 0.0f ? ", mids " + down (midsNow.load()) : juce::String());
    }

private:
    /** Sets the bands around the S and returns where it is. */
    float tune (float userFreq, bool track) noexcept
    {
        const float f = juce::jlimit (userFreq * 0.6f, userFreq * 1.6f, track ? trackedFreq : userFreq);
        const double rate = sr / filters.getCount();
        for (auto& set : filters)
        {
            set.highs.setup (rate, f);
            set.band.setup (dsp::Svf::Type::bandPass, rate, f * 1.2f, 1.0f);
        }
        return f;
    }

    /** Auto-Track: goes a little of the way to where the last S sounds were loudest. */
    void look (float userFreq, bool track) noexcept
    {
        if (! track)
        {
            trackedFreq = userFreq;
            return;
        }
        int best = 0;
        for (int k = 1; k < 5; ++k)
            if (probeEnv[(size_t) k] > probeEnv[(size_t) best])
                best = k;
        if (probeEnv[(size_t) best] > 1.0e-4f)
            trackedFreq += 0.05f * (userFreq * probeRatios[(size_t) best] - trackedFreq);
    }

    /** Average level (RMS) of a part of the spectrum, or of everything. */
    struct Loudness
    {
        void setup (double sampleRate, float freq, float ms) noexcept
        {
            filter.setup (dsp::Svf::Type::bandPass, sampleRate, freq, 0.5f);
            filtered = true;
            keep = dsp::msToCoeff (ms, sampleRate);
        }
        void setup (double sampleRate, float ms) noexcept { keep = dsp::msToCoeff (ms, sampleRate); }
        float process (float x) noexcept
        {
            if (filtered)
                x = filter.process (x, 0);
            first = x * x + keep * (first - x * x);
            second = first + keep * (second - first);
            return std::sqrt (second);
        }
        void reset() noexcept
        {
            filter.reset();
            first = second = 0.0f;
        }

        dsp::Svf filter;
        bool filtered = false;
        float keep = 0.0f, first = 0.0f, second = 0.0f;
    };

    double sr = 44100.0;
    /** At higher sample rates several of them take the samples in turns: near the top, a filter is wider there. */
    struct Filters
    {
        dsp::Svf band;                 // where it listens
        std::array<dsp::Svf, 5> probe; // Auto-Track
        dsp::HighShelfCut highs;
    };
    dsp::InTurns<Filters> filters;
    std::array<float, 5> probeEnv {};
    static constexpr std::array<float, 5> probeRatios { 0.7f, 0.85f, 1.0f, 1.2f, 1.45f };
    dsp::EnvelopeFollower bandEnv, fullEnv;
    float grEnv = 0.0f;
    float trackedFreq = 6500.0f;
    static constexpr int lookEvery = 256; // samples at 44.1 and 48 kHz
    int untilLook = lookEvery;

    Loudness singer;           // Full Mix: the range of a voice
    Loudness body, edge;       // Harsh Mids: a vowel's body, and its edge
    dsp::Svf midsDet, midsCut;
    dsp::Switch midsOn;
    float midsEnv = 0.0f, usualEdge = 0.0f;
    dsp::DelayLine early;
    std::atomic<int> latency { 0 };
    std::atomic<float> grNow { 0.0f }, midsNow { 0.0f }, freqNow { 6500.0f };
};

} // namespace afax
