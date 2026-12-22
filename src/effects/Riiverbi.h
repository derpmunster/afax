#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"

namespace afax
{

/** Kaivo — algorithmic reverb: velvet-style early reflections, allpass input
    diffusion and an 8-line modulated feedback delay network with Householder mixing
    and frequency-dependent decay. */
class Riiverbi final : public EffectBase
{
public:
    Riiverbi() : EffectBase (EffectId::riiverbi) {}

    enum P { mode, size, decay, predelay, damping, level,
             lowCut, highCut, early, diffusion, modDepth, width, bassMult, duck, freeze, killDry,
             scSource, numParams }; // v0.5.0: scSource appended

    static constexpr int numLines = 8;

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addChoice (g, "mode", "Space", { "Room", "Hall", "Plate", "Chamber", "Arena" }, 1, true);
        addFloat (g, "size", "Size", 0.0f, 100.0f, 50.0f, Unit::percent, true);
        addFloat (g, "decay", "Decay", 0.2f, 20.0f, 2.2f, Unit::seconds, true, 2.0f);
        addFloat (g, "predelay", "Pre-delay", 0.0f, 250.0f, 15.0f, Unit::ms, true, 40.0f);
        addFloat (g, "damping", "Tone", 1000.0f, 20000.0f, 7000.0f, Unit::Hz, true, 5000.0f);
        addFloat (g, "level", "Reverb Level", 0.0f, 100.0f, 30.0f, Unit::percent, true);
        addFloat (g, "lowcut", "Low Cut", 20.0f, 1000.0f, 100.0f, Unit::Hz, false, 150.0f);
        addFloat (g, "highcut", "High Cut", 2000.0f, 20000.0f, 16000.0f, Unit::Hz, false, 8000.0f);
        addFloat (g, "early", "Early/Late", 0.0f, 100.0f, 40.0f, Unit::percent, false);
        addFloat (g, "diffusion", "Diffusion", 0.0f, 100.0f, 75.0f, Unit::percent, false);
        addFloat (g, "moddepth", "Modulation", 0.0f, 100.0f, 30.0f, Unit::percent, false);
        addFloat (g, "width", "Width", 0.0f, 150.0f, 100.0f, Unit::percent, false);
        addFloat (g, "bassmult", "Bass Decay", 0.5f, 2.0f, 1.1f, Unit::x, false, 1.0f);
        addFloat (g, "duck", "Duck", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addBool (g, "freeze", "Freeze", false, false);
        addBool (g, "killdry", "Kill Dry", false, false);
        // v0.5.0 (appended): Duck listens to the sidechain (key) input when External.
        addChoice (g, "scsource", "Duck Source", { "Internal", "External" }, 0, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        const float scale = (float) (sr / 48000.0);
        pre.setMaxSamples ((int) (0.26 * sr) + 8, 2);
        er.setMaxSamples ((int) (0.25 * sr), 2);
        for (auto& d : diffusers)
            d.setMaxSamples ((int) (700 * scale * 3.2f), 2);
        for (auto& l : lines)
            l.setMaxSamples ((int) (4000 * scale * 3.2f) + 64, 1);

        // Velvet-noise early reflection taps: sparse, random sign, spread over ~80 ms.
        dsp::Noise rng;
        for (int t = 0; t < numTaps; ++t)
        {
            erTime[(size_t) t] = (0.004f + 0.076f * ((float) t + 0.5f * (rng.next() + 1.0f)) / numTaps);
            erGain[(size_t) t] = (rng.next() > 0.0f ? 1.0f : -1.0f) * (1.0f - 0.7f * (float) t / numTaps) * 0.35f;
        }
    }

    void release() override
    {
        pre.release(); er.release();
        for (auto& d : diffusers) d.release();
        for (auto& l : lines) l.release();
    }

    void reset() override
    {
        pre.clear(); er.clear();
        for (auto& d : diffusers) d.clear();
        for (auto& l : lines) l.clear();
        for (auto& f : damp) f.reset();
        for (auto& f : bassSplit) f.reset();
        for (auto& o : lfos) o.reset();
        for (int k = 0; k < numLines; ++k) lfos[(size_t) k].reset ((float) k / numLines);
        lowCutF.reset(); highCutF.reset(); duckEnv.reset();
        scaleNow = scaleNext = 0.0f;
        sizeFade = 1.0f;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const float fsScale = (float) (sr / 48000.0);

        // Space modes set the room's proportions; Size scales within them.
        struct Space { float scale, erAmt, diff, bright; };
        static constexpr Space spaces[] { { 0.45f, 1.0f, 0.8f, 1.0f },   // Room
                                          { 1.0f, 0.6f, 0.75f, 1.0f },   // Hall
                                          { 0.7f, 0.0f, 0.9f, 1.4f },    // Plate
                                          { 0.65f, 0.9f, 0.7f, 0.9f },   // Chamber
                                          { 1.8f, 1.2f, 0.6f, 0.9f } };  // Arena: big, with a slap off the boards
        const auto& sp = spaces[juce::jlimit (0, 4, pi (mode))];
        const float wantedScale = sp.scale * (0.5f + p (size) / 100.0f);
        if (scaleNext <= 0.0f)
            scaleNext = wantedScale; // first block after a reset
        if (sizeFade >= 1.0f)
            scaleNow = scaleNext;
        if (sizeFade >= 1.0f && std::abs (wantedScale - scaleNow) > 1.0e-4f)
        {
            // A new size crossfades from the old delay lengths to the new ones. Sliding the
            // lengths instead would bend the pitch of the whole tail, and jumping would click.
            scaleNext = wantedScale;
            sizeFade = 0.0f;
        }
        const float fadeStep = 1.0f / (sizeFadeSeconds * (float) sr);

        static constexpr int baseLen[numLines] { 1031, 1327, 1523, 1801, 2053, 2311, 2633, 2953 };
        static constexpr int diffLen[numDiff] { 142, 107, 379, 277 };
        float len[2][numLines]; // [0] the size being heard, [1] the one being faded to
        const float scales[2] { scaleNow, scaleNext };
        const float rt60 = pb (freeze) ? 1.0e9f : p (decay);
        const float bassRt = rt60 * p (bassMult);
        const float dampHz = std::min (20000.0f, p (damping) * sp.bright);
        for (int k = 0; k < numLines; ++k)
        {
            for (size_t s = 0; s < 2; ++s)
            {
                len[s][k] = std::min ((float) lines[(size_t) k].capacity() - 40.0f, baseLen[k] * fsScale * scales[s]);
                gHigh[s][(size_t) k] = std::pow (10.0f, -3.0f * len[s][k] / (rt60 * (float) sr));
                gLow[s][(size_t) k] = std::pow (10.0f, -3.0f * len[s][k] / (bassRt * (float) sr));
            }
            damp[(size_t) k].setCutoff (sr, pb (freeze) ? 20000.0f : dampHz);
            bassSplit[(size_t) k].setCutoff (sr, 250.0f);
        }
        const float diffG = 0.75f * sp.diff * p (diffusion) / 100.0f;
        const float preSamples = p (predelay) * 0.001f * (float) sr;
        // Slow, shallow line modulation: enough to break up metallic ringing without the tail
        // drifting off pitch (it recirculates, so every pass adds a little).
        const float modSamples = p (modDepth) / 100.0f * 6.0f * fsScale;
        const float erMix = sp.erAmt * (1.0f - p (early) / 100.0f) * 1.2f;
        const float lateMix = 0.5f + p (early) / 100.0f;
        lowCutF.setup (true, sr, p (lowCut), 2);
        highCutF.setup (false, sr, p (highCut), 2);
        duckEnv.setup (sr, 10.0f, 300.0f);
        const float duckAmt = p (duck) / 100.0f;
        // External listens only to the key: with no key connected, nothing ducks.
        const bool external = pi (scSource) == 1;
        const int keyCh = external && c.sidechain != nullptr ? std::min (2, c.sidechain->getNumChannels()) : 0;
        const float wid = p (width) / 100.0f;
        const float lvl = p (level) / 100.0f;
        const float dryGain = pb (killDry) ? 0.0f : 1.0f;
        const bool frz = pb (freeze);

        for (int i = 0; i < n; ++i)
        {
            const float inL = b.getReadPointer (0)[i];
            const float inR = nch > 1 ? b.getReadPointer (1)[i] : inL;

            // While Size is moving, every read blends the old size with the new one.
            const float fade = sizeFade;
            const bool fading = fade < 1.0f;
            auto blend = [fade] (float a, float z) { return a + fade * (z - a); };
            sizeFade = std::min (1.0f, sizeFade + fadeStep);

            // Pre-delay.
            pre.push (0, frz ? 0.0f : inL);
            pre.push (1, frz ? 0.0f : inR);
            float x[2] { pre.read (0, std::max (1.0f, preSamples)), pre.read (1, std::max (1.0f, preSamples)) };
            pre.advance();

            // Early reflections (tapped delay, stereo-decorrelated by tap parity).
            er.push (0, x[0]);
            er.push (1, x[1]);
            float erOut[2] {};
            for (int t = 0; t < numTaps; ++t)
            {
                const float d = erTime[(size_t) t];
                const int ch = t & 1;
                float v = er.read (ch, d * scales[1] * (float) sr);
                if (fading)
                    v = blend (er.read (ch, d * scales[0] * (float) sr), v);
                erOut[ch] += erGain[(size_t) t] * v;
            }
            er.advance();

            // Input diffusion: Schroeder allpasses.
            for (int k = 0; k < numDiff; ++k)
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float d = diffLen[k] * fsScale, side = ch == 1 ? 1.07f : 1.0f;
                    float delayed = diffusers[(size_t) k].read (ch, d * std::max (0.3f, scales[1]) * side);
                    if (fading)
                        delayed = blend (diffusers[(size_t) k].read (ch, d * std::max (0.3f, scales[0]) * side), delayed);
                    const float v = x[ch] + diffG * delayed;
                    diffusers[(size_t) k].push (ch, v);
                    x[ch] = delayed - diffG * v;
                }
            for (auto& d : diffusers)
                d.advance();

            // FDN: read, damp, mix (Householder), write back with input.
            float out[numLines];
            float sum = 0.0f;
            for (int k = 0; k < numLines; ++k)
            {
                const float mod = modSamples * lfos[(size_t) k].process (sr, 0.15f + 0.035f * (float) k, dsp::Lfo::Shape::sine);
                float v = lines[(size_t) k].read (0, len[1][k] + mod);
                float low = gLow[1][(size_t) k], high = gHigh[1][(size_t) k];
                if (fading)
                {
                    v = blend (lines[(size_t) k].read (0, len[0][k] + mod), v);
                    low = blend (gLow[0][(size_t) k], low);
                    high = blend (gHigh[0][(size_t) k], high);
                }
                const float lowPart = bassSplit[(size_t) k].lowPass (v, 0);
                v = lowPart * low + (v - lowPart) * high;
                v = damp[(size_t) k].lowPass (v, 0);
                out[k] = v;
                sum += v;
            }
            const float h = 2.0f / numLines * sum;
            float lateL = 0.0f, lateR = 0.0f;
            for (int k = 0; k < numLines; ++k)
            {
                const float in = (k & 1) ? x[1] : x[0];
                lines[(size_t) k].push (0, out[k] - h + (frz ? 0.0f : in * 0.5f));
                lines[(size_t) k].advance();
                // Output taps with alternating signs per side.
                lateL += ((k % 4) < 2 ? out[k] : -out[k]);
                lateR += ((k % 4) == 0 || (k % 4) == 3 ? out[k] : -out[k]);
            }

            float wetL = (erOut[0] * erMix + lateL * 0.35f * lateMix);
            float wetR = (erOut[1] * erMix + lateR * 0.35f * lateMix);
            wetL = highCutF.process (lowCutF.process (wetL, 0), 0);
            wetR = highCutF.process (lowCutF.process (wetR, 1), 1);
            const float mid = 0.5f * (wetL + wetR), side = 0.5f * (wetL - wetR) * wid;
            float duckIn = external ? 0.0f : std::max (std::abs (inL), std::abs (inR));
            if (keyCh > 0)
            {
                duckIn = std::abs (c.sidechain->getReadPointer (0)[i]);
                if (keyCh > 1)
                    duckIn = std::max (duckIn, std::abs (c.sidechain->getReadPointer (1)[i]));
            }
            const float dk = duckEnv.process (duckIn, 0);
            const float duckGain = 1.0f - duckAmt * juce::jlimit (0.0f, 1.0f, (dsp::gainToDb (dk) + 40.0f) / 34.0f);
            const float g = lvl * duckGain;

            b.getWritePointer (0)[i] = inL * dryGain + (mid + side) * g;
            if (nch > 1)
                b.getWritePointer (1)[i] = inR * dryGain + (mid - side) * g;
        }
        rtShown.store (rt60);
    }

    bool usesSidechain() const override { return true; }
    double getTailSeconds() const override { return std::min (30.0, (double) rtShown.load() * 1.5 + 0.3); }
    juce::String getStatusText() const override
    {
        return rtShown.load() > 1000.0f ? juce::String ("FROZEN") : "RT60 " + juce::String (rtShown.load(), 1) + " s";
    }

private:
    static constexpr int numDiff = 4, numTaps = 18;
    double sr = 44100.0;
    dsp::DelayLine pre, er;
    std::array<dsp::DelayLine, numDiff> diffusers;
    std::array<dsp::DelayLine, numLines> lines;
    std::array<dsp::OnePole, numLines> damp, bassSplit;
    std::array<dsp::Lfo, numLines> lfos;
    std::array<std::array<float, numLines>, 2> gHigh {}, gLow {};
    static constexpr float sizeFadeSeconds = 0.08f;
    float scaleNow = 0.0f, scaleNext = 0.0f, sizeFade = 1.0f;
    std::array<float, numTaps> erTime {}, erGain {};
    dsp::CutFilter lowCutF, highCutF;
    dsp::EnvelopeFollower duckEnv;
    std::atomic<float> rtShown { 2.0f };
};

} // namespace afax
