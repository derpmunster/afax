#pragma once

#include "EffectBase.h"
#include "dsp/Broken.h"
#include "dsp/DspCore.h"

namespace afax
{

/** Murskaaja — bit-depth and sample-rate reduction with modulation, dither and
    optional anti-aliasing (clean) or none (gritty).

    Model colours the converter around the crusher:
    - Free: only the controls below, as before.
    - Sampler: a late-80s drum sampler. The input stage saturates when hit hard, the
      anti-alias filter is gentle so some aliasing gets through, and the output filter
      rounds off the steps. Pairs with about 12 bits at 26-40 kHz.
    - Console: an 8-bit game console. No filtering at all, slightly uneven DAC steps, and
      the output capacitor's low cut and RC top roll-off.
    - Broken Digital: a failing codec. Mu-law steps plus random freezes and dropouts;
      Glitch sets how often.

    v0.7.0: Beat Glitch cuts the sound up in time with the song before it is crushed, and
    Wobble can follow the tempo. */
class Bittikrassari final : public EffectBase
{
public:
    Bittikrassari() : EffectBase (EffectId::bittikrassari) {}

    enum P { bits, rate, noiseAmt, wobble, wobbleRate, quantizer, antiAlias, smooth, jitter, model, glitch,
             level, // v0.6.0
             beat, beatWhen, beatSlice, gatePattern, wobbleSync, wobbleNote, // v0.7.0
             numParams };
    enum Model { free, sampler, console, broken };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "bits", "Bits", 1.0f, 16.0f, 8.0f, Unit::bits, true, 6.0f);
        addFloat (g, "rate", "Rate", 200.0f, 48000.0f, 11025.0f, Unit::Hz, true, 6000.0f);
        addFloat (g, "noise", "Noise", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "wobble", "Wobble", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "wobblerate", "Wobble Rate", 0.05f, 20.0f, 2.0f, Unit::Hz, false, 1.0f);
        addChoice (g, "quantizer", "Quantizer", { "Linear", "Mu-law", "Soft Input" }, 0, false);
        addBool (g, "antialias", "Anti-Alias", false, false);
        addBool (g, "smooth", "Smooth Output", false, false);
        addFloat (g, "jitter", "Jitter", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addChoice (g, "model", "Model", { "Free", "Sampler", "Console", "Broken Digital" }, 0, true);
        addFloat (g, "glitch", "Glitch", 0.0f, 100.0f, 30.0f, Unit::percent, false);
        // v0.6.0 (appended).
        setVersionHint (2);
        addFloat (g, "level", "Level", -24.0f, 12.0f, 0.0f, Unit::dB, true);
        // v0.7.0 (appended).
        setVersionHint (3);
        addChoice (g, "beat", "Beat Glitch", dsp::BeatGlitch::modeNames(), 0, true);
        addChoice (g, "beatwhen", "When", dsp::BeatGlitch::whenNames(), 2, true);
        addChoice (g, "beatslice", "Slice", noteDivisionNames(), 3, false); // 1/16
        addChoice (g, "gatepattern", "Gate Pattern", dsp::BeatGlitch::patternNames(), 0, false);
        addBool (g, "wobblesync", "Wobble Sync", false, false);
        addChoice (g, "wobblenote", "Wobble Note", noteDivisionNames(), 6, false); // 1/8
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        beatGlitch.prepare (sr);
    }

    void release() override { beatGlitch.release(); }

    void reset() override
    {
        phase = 1.0f;
        sampling = false;
        converters.reset();
        lfo.reset();
        glitchLeft = 0;
        glitchMute = false;
        gate = 1.0f;
        outLevel.reset();
        beatGlitch.reset();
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
        const int mdl = pi (model);
        const int quant = mdl == broken ? 1 : pi (quantizer);
        const bool aa = mdl == sampler || (mdl == free && pb (antiAlias));
        const bool sm = mdl == sampler || (mdl == free && pb (smooth));
        converters.setCount (turnsAt (sr));
        const double stepRate = sr / converters.getCount(); // decisions a second: what to hold, and when to fail
        for (auto& v : converters)
        {
            if (aa)
                v.preLp.setup (false, stepRate, baseRate * (mdl == sampler ? 0.5f : 0.45f), mdl == sampler ? 2 : 4); // the sampler's filter is gentle
            if (sm)
                v.postLp.setup (false, stepRate, baseRate * 0.45f, mdl == sampler ? 2 : 4);
            if (mdl == console)
            {
                v.dcCut.setCutoff (stepRate, 90.0f);
                v.rcTop.setCutoff (stepRate, 14000.0f);
            }
        }
        const float glitchPerSecond = mdl == broken ? 3.0f * p (glitch) / 100.0f : 0.0f;
        const float gateStep = 1.0f / (0.002f * (float) sr);

        beatGlitch.process (b, n, nch, { pi (beat), pi (beatWhen), pi (gatePattern), noteDivisionBeats (pi (beatSlice)), c.bpm, c.beats });
        const bool inTime = pb (wobbleSync);
        const double wobblePos = c.beats / noteDivisionBeats (pi (wobbleNote)), wobbleStep = c.bpm / (60.0 * sr * noteDivisionBeats (pi (wobbleNote)));

        for (int i = 0; i < n; ++i)
        {
            auto& converter = converters.now();
            const bool deciding = converters.isFirst();
            converters.next();
            if (deciding)
            {
                float r = baseRate;
                if (wob > 0.0f)
                    r *= std::pow (2.0f, wob * 2.0f * (inTime ? dsp::driftAt (wobblePos + i * wobbleStep) : lfo.process (stepRate, p (wobbleRate), dsp::Lfo::Shape::random)));
                if (jit > 0.0f)
                    r *= 1.0f + jit * 0.5f * rng.next();
                phase += r / (float) stepRate;
                sampling = phase >= 1.0f;
                if (sampling)
                    phase -= std::floor (phase);
            }

            if (glitchPerSecond > 0.0f)
            {
                if (deciding)
                {
                    if (glitchLeft > 0)
                        --glitchLeft;
                    else if (0.5f + 0.5f * rng.next() < glitchPerSecond / (float) stepRate) // a new freeze or dropout
                    {
                        glitchMute = rng.next() < 0.0f; // half are dropouts, half are freezes
                        glitchLeft = (int) ((0.015f + 0.035f * (0.5f + 0.5f * rng.next())) * (float) stepRate);
                    }
                    if (glitchLeft > 0 && ! glitchMute)
                        sampling = false; // frozen: keep repeating the last value
                }
                const float target = (glitchLeft > 0 && glitchMute) ? 0.0f : 1.0f;
                gate += juce::jlimit (-gateStep, gateStep, target - gate);
            }

            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                float v = aa ? converter.preLp.process (x[i], ch) : x[i];
                if (mdl == sampler)
                    v = std::tanh (1.3f * v) / std::tanh (1.3f); // the input stage runs out of headroom
                if (sampling)
                {
                    if (deciding) // the same for those that follow, or half of the noise would lie above what people hear
                        dither[(size_t) ch] = noise * (rng.next() + rng.next()) * 0.5f / levels * 2.0f;
                    float q = quantize (v, levels, quant, dither[(size_t) ch]);
                    if (mdl == console) // uneven DAC steps: the louder steps are slightly bigger
                        q = (q < 0.0f ? -1.0f : 1.0f) * std::pow (std::abs (q), 0.92f);
                    converter.held[(size_t) ch] = q;
                }
                float y = converter.held[(size_t) ch];
                if (sm)
                    y = converter.postLp.process (y, ch);
                if (mdl == console)
                    y = converter.rcTop.lowPass (converter.dcCut.highPass (y, ch), ch);
                if (glitchPerSecond > 0.0f)
                    y *= gate;
                x[i] = y;
            }
        }
        outLevel.apply (b, n, nch, p (level));
    }

    bool changedSinceV1() const noexcept override { return true; } // D83

    /** How hard the sound is crushed, by Bits or by Rate: swings the ball in the readout. */
    float getGaugePosition() const override
    {
        const float byBits = (16.0f - p (bits)) / 15.0f;
        const float byRate = std::log2 (48000.0f / std::max (200.0f, p (rate))) / std::log2 (240.0f);
        return juce::jlimit (0.0f, 1.0f, std::max (byBits, byRate));
    }

    juce::String getStatusText() const override
    {
        const int mode = pi (beat);
        if (mode == dsp::BeatGlitch::off)
            return {};
        return dsp::BeatGlitch::modeNames()[mode] + ", " + noteDivisionNames()[pi (beatSlice)] + ", " + dsp::BeatGlitch::whenNames()[pi (beatWhen)].toLowerCase();
    }

private:
    dsp::OutLevel outLevel;
    dsp::BeatGlitch beatGlitch;
    static float quantize (float x, float levels, int mode, float dith) noexcept
    {
        if (mode == 1) // mu-law: finer steps near zero, like telephone codecs
        {
            constexpr float mu = 255.0f;
            const float s = x < 0.0f ? -1.0f : 1.0f;
            float yv = s * std::log1p (mu * std::min (1.0f, std::abs (x))) / std::log1p (mu);
            yv = juce::jlimit (-1.0f, 1.0f, std::round ((yv + dith) * levels) / levels); // more than 1 would be raised to the 256th power
            return (yv < 0.0f ? -1.0f : 1.0f) * (std::pow (1.0f + mu, std::abs (yv)) - 1.0f) / mu;
        }
        if (mode == 2) // console: soft input stage, then quantise
            x = std::tanh (1.4f * x) / std::tanh (1.4f);
        return juce::jlimit (-1.0f, 1.0f, std::round ((x + dith) * levels) / levels);
    }

    double sr = 44100.0;
    float phase = 1.0f;
    bool sampling = false;
    std::array<float, 2> dither {};
    // At higher sample rates several converters take the samples in turns. They hold on to them at the same moments.
    struct Converter
    {
        std::array<float, 2> held {};
        dsp::CutFilter preLp, postLp;
        dsp::OnePole dcCut, rcTop;
    };
    dsp::InTurns<Converter> converters;
    int glitchLeft = 0;
    bool glitchMute = false;
    float gate = 1.0f;
    dsp::Lfo lfo;
    dsp::Noise rng;
};

} // namespace afax
