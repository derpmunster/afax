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

    45 to 33 (D135): the record was sampled at 45 rpm and tuned back down. The converter then holds
    only 33 1/3 / 45 of its samples for every second of music, and gets the pitch right by playing
    some of them twice. Works with every model.

    v0.7.0: Beat Glitch cuts the sound up in time with the song before it is crushed, and
    Wobble can follow the tempo. */
class Bittikrassari final : public EffectBase
{
public:
    Bittikrassari() : EffectBase (EffectId::bittikrassari) {}

    enum P { bits, rate, noiseAmt, wobble, wobbleRate, quantizer, antiAlias, smooth, jitter, model, glitch,
             level, // v0.6.0
             beat, beatWhen, beatSlice, gatePattern, wobbleSync, wobbleNote, // v0.7.0
             trick, // after v1.3.0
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
        // After v1.3.0 (appended).
        setVersionHint (8);
        addBool (g, "trick", "45 to 33", false, true);
        showBehind ("trick", "model");
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        beatGlitch.prepare (sr);
    }

    void release() override { beatGlitch.release(); }

    void reset() override
    {
        phase = storePhase = 1.0f;
        sampling = storing = false;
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

        converters.setCount (turnsAt (sr));
        const Clock clock = clockFor (c);
        const int mdl = pi (model);
        const int quant = mdl == broken ? 1 : pi (quantizer);
        const bool aa = mdl == sampler || (mdl == free && pb (antiAlias));
        const bool sm = mdl == sampler || (mdl == free && pb (smooth));
        // Whatever stood still until now starts empty (D102).
        const bool aaStarts = aaOn.starts (aa), smStarts = smOn.starts (sm), consoleStarts = consoleOn.starts (mdl == console);
        const bool twoClocks = clock.speedUp > 1.0f;
        if (trickOn.starts (twoClocks))
        {
            storePhase = phase;
            for (auto& v : converters)
                v.stored = v.held; // what is in there may be long gone
        }
        for (auto& v : converters)
        {
            if (aaStarts)
                v.preLp.reset();
            if (smStarts)
                v.postLp.reset();
            if (consoleStarts)
            {
                v.dcCut.reset();
                v.rcTop.reset();
            }
            if (aa)
                v.preLp.setup (false, clock.perSecond, clock.rate / clock.speedUp * (mdl == sampler ? 0.5f : 0.45f), mdl == sampler ? 2 : 4); // the sampler's filter is gentle
            if (sm)
                v.postLp.setup (false, clock.perSecond, clock.rate * 0.45f, mdl == sampler ? 2 : 4);
            if (mdl == console)
            {
                v.dcCut.setCutoff (clock.perSecond, 90.0f);
                v.rcTop.setCutoff (clock.perSecond, 14000.0f);
            }
        }

        beatGlitch.process (b, n, nch, { pi (beat), pi (beatWhen), pi (gatePattern), noteDivisionBeats (pi (beatSlice)), c.bpm, c.beats });

        for (int i = 0; i < n; ++i)
        {
            auto& converter = converters.now();
            tick (clock, i, nch);
            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                float v = aa ? converter.preLp.process (x[i], ch) : x[i];
                if (mdl == sampler)
                    v = std::tanh (1.3f * v) / std::tanh (1.3f); // the input stage runs out of headroom
                if (storing)
                {
                    float q = quantize (v, clock.levels, quant, dither[(size_t) ch]);
                    if (mdl == console) // uneven DAC steps: the louder steps are slightly bigger
                        q = (q < 0.0f ? -1.0f : 1.0f) * std::pow (std::abs (q), 0.92f);
                    (twoClocks ? converter.stored : converter.held)[(size_t) ch] = q;
                }
                if (twoClocks && sampling)
                    converter.held[(size_t) ch] = converter.stored[(size_t) ch]; // the one before again, when there is no new one yet
                float y = converter.held[(size_t) ch];
                if (sm)
                    y = converter.postLp.process (y, ch);
                if (mdl == console)
                    y = converter.rcTop.lowPass (converter.dcCut.highPass (y, ch), ch);
                if (clock.failures > 0.0f)
                    y *= gate;
                x[i] = y;
            }
        }
        outLevel.apply (b, n, nch, p (level));
    }

    /** The converters go on ticking, wobbling and failing. */
    void rest (const ProcessContext& c) noexcept override
    {
        const Clock clock = clockFor (c);
        for (int i = 0; i < c.main.getNumSamples(); ++i)
            tick (clock, i, std::min (2, c.main.getNumChannels()));
        beatGlitch.rest (c.main.getNumSamples());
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
            return pb (trick) ? "Sampled at 45, played at 33: stores " + format (std::min (p (rate), (float) sr) / fasterBy, Unit::Hz) : juce::String();
        return dsp::BeatGlitch::modeNames()[mode] + ", " + noteDivisionNames()[pi (beatSlice)] + ", " + dsp::BeatGlitch::whenNames()[pi (beatWhen)].toLowerCase();
    }

private:
    static constexpr float fasterBy = 45.0f * 3.0f / 100.0f; // 45 against 33 1/3 rpm

    /** What the converters tick by during one block. */
    struct Clock
    {
        double perSecond = 44100.0; // decisions a second: what to hold, and when to fail
        float rate = 44100.0f, wobble = 0.0f, wobbleHz = 1.0f, jitter = 0.0f, failures = 0.0f; // glitches a second
        float speedUp = 1.0f; // how much faster than it plays the sound was sampled
        float levels = 1.0f, noise = 0.0f;
        bool inTime = false; // then Wobble follows the song: where it is, and how far it gets in a sample
        double wobblePos = 0.0, wobbleStep = 0.0;
    };

    Clock clockFor (const ProcessContext& c) const noexcept
    {
        Clock k;
        k.perSecond = sr / converters.getCount();
        k.rate = std::min (p (rate), (float) sr);
        k.wobble = p (wobble) / 100.0f;
        k.wobbleHz = p (wobbleRate);
        k.jitter = p (jitter) / 100.0f;
        k.failures = pi (model) == broken ? 3.0f * p (glitch) / 100.0f : 0.0f;
        k.speedUp = pb (trick) ? fasterBy : 1.0f;
        k.levels = std::pow (2.0f, p (bits) - 1.0f);
        k.noise = p (noiseAmt) / 100.0f;
        k.inTime = pb (wobbleSync);
        k.wobblePos = c.beats / noteDivisionBeats (pi (wobbleNote));
        k.wobbleStep = c.bpm / (60.0 * sr * noteDivisionBeats (pi (wobbleNote)));
        return k;
    }

    /** Sample `i` of a block: does the converter store a new value now, does it play one, and does the connection hold? */
    void tick (const Clock& k, int i, int nch) noexcept
    {
        if (converters.isFirst())
            decide (k, i, nch);
        converters.next();
        if (k.failures > 0.0f)
        {
            const float step = 1.0f / (0.002f * (float) sr);
            gate += juce::jlimit (-step, step, (glitchLeft > 0 && glitchMute ? 0.0f : 1.0f) - gate);
        }
    }

    /** The same for all converters that take turns, or half of the noise would lie above what people hear. */
    void decide (const Clock& k, int i, int nch) noexcept
    {
        float r = k.rate;
        if (k.wobble > 0.0f)
            r *= std::pow (2.0f, k.wobble * 2.0f * (k.inTime ? dsp::driftAt (k.wobblePos + i * k.wobbleStep) : lfo.process (k.perSecond, k.wobbleHz, dsp::Lfo::Shape::random)));
        if (k.jitter > 0.0f)
            r *= 1.0f + k.jitter * 0.5f * rng.next();
        phase += r / (float) k.perSecond;
        sampling = phase >= 1.0f;
        if (sampling)
            phase -= std::floor (phase);
        storing = sampling;
        if (k.speedUp > 1.0f) // one clock for both, as in the machine, so Wobble and Jitter move them together
        {
            storePhase += r / k.speedUp / (float) k.perSecond;
            storing = storePhase >= 1.0f;
            if (storing)
                storePhase -= std::floor (storePhase);
        }

        if (k.failures > 0.0f)
        {
            if (glitchLeft > 0)
                --glitchLeft;
            else if (0.5f + 0.5f * rng.next() < k.failures / (float) k.perSecond) // a new freeze or dropout
            {
                glitchMute = rng.next() < 0.0f; // half are dropouts, half are freezes
                glitchLeft = (int) ((0.015f + 0.035f * (0.5f + 0.5f * rng.next())) * (float) k.perSecond);
            }
            if (glitchLeft > 0 && ! glitchMute)
                sampling = storing = false; // frozen: keep repeating the last value
        }

        if (storing)
            for (int ch = 0; ch < nch; ++ch)
                dither[(size_t) ch] = k.noise * (rng.next() + rng.next()) * 0.5f / k.levels * 2.0f;
    }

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
    float phase = 1.0f, storePhase = 1.0f;
    bool sampling = false, storing = false; // the same, unless 45 to 33 is on
    std::array<float, 2> dither {};
    // At higher sample rates several converters take the samples in turns. They hold on to them at the same moments.
    struct Converter
    {
        std::array<float, 2> held {}, stored {};
        dsp::CutFilter preLp, postLp;
        dsp::OnePole dcCut, rcTop;
    };
    dsp::InTurns<Converter> converters;
    dsp::Switch aaOn, smOn, consoleOn, trickOn;
    int glitchLeft = 0;
    bool glitchMute = false;
    float gate = 1.0f;
    dsp::Lfo lfo;
    dsp::Noise rng;
};

} // namespace afax
