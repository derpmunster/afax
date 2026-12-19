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
        }
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const float relC = dsp::msToCoeff (80.0f, sr), attC = dsp::msToCoeff (5.0f, sr);

        for (int k = 0; k < numBands; ++k)
        {
            auto& bd = bands[(size_t) k];
            bd.active = isActive (k);
            bd.dynamic = std::abs (bp (k, dynRange)) > 0.05f && bd.active && ! isCut (k);
            if (bd.active)
                configure (bd, k, 0.0f);
            if (bd.dynamic)
                bd.detector.setup (dsp::Svf::Type::bandPass, sr, bp (k, freq), std::max (0.5f, bp (k, q)));
        }

        const bool feed = analyserWanted.load (std::memory_order_relaxed) && ! analyser.empty();
        int wp = analyserPos.load (std::memory_order_relaxed);

        for (int i = 0; i < n; ++i)
        {
            float l = b.getReadPointer (0)[i];
            float r = nch > 1 ? b.getReadPointer (1)[i] : l;

            for (int k = 0; k < numBands; ++k)
            {
                auto& bd = bands[(size_t) k];
                if (! bd.active)
                    continue;

                if (bd.dynamic)
                {
                    const float det = std::abs (bd.detector.process (0.5f * (l + r), 0));
                    bd.env = det + (det > bd.env ? attC : relC) * (bd.env - det);
                    if ((i & 15) == 0)
                    {
                        const float amt = juce::jlimit (0.0f, 1.0f, (dsp::gainToDb (bd.env) - bp (k, dynThr)) / 12.0f);
                        configure (bd, k, amt * bp (k, dynRange));
                    }
                }

                auto run = [&] (float x, int ch) { return bd.isCut ? bd.cut.process (x, ch) : bd.svf.process (x, ch); };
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
            const_cast<Iikuu*> (this)->configure (tmp, k, 0.0f, curveRate);
            mag *= tmp.isCut ? tmp.cut.magnitude (curveRate, f) : tmp.svf.magnitude (curveRate, f);
        }
        return dsp::gainToDb (mag);
    }

private:
    struct Band
    {
        dsp::Svf svf, detector;
        dsp::CutFilter cut;
        bool active = false, dynamic = false, isCut = false;
        int route = stereo;
        float env = 0.0f;
    };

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

    void configure (Band& bd, int k, float extraGainDb, double rate = 0.0) const noexcept
    {
        const double fs = rate > 0.0 ? rate : sr;
        const int t = bpi (k, type);
        const float f = bp (k, freq), g = bp (k, gain) + extraGainDb, qq = bp (k, q);
        bd.route = bpi (k, routing);
        bd.isCut = t == lowCut || t == highCut;
        switch (t)
        {
            case bell:      bd.svf.setup (dsp::Svf::Type::bell, fs, f, qq, g); break;
            case lowShelf:  bd.svf.setup (dsp::Svf::Type::lowShelf, fs, f, qq, g); break;
            case highShelf: bd.svf.setup (dsp::Svf::Type::highShelf, fs, f, qq, g); break;
            case notch:     bd.svf.setup (dsp::Svf::Type::notch, fs, f, qq); break;
            case bandPass:  bd.svf.setup (dsp::Svf::Type::bandPass, fs, f, qq); break;
            case lowCut:    bd.cut.setup (true, fs, f, (bpi (k, slope) + 1) * 2); break;
            case highCut:   bd.cut.setup (false, fs, f, (bpi (k, slope) + 1) * 2); break;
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
};

} // namespace afax
