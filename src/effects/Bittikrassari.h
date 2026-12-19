#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"

namespace afax
{

/** Bittikrässäri — bit-depth and sample-rate reduction with modulation, dither and
    optional anti-aliasing (clean) or none (gritty). */
class Bittikrassari final : public EffectBase
{
public:
    Bittikrassari() : EffectBase (EffectId::bittikrassari) {}

    enum P { bits, rate, noiseAmt, wobble, wobbleRate, quantizer, antiAlias, smooth, jitter, numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "bits", "Bits", 1.0f, 16.0f, 8.0f, Unit::bits, true, 6.0f);
        addFloat (g, "rate", "Rate", 200.0f, 48000.0f, 11025.0f, Unit::Hz, true, 6000.0f);
        addFloat (g, "noise", "Noise", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "wobble", "Wobble", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "wobblerate", "Wobble Rate", 0.05f, 20.0f, 2.0f, Unit::Hz, false, 1.0f);
        addChoice (g, "quantizer", "Quantizer", { "Linear", "Mu-law", "Console" }, 0, false);
        addBool (g, "antialias", "Anti-Alias", false, false);
        addBool (g, "smooth", "Smooth Output", false, false);
        addFloat (g, "jitter", "Jitter", 0.0f, 100.0f, 0.0f, Unit::percent, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override { sr = spec.sampleRate; }

    void reset() override
    {
        phase = 1.0f;
        held = {};
        preLp.reset();
        postLp.reset();
        lfo.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());

        const float baseRate = std::min (p (rate), (float) sr);
        const float levels = std::pow (2.0f, p (bits) - 1.0f);
        const float noise = p (noiseAmt) / 100.0f;
        const float wob = p (wobble) / 100.0f;
        const float jit = p (jitter) / 100.0f;
        const int quant = pi (quantizer);
        const bool aa = pb (antiAlias);
        const bool sm = pb (smooth);
        if (aa)
            preLp.setup (false, sr, baseRate * 0.45f, 4);
        if (sm)
            postLp.setup (false, sr, baseRate * 0.45f, 4);

        for (int i = 0; i < n; ++i)
        {
            float r = baseRate;
            if (wob > 0.0f)
                r *= std::pow (2.0f, wob * 2.0f * lfo.process (sr, p (wobbleRate), dsp::Lfo::Shape::random));
            if (jit > 0.0f)
                r *= 1.0f + jit * 0.5f * rng.next();
            phase += r / (float) sr;
            const bool sample = phase >= 1.0f;
            if (sample)
                phase -= std::floor (phase);

            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                float v = aa ? preLp.process (x[i], ch) : x[i];
                if (sample)
                    held[(size_t) ch] = quantize (v, levels, quant, noise);
                float y = held[(size_t) ch];
                if (sm)
                    y = postLp.process (y, ch);
                x[i] = y;
            }
        }
    }

private:
    float quantize (float x, float levels, int mode, float noise) noexcept
    {
        const float dith = noise * (rng.next() + rng.next()) * 0.5f / levels * 2.0f;
        if (mode == 1) // mu-law: finer steps near zero, like telephone codecs
        {
            constexpr float mu = 255.0f;
            const float s = x < 0.0f ? -1.0f : 1.0f;
            float yv = s * std::log1p (mu * std::min (1.0f, std::abs (x))) / std::log1p (mu);
            yv = std::round ((yv + dith) * levels) / levels;
            return (yv < 0.0f ? -1.0f : 1.0f) * (std::pow (1.0f + mu, std::abs (yv)) - 1.0f) / mu;
        }
        if (mode == 2) // console: soft input stage, then quantise
            x = std::tanh (1.4f * x) / std::tanh (1.4f);
        return juce::jlimit (-1.0f, 1.0f, std::round ((x + dith) * levels) / levels);
    }

    double sr = 44100.0;
    float phase = 1.0f;
    std::array<float, 2> held {};
    dsp::CutFilter preLp, postLp;
    dsp::Lfo lfo;
    dsp::Noise rng;
};

} // namespace afax
