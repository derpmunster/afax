#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"

namespace afax
{

/** Väpättäjä — retro flanger: jet, tape, 70s studio (BBD) and through-zero styles. */
class Flainsari final : public EffectBase
{
public:
    Flainsari() : EffectBase (EffectId::flainsari) {}

    enum P { rate, depth, feedback, manual, style, sync, note, stereo, shape, age, autoGain, numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "rate", "Rate", 0.02f, 10.0f, 0.25f, Unit::Hz, true, 0.5f);
        addFloat (g, "depth", "Depth", 0.0f, 100.0f, 70.0f, Unit::percent, true);
        addFloat (g, "feedback", "Feedback", -95.0f, 95.0f, 50.0f, Unit::percent, true);
        addFloat (g, "manual", "Manual", 0.2f, 10.0f, 2.5f, Unit::ms, true, 2.0f);
        addChoice (g, "style", "Style", { "Jet", "Tape", "Studio 70s", "Through-Zero" }, 0, true);
        addBool (g, "sync", "Sync", false, false);
        addChoice (g, "note", "Note", noteDivisionNames(), 14, false); // 1 bar
        addFloat (g, "stereo", "Stereo Phase", 0.0f, 180.0f, 90.0f, Unit::degrees, false);
        addChoice (g, "shape", "LFO Shape", { "Sine", "Triangle", "Random" }, 1, false);
        addFloat (g, "age", "Age", 0.0f, 100.0f, 20.0f, Unit::percent, false);
        // v0.6.0 (appended). Projects saved before 0.6.0 load with Auto Gain off (see legacyDefaults).
        setVersionHint (2);
        addBool (g, "autogain", "Auto Gain", true, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        level.prepare (sr, (int) spec.maximumBlockSize, 1.5f);
        line.setMaxSamples ((int) std::ceil (0.025 * sr), 2);
        dryLine.setMaxSamples ((int) std::ceil (0.012 * sr), 2);
    }

    void release() override { line.release(); dryLine.release(); }

    void reset() override
    {
        line.clear(); dryLine.clear();
        lfo[0].reset (0.0f); lfo[1].reset (0.0f);
        bbd.reset(); fb = {};
        level.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        level.before (b, n);

        const int st = pi (style);
        const float hz = pb (sync) ? (float) (c.bpm / 60.0 / noteDivisionBeats (pi (note))) : p (rate);
        const float dep = p (depth) / 100.0f;
        const float fbAmt = p (feedback) / 100.0f * (st == 1 ? 0.8f : 1.0f);
        const float centre = p (manual) * 0.001f * (float) sr;
        const float phaseOff = p (stereo) / 360.0f;
        const auto shp = pi (shape) == 0 ? dsp::Lfo::Shape::sine : (pi (shape) == 1 ? dsp::Lfo::Shape::triangle : dsp::Lfo::Shape::random);
        const float ageAmt = p (age) / 100.0f;
        const bool tz = st == 3;
        const float darkHz = st == 2 ? 9000.0f - 6000.0f * ageAmt : (st == 1 ? 12000.0f - 5000.0f * ageAmt : 18000.0f - 8000.0f * ageAmt);
        bbd.setCutoff (sr, darkHz);

        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                const float l = lfo[(size_t) ch].process (sr, hz, shp, ch == 1 ? phaseOff : 0.0f);
                // Through-zero: wet sweeps 0..2×centre while the dry path sits at centre,
                // so the two cross and the notches pass through zero delay.
                const float d = tz ? centre * (1.0f + dep * l) : centre * (1.0f + dep * 0.95f * (0.5f * l + 0.5f)) * 0.5f + 0.2f;
                float wet = line.read (ch, std::max (1.0f, d));
                wet = bbd.lowPass (wet, ch);
                if (st == 2 && ageAmt > 0.0f)
                    wet += 0.0003f * ageAmt * noise.next();

                float dry = x[i];
                if (tz)
                {
                    dryLine.push (ch, x[i]);
                    dry = dryLine.read (ch, std::max (1.0f, centre));
                }
                line.push (ch, x[i] + std::tanh (fbAmt * fb[(size_t) ch]));
                fb[(size_t) ch] = wet;
                x[i] = 0.5f * (dry + (st == 0 && fbAmt < 0.0f ? -wet : wet));
            }
            line.advance();
            if (tz)
                dryLine.advance();
        }
        level.after (b, n, nch, pb (autoGain));
        latency.store (tz ? juce::roundToInt (centre) : 0);
        liveSweep.store (lfo[0].getPhase(), std::memory_order_relaxed);
    }

    /** Where the sweep is right now, for the propeller in the readout. */
    float getGaugePosition() const override { return liveSweep.load (std::memory_order_relaxed); }

    int getLatencySamples() const override { return latency.load(); }
    double getTailSeconds() const override { return 0.2; }

private:
    double sr = 44100.0;
    dsp::LevelKeeper level;
    dsp::DelayLine line, dryLine;
    std::array<dsp::Lfo, 2> lfo;
    dsp::OnePole bbd;
    dsp::Noise noise;
    std::array<float, 2> fb {};
    std::atomic<int> latency { 0 };
    std::atomic<float> liveSweep { 0.0f };
};

/** Feisseri — phaser with 2–24 virtual-analog allpass stages, OTA-style feedback
    and an endless (barber-pole) mode. */
class Feisseri final : public EffectBase
{
public:
    Feisseri() : EffectBase (EffectId::feisseri) {}

    enum P { rate, depth, feedback, stages, centre, style, sync, note, stereo, autoGain, numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "rate", "Rate", 0.02f, 10.0f, 0.4f, Unit::Hz, true, 0.5f);
        addFloat (g, "depth", "Depth", 0.0f, 100.0f, 70.0f, Unit::percent, true);
        addFloat (g, "feedback", "Feedback", -95.0f, 95.0f, 40.0f, Unit::percent, true);
        addChoice (g, "stages", "Stages", { "2", "4", "6", "8", "12", "16", "24" }, 1, true);
        addFloat (g, "centre", "Centre", 100.0f, 5000.0f, 800.0f, Unit::Hz, true, 800.0f);
        addChoice (g, "style", "Style", { "Vintage", "Modern", "Endless" }, 0, true);
        addBool (g, "sync", "Sync", false, false);
        addChoice (g, "note", "Note", noteDivisionNames(), 14, false);
        addFloat (g, "stereo", "Stereo Phase", 0.0f, 180.0f, 90.0f, Unit::degrees, false);
        // v0.6.0 (appended). Projects saved before 0.6.0 load with Auto Gain off (see legacyDefaults).
        setVersionHint (2);
        addBool (g, "autogain", "Auto Gain", true, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        level.prepare (sr, (int) spec.maximumBlockSize, 1.5f);
    }

    void reset() override
    {
        for (auto& v : voices)
        {
            v.z = {};
            v.fb = {};
        }
        lfo[0].reset (0.0f); lfo[1].reset (0.0f);
        sweep = 0.0f;
        level.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        level.before (b, n);

        static constexpr int stageCounts[] { 2, 4, 6, 8, 12, 16, 24 };
        const int ns = stageCounts[juce::jlimit (0, 6, pi (stages))];
        const int st = pi (style);
        const float hz = pb (sync) ? (float) (c.bpm / 60.0 / noteDivisionBeats (pi (note))) : p (rate);
        const float dep = p (depth) / 100.0f;
        const float fbAmt = p (feedback) / 100.0f;
        const float fc = p (centre);
        const float phaseOff = p (stereo) / 360.0f;
        const bool vintage = st == 0;

        for (int i = 0; i < n; ++i)
        {
            if (st == 2)
            {
                // Endless: two phasers swept upward on a saw, half a cycle apart, crossfaded.
                sweep += hz / (float) sr;
                sweep -= std::floor (sweep);
            }
            for (int ch = 0; ch < nch; ++ch)
            {
                auto* x = b.getWritePointer (ch);
                const float in = x[i];
                float out = 0.0f;
                if (st == 2)
                {
                    for (int v = 0; v < 2; ++v)
                    {
                        float ph = sweep + 0.5f * (float) v + (ch == 1 ? phaseOff : 0.0f);
                        ph -= std::floor (ph);
                        const float f = fc * std::pow (2.0f, (ph - 0.5f) * 6.0f * std::max (0.2f, dep));
                        const float w = std::sin (dsp::pi * ph); // fade in/out at the ends of the sweep
                        out += w * w * runVoice (voices[(size_t) (v * 2 + ch)], in, f, ns, fbAmt, false, ch);
                    }
                }
                else
                {
                    const float l = lfo[(size_t) ch].process (sr, hz, dsp::Lfo::Shape::sine, ch == 1 ? phaseOff : 0.0f);
                    const float f = fc * std::pow (2.0f, l * 2.5f * dep);
                    out = runVoice (voices[(size_t) ch], in, f, ns, fbAmt, vintage, ch);
                }
                x[i] = 0.5f * (in + out);
            }
        }
        level.after (b, n, nch, pb (autoGain));
        liveSweep.store (st == 2 ? sweep : lfo[0].getPhase(), std::memory_order_relaxed);
    }

    /** Where the sweep is right now, for the rings in the readout. */
    float getGaugePosition() const override { return liveSweep.load (std::memory_order_relaxed); }

private:
    struct Voice
    {
        std::array<float, 24> z {};
        std::array<float, 2> fb {};
    };

    float runVoice (Voice& v, float in, float f, int ns, float fbAmt, bool vintage, int ch) noexcept
    {
        const float g = std::tan (dsp::pi * juce::jlimit (20.0f, (float) sr * 0.45f, f) / (float) sr);
        const float G = g / (1.0f + g);
        float s = in + fbAmt * (vintage ? std::tanh (1.5f * v.fb[(size_t) ch]) / 1.5f : v.fb[(size_t) ch]);
        for (int k = 0; k < ns; ++k)
        {
            // First-order TPT allpass: ap = 2·lp − x.
            auto& z = v.z[(size_t) k];
            const float vv = (s - z) * G;
            const float lp = vv + z;
            z = lp + vv;
            s = 2.0f * lp - s;
            if (vintage)
                s = std::tanh (s * 0.9f) / 0.9f; // gentle OTA non-linearity
        }
        v.fb[(size_t) ch] = s;
        return s;
    }

    double sr = 44100.0;
    dsp::LevelKeeper level;
    std::array<Voice, 4> voices;
    std::array<dsp::Lfo, 2> lfo;
    float sweep = 0.0f;
    std::atomic<float> liveSweep { 0.0f };
};

} // namespace afax
