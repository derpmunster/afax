#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"

namespace afax
{

/** Iikuu — 6-band parametric EQ with per-band stereo/mid/side routing and dynamic bands. */
class Iikuu final : public EffectBase
{
public:
    Iikuu() : EffectBase (EffectId::iikuu) {}

    static constexpr int numBands = 6;
    enum BandType { bell, lowShelf, highShelf, lowCut, highCut, notch, bandPass };
    enum Routing { stereo, mid, side, left, right };
    enum BandParam { on, type, freq, gain, q, slope, routing, dynThr, dynRange, perBand };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        // Simple view = a console-style strip: Low Cut, Low, Low Mid, High Mid, High, High Cut.
        struct Def { BandType t; float f; const char* simpleLabel; bool simpleIsFreq; };
        const Def defs[numBands] { { lowCut, 20.0f, "Low Cut", true },   { lowShelf, 100.0f, "Low", false },
                                   { bell, 400.0f, "Low Mid", false },    { bell, 2500.0f, "High Mid", false },
                                   { highShelf, 8000.0f, "High", false }, { highCut, 22000.0f, "High Cut", true } };
        const juce::StringArray types { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" };
        const juce::StringArray routes { "Stereo", "Mid", "Side", "Left", "Right" };

        for (int bnd = 0; bnd < numBands; ++bnd)
        {
            const juce::String n = "b" + juce::String (bnd + 1);
            const juce::String L = "B" + juce::String (bnd + 1) + " ";
            const auto& d = defs[bnd];
            setGroup ("Band " + juce::String (bnd + 1));
            addBool (g, n + "on", L + "On", true, false);
            addChoice (g, n + "type", L + "Type", types, (int) d.t, false);
            addFloat (g, n + "freq", d.simpleIsFreq ? juce::String (d.simpleLabel) : L + "Freq", 20.0f, 22000.0f, d.f, Unit::Hz, d.simpleIsFreq, 1000.0f);
            addFloat (g, n + "gain", d.simpleIsFreq ? L + "Gain" : juce::String (d.simpleLabel), -24.0f, 24.0f, 0.0f, Unit::dB, ! d.simpleIsFreq);
            addFloat (g, n + "q", L + "Q", 0.1f, 18.0f, 0.71f, Unit::none, false, 1.0f);
            addChoice (g, n + "slope", L + "Slope", { "12 dB", "24 dB", "36 dB", "48 dB" }, 1, false);
            addChoice (g, n + "route", L + "Stereo", routes, 0, false);
            addFloat (g, n + "dynthr", L + "Dyn Thresh", -60.0f, 0.0f, -24.0f, Unit::dB, false);
            addFloat (g, n + "dynrange", L + "Dyn Range", -24.0f, 24.0f, 0.0f, Unit::dB, false);
        }
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        const juce::SpinLock::ScopedLockType sl (analyserLock);
        if ((int) analyser.size() != analyserSize)
            analyser.assign ((size_t) analyserSize, 0.0f);
    }

    void release() override
    {
        const juce::SpinLock::ScopedLockType sl (analyserLock);
        analyser.clear();
        analyser.shrink_to_fit();
    }

    bool hasAnalyser() const override { return true; }
    void setAnalyserActive (bool wanted) override { analyserWanted.store (wanted); }

    int readAnalyser (float* dest, int num, double& rate) override
    {
        const juce::SpinLock::ScopedTryLockType sl (analyserLock);
        if (! sl.isLocked() || analyser.empty() || num > analyserSize)
            return 0;
        rate = sr;
        const int wp = analyserPos.load (std::memory_order_acquire);
        for (int i = 0; i < num; ++i)
            dest[i] = analyser[(size_t) ((wp - num + i) & (analyserSize - 1))];
        return num;
    }

    void reset() override
    {
        for (auto& bd : bands)
        {
            bd.svf.reset();
            bd.cut.reset();
            bd.detector.reset();
            bd.env = 0.0f;
            bd.settled = false;
            bd.amount = -1.0f;
        }
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const float relC = dsp::msToCoeff (80.0f, sr), attC = dsp::msToCoeff (5.0f, sr);

        const float fadeStep = 1.0f / (0.015f * (float) sr); // a band switched on or off fades over 15 ms
        for (int k = 0; k < numBands; ++k)
            startBlock (bands[(size_t) k], k);

        const bool feed = analyserWanted.load (std::memory_order_relaxed) && ! analyser.empty();
        int wp = analyserPos.load (std::memory_order_relaxed);

        for (int i = 0; i < n; ++i)
        {
            float l = b.getReadPointer (0)[i];
            float r = nch > 1 ? b.getReadPointer (1)[i] : l;

            if (--untilUpdate <= 0)
            {
                untilUpdate = updateEvery;
                for (int k = 0; k < numBands; ++k)
                    glide (bands[(size_t) k], k);
            }

            for (int k = 0; k < numBands; ++k)
            {
                auto& bd = bands[(size_t) k];
                if (! bd.active)
                    continue;
                bd.amount = juce::jlimit (0.0f, 1.0f, bd.amount + (bd.wanted ? fadeStep : -fadeStep));

                if (bd.dynamic)
                {
                    const float det = std::abs (bd.detector.process (0.5f * (l + r), 0));
                    bd.env = det + (det > bd.env ? attC : relC) * (bd.env - det);
                    if ((i & 15) == 0)
                    {
                        const float amt = juce::jlimit (0.0f, 1.0f, (dsp::gainToDb (bd.env) - bp (k, dynThr)) / 12.0f);
                        configure (bd, bd.now, amt * bp (k, dynRange));
                    }
                }

                auto run = [&] (float x, int ch)
                {
                    const float y = bd.isCut ? bd.cut.process (x, ch) : bd.svf.process (x, ch);
                    return bd.amount >= 1.0f ? y : x + bd.amount * (y - x); // fading in or out after a switch
                };
                switch (bd.route)
                {
                    case stereo: l = run (l, 0); r = run (r, 1); break;
                    case left:   l = run (l, 0); break;
                    case right:  r = run (r, 1); break;
                    case mid:
                    case side:
                    {
                        float m = 0.5f * (l + r), s = 0.5f * (l - r);
                        if (bd.route == mid) m = run (m, 0); else s = run (s, 0);
                        l = m + s;
                        r = m - s;
                        break;
                    }
                    default: break;
                }
            }

            b.getWritePointer (0)[i] = l;
            if (nch > 1)
                b.getWritePointer (1)[i] = r;
            if (feed)
            {
                analyser[(size_t) wp] = 0.5f * (l + r);
                wp = (wp + 1) & (analyserSize - 1);
            }
        }
        if (feed)
            analyserPos.store (wp, std::memory_order_release);
    }

    bool hasResponseCurve() const override { return true; }

    float getResponseDb (float f) const override
    {
        float mag = 1.0f;
        for (int k = 0; k < numBands; ++k)
        {
            if (! isActive (k))
                continue;
            Band tmp;
            configure (tmp, target (k), 0.0f, curveRate);
            mag *= tmp.isCut ? tmp.cut.magnitude (curveRate, f) : tmp.svf.magnitude (curveRate, f);
        }
        return dsp::gainToDb (mag);
    }

private:
    /** What a band is set to. The audio thread glides `now` towards the knobs. */
    struct Settings
    {
        int type = bell, slope = 1, route = stereo;
        float freq = 1000.0f, gain = 0.0f, q = 0.71f;
    };

    struct Band
    {
        dsp::Svf svf, detector;
        dsp::CutFilter cut;
        bool active = false, dynamic = false, isCut = false;
        int route = stereo;
        float env = 0.0f;
        Settings now;
        bool settled = false;  // `now` has arrived at the knobs
        bool wanted = false;   // the band should be heard
        float amount = -1.0f;  // 0..1 while a band fades in or out; below 0 after a reset
    };

    static constexpr int updateEvery = 8;  // samples between coefficient updates while a knob moves

    float bp (int band, int param) const noexcept { return p (band * perBand + param); }
    int bpi (int band, int param) const noexcept { return juce::roundToInt (bp (band, param)); }

    bool isCut (int k) const noexcept { const int t = bpi (k, type); return t == lowCut || t == highCut; }

    bool isActive (int k) const noexcept
    {
        if (bp (k, on) < 0.5f)
            return false;
        const int t = bpi (k, type);
        const float f = bp (k, freq);
        if (t == lowCut && f <= 20.5f) return false;      // fully left = off
        if (t == highCut && f >= 21900.0f) return false;  // fully right = off
        if ((t == bell || t == lowShelf || t == highShelf) && std::abs (bp (k, gain)) < 0.01f && std::abs (bp (k, dynRange)) < 0.05f)
            return false;                                  // flat band costs nothing
        return true;
    }

    Settings target (int k) const noexcept
    {
        return { bpi (k, type), bpi (k, slope), bpi (k, routing), bp (k, freq), bp (k, gain), bp (k, q) };
    }

    void startBlock (Band& bd, int k) noexcept
    {
        bd.wanted = isActive (k);
        const auto to = target (k);
        if (bd.amount <= 0.0f) // silent so far: start where the knobs are
        {
            bd.now = to;
            if (bd.amount < 0.0f)
                bd.amount = bd.wanted ? 1.0f : 0.0f; // first block after a reset: no fade
            else if (bd.wanted)
            {
                bd.svf.reset();
                bd.cut.reset();
            }
        }
        bd.now.type = to.type; // lists switch at once
        bd.now.slope = to.slope;
        bd.now.route = to.route;
        bd.active = bd.wanted || bd.amount > 0.0f;
        bd.dynamic = std::abs (bp (k, dynRange)) > 0.05f && bd.active && ! isCut (k);
        bd.settled = juce::exactlyEqual (bd.now.freq, to.freq) && juce::exactlyEqual (bd.now.gain, to.gain) && juce::exactlyEqual (bd.now.q, to.q);
        if (bd.active)
            apply (bd);
    }

    void apply (Band& bd) noexcept
    {
        if (! bd.dynamic) // dynamic bands set their own filter every 16 samples
            configure (bd, bd.now, 0.0f);
        else
        {
            bd.detector.setup (dsp::Svf::Type::bandPass, sr, bd.now.freq, std::max (0.5f, bd.now.q));
            bd.route = bd.now.route;
            bd.isCut = false;
        }
    }

    /** Every 8 samples: move the filter a little closer to the knobs, so automation and
        quick drags sweep smoothly instead of stepping once per block. */
    void glide (Band& bd, int k) noexcept
    {
        if (! bd.active || bd.settled)
            return;
        const auto to = target (k);
        const float c = 1.0f - std::exp (-(float) updateEvery / (0.008f * (float) sr)); // 8 ms
        bd.now.freq *= std::pow (to.freq / bd.now.freq, c);
        bd.now.gain += c * (to.gain - bd.now.gain);
        bd.now.q *= std::pow (to.q / bd.now.q, c);
        if (std::abs (to.freq / bd.now.freq - 1.0f) < 0.0005f && std::abs (to.gain - bd.now.gain) < 0.005f && std::abs (to.q / bd.now.q - 1.0f) < 0.002f)
        {
            bd.now.freq = to.freq;
            bd.now.gain = to.gain;
            bd.now.q = to.q;
            bd.settled = true;
        }
        apply (bd);
    }

    void configure (Band& bd, const Settings& s, float extraGainDb, double rate = 0.0) const noexcept
    {
        const double fs = rate > 0.0 ? rate : sr;
        const int t = s.type;
        const float f = s.freq, g = s.gain + extraGainDb, qq = s.q;
        bd.route = s.route;
        bd.isCut = t == lowCut || t == highCut;
        switch (t)
        {
            case bell:      bd.svf.setup (dsp::Svf::Type::bell, fs, f, qq, g); break;
            case lowShelf:  bd.svf.setup (dsp::Svf::Type::lowShelf, fs, f, qq, g); break;
            case highShelf: bd.svf.setup (dsp::Svf::Type::highShelf, fs, f, qq, g); break;
            case notch:     bd.svf.setup (dsp::Svf::Type::notch, fs, f, qq); break;
            case bandPass:  bd.svf.setup (dsp::Svf::Type::bandPass, fs, f, qq); break;
            case lowCut:    bd.cut.setup (true, fs, f, (s.slope + 1) * 2); break;
            case highCut:   bd.cut.setup (false, fs, f, (s.slope + 1) * 2); break;
            default: break;
        }
    }

    double sr = 44100.0;
    static constexpr double curveRate = 48000.0;

    // Spectrum feed: written by the audio thread only while the editor shows the curve.
    static constexpr int analyserSize = 8192;
    std::vector<float> analyser;
    std::atomic<int> analyserPos { 0 };
    std::atomic<bool> analyserWanted { false };
    juce::SpinLock analyserLock;
    std::array<Band, numBands> bands;
    int untilUpdate = 0;
};

} // namespace afax
