#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"

namespace afax
{

/** Dissari — distortion with anti-aliased (ADAA + oversampled) shapers. */
class Dissari final : public EffectBase
{
public:
    Dissari() : EffectBase (EffectId::dissari) {}

    enum P { drive, character, tone, autoGain, bias, dynamics, preHp, postLp, quality, numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "drive", "Drive", 0.0f, 48.0f, 12.0f, Unit::dB, true);
        addChoice (g, "character", "Character", { "Warm Tube", "Tape", "Crunch", "Fuzz", "Rectify", "Fold" }, 0, true);
        addFloat (g, "tone", "Tone", -100.0f, 100.0f, 0.0f, Unit::percent, true);
        addBool (g, "autogain", "Auto Gain", true, true);
        addFloat (g, "bias", "Bias", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addFloat (g, "dynamics", "Dynamic Drive", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addFloat (g, "prehp", "Pre High-Pass", 20.0f, 1000.0f, 20.0f, Unit::Hz, false, 120.0f);
        addFloat (g, "postlp", "Post Low-Pass", 1000.0f, 20000.0f, 20000.0f, Unit::Hz, false, 6000.0f);
        addChoice (g, "quality", "Quality", { "Good (2x)", "Best (4x)" }, 0, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        using OS = juce::dsp::Oversampling<float>;
        os2 = std::make_unique<OS> (spec.numChannels, 1, OS::filterHalfBandPolyphaseIIR, true, true);
        os4 = std::make_unique<OS> (spec.numChannels, 2, OS::filterHalfBandPolyphaseIIR, true, true);
        os2->initProcessing (spec.maximumBlockSize);
        os4->initProcessing (spec.maximumBlockSize);
        autoGainState.prepare (sr, (int) spec.maximumBlockSize);
    }

    void release() override
    {
        os2.reset();
        os4.reset();
    }

    void reset() override
    {
        if (os2) os2->reset();
        if (os4) os4->reset();
        tanhS.reset(); atanS.reset(); cubicS.reset(); hardS.reset(); foldS.reset();
        pre.reset(); post.reset(); lowShelf.reset(); highShelf.reset(); dc.reset(); envF.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const float inRms = dsp::blockRms (b, n);

        const float hp = p (preHp);
        if (hp > 21.0f)
        {
            pre.setup (true, sr, hp, 2);
            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                for (int i = 0; i < n; ++i)
                    x[i] = pre.process (x[i], ch);
            }
        }

        const bool best = pi (quality) == 1;
        auto& os = best ? *os4 : *os2;
        latency.store (juce::roundToInt (os.getLatencyInSamples()));

        juce::dsp::AudioBlock<float> block (b.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
        auto up = os.processSamplesUp (block);

        const float driveGain = dsp::dbToGain (p (drive));
        const int ch_ = pi (character);
        const float biasAmt = p (bias) / 100.0f;
        const float dyn = p (dynamics) / 100.0f;
        envF.setup (sr * (double) os.getOversamplingFactor(), 5.0f, 80.0f);

        for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
        {
            auto* x = up.getChannelPointer (ch);
            const int c2 = (int) ch;
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                float d = driveGain;
                if (dyn > 0.0f)
                    d *= 1.0f + dyn * 3.0f * (envF.process (std::abs (x[i]), c2) - 0.1f);
                const float v = x[i] * std::max (0.1f, d);
                float y = 0.0f;
                switch (ch_)
                {
                    case 0: { const float bb = biasAmt * 0.5f; y = tanhS.process (v + bb, c2) - std::tanh (bb); break; }
                    case 1: y = atanS.process (v, c2); break;
                    case 2: y = cubicS.process (v * 0.7f, c2) / 1.0f; break;
                    case 3: { const float bb = 0.2f + biasAmt * 0.5f; y = hardS.process (v * 2.0f + bb, c2) - bb; break; }
                    case 4: { y = tanhS.process (v, c2); y = y + (0.5f + 0.5f * biasAmt) * (std::abs (y) - y); break; }
                    case 5: y = foldS.process (v * 1.5707963f + biasAmt, c2); break;
                    default: break;
                }
                x[i] = y;
            }
        }
        os.processSamplesDown (block);

        // Post: DC blocker, tone tilt around 800 Hz, optional low-pass.
        const float t = p (tone) / 100.0f;
        lowShelf.setup (dsp::Svf::Type::lowShelf, sr, 800.0f, 0.5f, -6.0f * t);
        highShelf.setup (dsp::Svf::Type::highShelf, sr, 800.0f, 0.5f, 6.0f * t);
        dc.setCutoff (sr, 12.0f);
        const float lp = p (postLp);
        const bool useLp = lp < 19900.0f;
        if (useLp)
            post.setup (false, sr, lp, 2);

        for (int ch = 0; ch < nch; ++ch)
        {
            auto* x = b.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                float v = dc.highPass (x[i], ch);
                if (std::abs (t) > 0.01f)
                    v = highShelf.process (lowShelf.process (v, ch), ch);
                if (useLp)
                    v = post.process (v, ch);
                x[i] = v;
            }
        }

        if (pb (autoGain))
        {
            const float g = autoGainState.update (inRms, dsp::blockRms (b, n));
            b.applyGain (0, n, g);
        }
    }

    int getLatencySamples() const override { return latency.load(); }

private:
    double sr = 44100.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os2, os4;
    dsp::Adaa<dsp::shapers::Tanh> tanhS;
    dsp::Adaa<dsp::shapers::Atan> atanS;
    dsp::Adaa<dsp::shapers::Cubic> cubicS;
    dsp::Adaa<dsp::shapers::HardClip> hardS;
    dsp::Adaa<dsp::shapers::SineFold> foldS;
    dsp::CutFilter pre, post;
    dsp::Svf lowShelf, highShelf;
    dsp::OnePole dc;
    dsp::EnvelopeFollower envF;
    dsp::AutoGain autoGainState;
    std::atomic<int> latency { 0 };
};

} // namespace afax
