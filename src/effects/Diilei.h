#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"

namespace afax
{

/** Kaikuu — stereo delay with tempo sync, ping-pong, ducking, and digital / tape / BBD
    characters in the feedback loop.

    The echoes keep the pitch of the input. When the delay time changes (the Time knob, a new
    note value or a tempo change) the old echo crossfades into the new one over 50 ms instead
    of gliding, which would bend the pitch. Repitch brings back the tape-machine glide, and
    Modulation (off by default) adds wow and flutter, for when a bend is wanted. */
class Diilei final : public EffectBase
{
public:
    Diilei() : EffectBase (EffectId::diilei) {}

    enum P { sync, note, feedback, level, tone, duck, mode,
             timeMs, pingPong, lowCut, modulation, drive, spread, width, freeze, killDry, repitch,
             scSource, numParams }; // v0.5.0: scSource appended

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
        addFloat (g, "mod", "Modulation", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addFloat (g, "drive", "Saturation", 0.0f, 100.0f, 20.0f, Unit::percent, false);
        addFloat (g, "spread", "L/R Offset", 0.0f, 50.0f, 0.0f, Unit::percent, false);
        addFloat (g, "width", "Width", 0.0f, 100.0f, 100.0f, Unit::percent, false);
        addBool (g, "freeze", "Freeze", false, false);
        addBool (g, "killdry", "Kill Dry", false, false);
        addBool (g, "repitch", "Repitch", false, false); // glide to a new time like tape, bending the pitch
        // v0.5.0 (appended): Duck listens to the sidechain (key) input when External.
        addChoice (g, "scsource", "Duck Source", { "Internal", "External" }, 0, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        line.setMaxSamples ((int) std::ceil (sr * 4.2), 2); // 4 s plus modulation headroom
        curDelay = -1.0f;
        fadePos = 1.0f;
    }

    void release() override { line.release(); }

    void reset() override
    {
        line.clear();
        lp.reset(); hp.reset(); sat.reset(); duckEnv.reset();
        wow.reset (0.0f); flutter.reset (0.3f);
        fb = {};
        curDelay = -1.0f;
        fadePos = 1.0f;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());

        const double beats = noteDivisionBeats (pi (note));
        const float ms = pb (sync) ? (float) (beats * 60000.0 / std::max (20.0, c.bpm)) : p (timeMs);
        const float targetDelay = juce::jlimit (1.0f, (float) (sr * 4.0), ms * 0.001f * (float) sr);
        if (curDelay < 0.0f)
            curDelay = targetDelay;

        const int m = pi (mode);
        const float fbAmt = p (feedback) / 100.0f;
        const bool frz = pb (freeze);
        const float toneHz = m == 2 ? std::min (p (tone), 4500.0f) : p (tone);
        lp.setup (false, sr, toneHz, 2);
        hp.setup (true, sr, p (lowCut), 2);
        duckEnv.setup (sr, 5.0f, 250.0f);
        const float duckAmt = p (duck) / 100.0f;
        // External listens only to the key: with no key connected, nothing ducks.
        const bool external = pi (scSource) == 1;
        const int keyCh = external && c.sidechain != nullptr ? std::min (2, c.sidechain->getNumChannels()) : 0;
        const float lvl = p (level) / 100.0f;
        const float drv = 1.0f + 3.0f * p (drive) / 100.0f * (m == 0 ? 0.3f : 1.0f);
        const float modAmt = p (modulation) / 100.0f * (m == 0 ? 0.2f : 1.0f);
        const float spr = p (spread) / 100.0f;
        const float wid = p (width) / 100.0f;
        const bool pp = pb (pingPong);
        const float dryGain = pb (killDry) ? 0.0f : 1.0f;
        const bool glideMode = pb (repitch);
        const float glide = 1.0f - std::exp (-1.0f / (0.08f * (float) sr)); // ~80 ms tape-style glide
        const float fadeStep = 1.0f / (0.05f * (float) sr);                  // 50 ms crossfade

        for (int i = 0; i < n; ++i)
        {
            if (glideMode)
            {
                curDelay += glide * (targetDelay - curDelay); // bends the pitch while it moves
                fadePos = 1.0f;
            }
            else if (fadePos >= 1.0f && std::abs (targetDelay - curDelay) > 1.0f)
            {
                prevDelay = curDelay; // start a crossfade from the old time to the new one
                curDelay = targetDelay;
                fadePos = 0.0f;
            }
            const bool fading = fadePos < 1.0f;
            const float fadeIn = fading ? 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * fadePos) : 1.0f;
            if (fading)
                fadePos = std::min (1.0f, fadePos + fadeStep);

            const float inL = b.getReadPointer (0)[i];
            const float inR = nch > 1 ? b.getReadPointer (1)[i] : inL;
            float duckIn = external ? 0.0f : std::max (std::abs (inL), std::abs (inR));
            if (keyCh > 0)
            {
                duckIn = std::abs (c.sidechain->getReadPointer (0)[i]);
                if (keyCh > 1)
                    duckIn = std::max (duckIn, std::abs (c.sidechain->getReadPointer (1)[i]));
            }
            const float d = duckEnv.process (duckIn, 0);
            const float duckGain = 1.0f - duckAmt * juce::jlimit (0.0f, 1.0f, (dsp::gainToDb (d) + 40.0f) / 34.0f);

            // Wow (slow) and flutter (fast) for tape/BBD; tiny drift for digital.
            // Depth at 100 %: wow ±1.5 ms, flutter ±0.15 ms, about ±18 cents on each pass.
            const float modS = modAmt * (0.0015f * (float) sr * wow.process (sr, 0.6f, dsp::Lfo::Shape::sine)
                                         + 0.00015f * (float) sr * flutter.process (sr, 6.5f, dsp::Lfo::Shape::sine));

            float wet[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                const float scale = ch == 1 ? 1.0f + spr : 1.0f, wobble = modS * (ch == 1 ? -1.0f : 1.0f);
                wet[ch] = line.read (ch, curDelay * scale + wobble);
                if (fading)
                    wet[ch] = wet[ch] * fadeIn + line.read (ch, prevDelay * scale + wobble) * (1.0f - fadeIn);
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

    bool usesSidechain() const override { return true; }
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
    float curDelay = -1.0f, prevDelay = 0.0f; // samples; prevDelay is the time being faded out
    float fadePos = 1.0f;                     // 0..1 through a crossfade, 1 when none is running
    std::atomic<float> delayMs { 0.0f };
};

} // namespace afax
