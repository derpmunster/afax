#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"
#include "dsp/Space.h"

namespace afax
{

/** Kaivo — algorithmic reverb: velvet-style early reflections, allpass input
    diffusion and an 8-line modulated feedback delay network with Householder mixing
    and frequency-dependent decay.

    v0.6.0 adds, all off by default: Echo In (tempo-synced repeats in front of the reverb),
    Bloom (long all-passes that turn the attack into a swell), Shimmer (a pitched voice that
    joins the tail), a Long switch, and gated and reversed tails. */
class Riiverbi final : public EffectBase
{
public:
    Riiverbi() : EffectBase (EffectId::riiverbi) {}

    enum P { mode, size, decay, predelay, damping, level,
             lowCut, highCut, early, diffusion, modDepth, width, bassMult, duck, freeze, killDry,
             scSource,                                                      // v0.5.0
             bloom, shimmer, shimmerPitch, longTail, tail, tailLength,      // v0.6.0
             echoIn, echoNote, echoRepeats, numParams };

    static constexpr int numLines = 8;

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        const juce::String room, tailRow ("Tail"), toneRow ("Tone and width"), airRow ("Atmosphere"), echoRow ("Echo in"), duckRow ("Output");
        addChoice (g, "mode", "Space", { "Room", "Hall", "Plate", "Chamber", "Arena" }, 1, true);
        addFloat (g, "size", "Size", 0.0f, 100.0f, 50.0f, Unit::percent, true);
        addFloat (g, "decay", "Decay", 0.2f, 20.0f, 2.2f, Unit::seconds, true, 2.0f);
        addFloat (g, "predelay", "Pre-delay", 0.0f, 250.0f, 15.0f, Unit::ms, true, 40.0f);
        addFloat (g, "damping", "Tone", 1000.0f, 20000.0f, 7000.0f, Unit::Hz, true, 5000.0f);
        addFloat (g, "level", "Reverb Level", 0.0f, 100.0f, 30.0f, Unit::percent, true);
        setGroup (toneRow);
        addFloat (g, "lowcut", "Low Cut", 20.0f, 1000.0f, 100.0f, Unit::Hz, false, 150.0f);
        addFloat (g, "highcut", "High Cut", 2000.0f, 20000.0f, 16000.0f, Unit::Hz, false, 8000.0f);
        setGroup (tailRow);
        addFloat (g, "early", "Early/Late", 0.0f, 100.0f, 40.0f, Unit::percent, false);
        addFloat (g, "diffusion", "Diffusion", 0.0f, 100.0f, 75.0f, Unit::percent, false);
        addFloat (g, "moddepth", "Modulation", 0.0f, 100.0f, 30.0f, Unit::percent, false);
        setGroup (toneRow);
        addFloat (g, "width", "Width", 0.0f, 150.0f, 100.0f, Unit::percent, false);
        addFloat (g, "bassmult", "Bass Decay", 0.5f, 2.0f, 1.1f, Unit::x, false, 1.0f);
        setGroup (duckRow);
        addFloat (g, "duck", "Duck", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        setGroup (airRow);
        addBool (g, "freeze", "Freeze", false, false);
        setGroup (duckRow);
        addBool (g, "killdry", "Kill Dry", false, false);
        // v0.5.0 (appended): Duck listens to the sidechain (key) input when External.
        addChoice (g, "scsource", "Duck Source", { "Internal", "External" }, 0, false);

        // v0.6.0 (appended).
        setVersionHint (2);
        setGroup (airRow);
        addFloat (g, "bloom", "Bloom", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "shimmer", "Shimmer", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addChoice (g, "shimmerpitch", "Shimmer Pitch", { "Octave Up", "Fifth Up", "Octave Down" }, 0, false);
        addBool (g, "long", "Long (4x)", false, false);
        setGroup (tailRow);
        addChoice (g, "tail", "Tail Shape", { "Natural", "Gated", "Reverse" }, 0, false);
        addFloat (g, "taillength", "Tail Length", 80.0f, 2000.0f, 400.0f, Unit::ms, false, 400.0f);
        setGroup (echoRow);
        addFloat (g, "echoin", "Echo In", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addChoice (g, "echonote", "Echo Note", echoNotes(), 4, false); // 1/8 dotted
        addFloat (g, "echorepeats", "Echo Repeats", 0.0f, 95.0f, 45.0f, Unit::percent, false);
        orderUiGroups ({ room, airRow, tailRow, echoRow, toneRow, duckRow });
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

        echo.setMaxSamples ((int) (maxEchoSeconds * sr) + 8, 2);
        bloomer.prepare (sr, { 61.0f, 97.0f, 149.0f, 211.0f });
        shiftLine.setMaxSamples ((int) (0.3 * sr), 2);
        shaped.prepare (sr);
        for (auto* a : { &bloomAmt, &shimmerAmt, &shapeAmt, &echoAmt })
            a->prepare (sr, 20.0f);
        for (auto& f : echoTone) f.setCutoff (sr, 6500.0f);
        for (auto& f : shiftTone) f.setCutoff (sr, 7000.0f);
        shiftLow.setCutoff (sr, 180.0f);
        for (auto& h : heads)
            h.jitterSamples = 0.004f * (float) sr;
    }

    void release() override
    {
        pre.release(); er.release();
        for (auto& d : diffusers) d.release();
        for (auto& l : lines) l.release();
        echo.release(); bloomer.release(); shiftLine.release(); shaped.release();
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

        clearEcho(); clearBloom(); clearShimmer(); shaped.clear();
        for (auto* a : { &bloomAmt, &shimmerAmt, &shapeAmt, &echoAmt })
            a->snap (0.0f);
        fresh = true;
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
                                          { 1.8f, 1.2f, 0.6f, 0.9f } };  // Arena: big, with a slap off the far wall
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
        const float rt60 = pb (freeze) ? 1.0e9f : p (decay) * (pb (longTail) ? 4.0f : 1.0f);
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
        const float preWanted = std::max (1.0f, p (predelay) * 0.001f * (float) sr);
        if (fresh)
        {
            preTime = preWanted;
            preFade = 1.0f;
        }
        const float preFadeStep = 1.0f / (0.03f * (float) sr);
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

        // v0.6.0 stages. Each one costs nothing while it is off.
        const float bloomTo = p (bloom) / 100.0f, shimmerTo = p (shimmer) / 100.0f, echoTo = p (echoIn) / 100.0f;
        const float shapeTo = pi (tail) > 0 ? 1.0f : 0.0f;
        if (fresh) // after a reset nothing is ringing, so there is nothing to fade
        {
            bloomAmt.snap (bloomTo); shimmerAmt.snap (shimmerTo); echoAmt.snap (echoTo); shapeAmt.snap (shapeTo);
            fresh = false;
        }
        const bool blooming = bloomAmt.active (bloomTo), shimmering = shimmerAmt.active (shimmerTo);
        const bool echoing = echoAmt.active (echoTo), shaping = shapeAmt.active (shapeTo);
        // What was left in a stage when it was last switched off must not come back.
        if (blooming && ! wasBlooming) clearBloom();
        if (shimmering && ! wasShimmering) clearShimmer();
        if (echoing && ! wasEchoing) clearEcho();
        if (shaping && ! wasShaping) shaped.clear();
        wasBlooming = blooming; wasShimmering = shimmering; wasEchoing = echoing; wasShaping = shaping;

        const float speed = dsp::pitchChoiceSpeed (pi (shimmerPitch) + 1);
        const float grain[2] { 0.120f * (float) sr, 0.137f * (float) sr };
        const float echoWanted = (float) std::min ((double) maxEchoSeconds, noteDivisionBeats (firstEchoNote + pi (echoNote)) * 60.0 / std::max (20.0, c.bpm)) * (float) sr;
        const float echoFb = p (echoRepeats) / 100.0f;
        if (echoTime <= 0.0f)
            echoTime = echoWanted;
        const float echoFadeStep = 1.0f / (0.05f * (float) sr);
        if (shapeTo > 0.0f)
            shaped.set (pi (tail) == 1 ? dsp::ShapedTail::gated : dsp::ShapedTail::reversed, p (tailLength) * 0.001f);

        for (int i = 0; i < n; ++i)
        {
            const float inL = b.getReadPointer (0)[i];
            const float inR = nch > 1 ? b.getReadPointer (1)[i] : inL;

            // While Size is moving, every read blends the old size with the new one.
            const float fade = sizeFade;
            const bool fading = fade < 1.0f;
            auto blend = [fade] (float a, float z) { return a + fade * (z - a); };
            sizeFade = std::min (1.0f, sizeFade + fadeStep);

            // Echo In: repeats that go into the reverb, and are heard a little on their own.
            float feedL = inL, feedR = inR, echoOut[2] {};
            if (echoing)
            {
                if (echoFade >= 1.0f && std::abs (echoWanted - echoTime) > 1.0f)
                {
                    echoOld = echoTime; // a new time fades in, so the repeats keep their pitch
                    echoTime = echoWanted;
                    echoFade = 0.0f;
                }
                const float a = echoAmt.next (echoTo);
                const float in[2] { inL, inR };
                for (int ch = 0; ch < 2; ++ch)
                {
                    float e = echo.read (ch, echoTime);
                    if (echoFade < 1.0f)
                        e = echo.read (ch, echoOld) + echoFade * (e - echo.read (ch, echoOld));
                    e = echoTone[(size_t) ch].lowPass (e, 0);
                    echo.push (ch, (frz ? 0.0f : in[ch]) + echoFb * e);
                    echoOut[ch] = a * e;
                }
                echo.advance();
                echoFade = std::min (1.0f, echoFade + echoFadeStep);
                feedL += echoOut[0];
                feedR += echoOut[1];
            }

            // Pre-delay.
            pre.push (0, frz ? 0.0f : feedL);
            pre.push (1, frz ? 0.0f : feedR);
            if (preFade >= 1.0f && std::abs (preWanted - preTime) > 0.01f)
            {
                preOld = preTime; // a new pre-delay fades in, without clicks or a change of pitch
                preTime = preWanted;
                preFade = 0.0f;
            }
            float x[2] { pre.read (0, preTime), pre.read (1, preTime) };
            if (preFade < 1.0f)
            {
                for (int ch = 0; ch < 2; ++ch)
                    x[ch] = pre.read (ch, preOld) + preFade * (x[ch] - pre.read (ch, preOld));
                preFade = std::min (1.0f, preFade + preFadeStep);
            }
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

            // Shimmer: a pitched copy joins what goes into the tail, and climbs a second step.
            if (shimmering)
            {
                const float a = shimmerAmt.next (shimmerTo);
                const float keep = 1.0f / std::sqrt (1.0f + shimmerGain * shimmerGain * a * a); // same tail level
                for (int ch = 0; ch < 2; ++ch)
                {
                    auto& h = heads[(size_t) ch];
                    h.step (speed, grain[ch]);
                    float v = h.read (shiftLine, ch, dsp::PitchHeads::swing (speed, grain[ch]) + 0.006f * (float) sr);
                    v = shiftTone[(size_t) ch].lowPass (v, 0);
                    v = shiftTone[(size_t) ch].lowPass (v, 1);
                    v -= shiftLow.lowPass (v, ch);
                    shiftLine.push (ch, x[ch] + 0.4f * v);
                    x[ch] = keep * (x[ch] + shimmerGain * a * v);
                }
                shiftLine.advance();
            }

            // Bloom: long all-passes spread the attack over most of a second.
            float bloomNow = 0.0f;
            if (blooming)
            {
                bloomNow = bloomAmt.next (bloomTo);
                const float straight = std::cos (halfPi * bloomNow), smeared = std::sin (halfPi * bloomNow);
                for (int ch = 0; ch < 2; ++ch)
                    x[ch] = straight * x[ch] + smeared * bloomer.process (x[ch], ch, 0.62f);
                bloomer.advance();
            }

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

            if (shaping) // a gated or reversed tail takes the place of the natural one
            {
                const float a = shapeAmt.next (shapeTo);
                float out2[2];
                shaped.process (x, out2);
                lateL += a * (shapedGain * out2[0] - lateL);
                lateR += a * (shapedGain * out2[1] - lateR);
                erOut[0] *= 1.0f - a;
                erOut[1] *= 1.0f - a;
            }
            if (blooming)
            {
                erOut[0] *= 1.0f - bloomNow; // the first reflections would give the attack away
                erOut[1] *= 1.0f - bloomNow;
            }

            float wetL = (erOut[0] * erMix + lateL * 0.35f * lateMix);
            float wetR = (erOut[1] * erMix + lateR * 0.35f * lateMix);
            wetL = highCutF.process (lowCutF.process (wetL, 0), 0);
            wetR = highCutF.process (lowCutF.process (wetR, 1), 1);
            if (echoing)
            {
                wetL += echoDirect * echoOut[0];
                wetR += echoDirect * echoOut[1];
            }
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
        shapeShown.store (pi (tail));
        lengthShown.store (p (tailLength));
        const float repeats = echoTo > 0.0f ? 1.0f + 6.9f / -std::log (std::max (0.01f, echoFb)) : 0.0f;
        extraTail.store (repeats * echoTime / (float) sr + (blooming ? 1.5f : 0.0f) + (shaping ? p (tailLength) * 0.001f : 0.0f));
    }

    bool usesSidechain() const override { return true; }
    double getTailSeconds() const override
    {
        const double rt = (double) rtShown.load();
        const double natural = std::min (rt > 20.0 && rt < 1000.0 ? 120.0 : 30.0, rt * 1.5 + 0.3); // up to 80 s with Long
        return std::min (120.0, natural + (double) extraTail.load());
    }
    juce::String getStatusText() const override
    {
        if (shapeShown.load() > 0)
            return (shapeShown.load() == 1 ? "Gated, " : "Reverse, ") + juce::String (juce::roundToInt (lengthShown.load())) + " ms";
        return rtShown.load() > 1000.0f ? juce::String ("Frozen") : "Fades in " + juce::String (rtShown.load(), 1) + " s";
    }

    /** 1/16 to a whole bar. */
    static juce::StringArray echoNotes()
    {
        juce::StringArray names;
        for (int k = firstEchoNote; k <= lastEchoNote; ++k)
            names.add (noteDivisionNames()[k]);
        return names;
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

    // v0.6.0
    static constexpr int firstEchoNote = 3, lastEchoNote = 14;
    static constexpr float maxEchoSeconds = 4.0f, halfPi = juce::MathConstants<float>::halfPi;
    static constexpr float shimmerGain = 1.4f, shapedGain = 1.75f, echoDirect = 0.35f;
    void clearEcho() noexcept
    {
        echo.clear();
        for (auto& f : echoTone) f.reset();
        echoTime = 0.0f;
        echoFade = 1.0f;
    }
    void clearBloom() noexcept { bloomer.clear(); }
    void clearShimmer() noexcept
    {
        shiftLine.clear();
        for (auto& f : shiftTone) f.reset();
        shiftLow.reset();
        heads[0].reset (0.0f);
        heads[1].reset (0.31f);
    }
    dsp::DelayLine echo, shiftLine;
    std::array<dsp::OnePole, 2> echoTone, shiftTone;
    dsp::OnePole shiftLow;
    dsp::Smear bloomer;
    std::array<dsp::PitchHeads, 2> heads;
    dsp::ShapedTail shaped;
    dsp::Glide bloomAmt, shimmerAmt, shapeAmt, echoAmt;
    float echoTime = 0.0f, echoOld = 0.0f, echoFade = 1.0f;
    float preTime = 0.0f, preOld = 0.0f, preFade = 1.0f;
    bool fresh = true, wasBlooming = false, wasShimmering = false, wasEchoing = false, wasShaping = false;
    std::atomic<int> shapeShown { 0 };
    std::atomic<float> lengthShown { 400.0f }, extraTail { 0.0f };
};

} // namespace afax
