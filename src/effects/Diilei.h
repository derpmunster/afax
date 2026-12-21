#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"

namespace afax
{

/** Kaikuu — stereo delay with tempo sync, ping-pong, ducking, and digital / tape / BBD
    characters in the feedback loop. */
class Diilei final : public EffectBase
{
public:
    Diilei() : EffectBase (EffectId::diilei) {}

    enum P { sync, note, feedback, level, tone, duck, mode,
             timeMs, pingPong, lowCut, modulation, drive, spread, width, freeze, killDry, numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addBool (g, "sync", "Sync", true, true);
        addChoice (g, "note", "Note", noteDivisionNames(), 7, true); // 1/8 dotted
        addFloat (g, "feedback", "Feedback", 0.0f, 110.0f, 35.0f, Unit::percent, true);
        addFloat (g, "level", "Echo Level", 0.0f, 100.0f, 50.0f, Unit::percent, true);
        addFloat (g, "tone", "Tone", 500.0f, 20000.0f, 7000.0f, Unit::Hz, true, 4000.0f);
        addFloat (g, "duck", "Duck", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addChoice (g, "mode", "Mode", { "Digital", "Tape", "BBD" }, 1, true);
        addFloat (g, "time", "Time", 1.0f, 2000.0f, 375.0f, Unit::ms, false, 300.0f);
        addBool (g, "pingpong", "Ping-Pong", false, false);
        addFloat (g, "lowcut", "Low Cut", 20.0f, 2000.0f, 120.0f, Unit::Hz, false, 200.0f);
        addFloat (g, "mod", "Modulation", 0.0f, 100.0f, 15.0f, Unit::percent, false);
        addFloat (g, "drive", "Saturation", 0.0f, 100.0f, 20.0f, Unit::percent, false);
        addFloat (g, "spread", "L/R Offset", 0.0f, 50.0f, 0.0f, Unit::percent, false);
        addFloat (g, "width", "Width", 0.0f, 100.0f, 100.0f, Unit::percent, false);
        addBool (g, "freeze", "Freeze", false, false);
        addBool (g, "killdry", "Kill Dry", false, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        line.setMaxSamples ((int) std::ceil (sr * 4.2), 2); // 4 s plus modulation headroom
        smoothedDelay = -1.0f;
    }

    void release() override { line.release(); }

    void reset() override
    {
        line.clear();
        lp.reset(); hp.reset(); sat.reset(); duckEnv.reset();
        wow.reset (0.0f); flutter.reset (0.3f);
        fb = {};
        smoothedDelay = -1.0f;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());

        const double beats = noteDivisionBeats (pi (note));
        const float ms = pb (sync) ? (float) (beats * 60000.0 / std::max (20.0, c.bpm)) : p (timeMs);
        const float targetDelay = juce::jlimit (1.0f, (float) (sr * 4.0), ms * 0.001f * (float) sr);
        if (smoothedDelay < 0.0f)
            smoothedDelay = targetDelay;

        const int m = pi (mode);
        const float fbAmt = p (feedback) / 100.0f;
        const bool frz = pb (freeze);
        const float toneHz = m == 2 ? std::min (p (tone), 4500.0f) : p (tone);
        lp.setup (false, sr, toneHz, 2);
        hp.setup (true, sr, p (lowCut), 2);
        duckEnv.setup (sr, 5.0f, 250.0f);
        const float duckAmt = p (duck) / 100.0f;
        const float lvl = p (level) / 100.0f;
        const float drv = 1.0f + 3.0f * p (drive) / 100.0f * (m == 0 ? 0.3f : 1.0f);
        const float modAmt = p (modulation) / 100.0f * (m == 0 ? 0.2f : 1.0f);
        const float spr = p (spread) / 100.0f;
        const float wid = p (width) / 100.0f;
        const bool pp = pb (pingPong);
        const float dryGain = pb (killDry) ? 0.0f : 1.0f;
        const float glide = 1.0f - std::exp (-1.0f / (0.08f * (float) sr)); // ~80 ms tape-style glide

        for (int i = 0; i < n; ++i)
        {
            smoothedDelay += glide * (targetDelay - smoothedDelay);

            const float inL = b.getReadPointer (0)[i];
            const float inR = nch > 1 ? b.getReadPointer (1)[i] : inL;
            const float d = duckEnv.process (std::max (std::abs (inL), std::abs (inR)), 0);
            const float duckGain = 1.0f - duckAmt * juce::jlimit (0.0f, 1.0f, (dsp::gainToDb (d) + 40.0f) / 34.0f);

            // Wow (slow) and flutter (fast) for tape/BBD; tiny drift for digital.
            // Depth at 100 %: wow ±3 ms, flutter ±0.3 ms.
            const float modS = modAmt * (0.003f * (float) sr * wow.process (sr, 0.6f, dsp::Lfo::Shape::sine)
                                         + 0.0003f * (float) sr * flutter.process (sr, 6.5f, dsp::Lfo::Shape::sine));

            float wet[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                const float dl = smoothedDelay * (ch == 1 ? 1.0f + spr : 1.0f) + modS * (ch == 1 ? -1.0f : 1.0f);
                wet[ch] = line.read (ch, dl);
            }

            float send[2];
            if (pp)
            {
                const float monoIn = frz ? 0.0f : 0.5f * (inL + inR);
                send[0] = monoIn + (frz ? 1.0f : fbAmt) * fb[1];
                send[1] = (frz ? 1.0f : fbAmt) * fb[0];
            }
            else
            {
                send[0] = (frz ? 0.0f : inL) + (frz ? 1.0f : fbAmt) * fb[0];
                send[1] = (frz ? 0.0f : inR) + (frz ? 1.0f : fbAmt) * fb[1];
            }

            for (int ch = 0; ch < 2; ++ch)
            {
                float s = send[ch];
                if (! frz)
                {
                    s = hp.process (lp.process (s, ch), ch);
                    s = sat.process (s * drv, ch) / drv; // keeps runaway feedback musical
                    if (m == 2)
                        s += 0.0004f * noiseGen.next();
                }
                line.push (ch, s);
                fb[(size_t) ch] = wet[ch];
            }
            line.advance();

            // Width on the echoes only.
            const float mid = 0.5f * (wet[0] + wet[1]), side = 0.5f * (wet[0] - wet[1]) * wid;
            const float outL = (mid + side) * lvl * duckGain, outR = (mid - side) * lvl * duckGain;
            b.getWritePointer (0)[i] = inL * dryGain + outL;
            if (nch > 1)
                b.getWritePointer (1)[i] = inR * dryGain + outR;
        }
        delayMs.store (ms);
    }

    double getTailSeconds() const override { return 10.0; }
    juce::String getStatusText() const override { return juce::String (juce::roundToInt (delayMs.load())) + " ms"; }

private:
    double sr = 44100.0;
    dsp::DelayLine line;
    dsp::CutFilter lp, hp;
    dsp::Adaa<dsp::shapers::Tanh> sat;
    dsp::EnvelopeFollower duckEnv;
    dsp::Lfo wow, flutter;
    dsp::Noise noiseGen;
    std::array<float, 2> fb {};
    float smoothedDelay = -1.0f;
    std::atomic<float> delayMs { 0.0f };
};

} // namespace afax
