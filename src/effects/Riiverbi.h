#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"
#include "dsp/OldHall.h"
#include "dsp/Space.h"

namespace afax
{

/** Kaivo — algorithmic reverb: velvet-style early reflections, allpass input
    diffusion and an 8-line modulated feedback delay network with Householder mixing
    and frequency-dependent decay.

    v0.6.0 adds, all off by default: Echo In (tempo-synced repeats in front of the reverb),
    Bloom (long all-passes that turn the attack into a swell), Shimmer (a pitched voice that
    joins the tail), a Long switch, and gated and reversed tails.

    Hall 1978 (D130) has a network of its own, dsp::OldHall. All that is around it is shared. */
class Riiverbi final : public EffectBase
{
public:
    Riiverbi() : EffectBase (EffectId::riiverbi) {}

    enum P { mode, size, decay, predelay, damping, level,
             lowCut, highCut, early, diffusion, modDepth, width, bassMult, duck, freeze, killDry,
             scSource,                                                      // v0.5.0
             bloom, shimmer, shimmerPitch, longTail, tail, tailLength,      // v0.6.0
             echoIn, echoNote, echoRepeats,
             bassBelow, oldGrain,                                              // after v1.3.0
             numParams };

    static constexpr int numLines = 8;
    static constexpr int hall1978 = 5; // in the Space list

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        const juce::String room, tailRow ("Tail"), toneRow ("Tone and width"), airRow ("Atmosphere"), echoRow ("Echo in"), duckRow ("Output");
        addChoice (g, "mode", "Space", { "Room", "Hall", "Plate", "Chamber", "Arena", "Hall 1978" }, 1, true, hall1978);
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
        // After v1.3.0 (appended).
        setVersionHint (8);
        setGroup (toneRow);
        addFloat (g, "bassbelow", "Bass Below", 80.0f, 2000.0f, usualBassBelow, Unit::Hz, false, 400.0f);
        showBehind ("bassbelow", "bassmult");
        setGroup (room);
        addFloat (g, "grain", "Grain", 0.0f, 100.0f, 50.0f, Unit::percent, true);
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
        lines.setMaxSamples ((int) (4000 * scale * 3.2f) + 64, numLines);
        decaySet = {}; // another sample rate
        oldHall.prepare (sr);
        oldAmt.prepare (sr, 25.0f);
        for (auto* a : { &erNow, &lateNow })
            a->prepare (sr, 20.0f);
        diffNow.prepare (sr / dsp::longestRun, 20.0f);
        for (int k = 0; k < numLines; ++k)
            swayStep[(size_t) k] = (float) ((0.15f + 0.035f * (float) k) / sr);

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
        lines.release();
        echo.release(); bloomer.release(); shiftLine.release(); shaped.release(); oldHall.release();
    }

    void reset() override
    {
        pre.clear(); er.clear();
        for (auto& d : diffusers) d.clear();
        clearLines();
        oldHall.clear();
        oldAmt.snap (0.0f);
        for (int k = 0; k < numLines; ++k) sway[(size_t) k] = (float) k / numLines;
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
                                          { 1.8f, 1.2f, 0.6f, 0.9f },    // Arena: big, with a slap off the far wall
                                          { 1.0f, 0.5f, 0.75f, 1.0f } }; // Hall 1978: few reflections, a slow start
        const auto& sp = spaces[juce::jlimit (0, 5, pi (mode))];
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
        const std::array decayNow { scaleNow, scaleNext, rt60, bassRt };
        const bool sameDecay = std::equal (decayNow.begin(), decayNow.end(), decaySet.begin(), [] (float x, float y) { return juce::exactlyEqual (x, y); });
        decaySet = decayNow;
        for (int k = 0; k < numLines; ++k)
            for (size_t s = 0; s < 2; ++s)
            {
                len[s][k] = std::min ((float) lines.capacity() - 40.0f, baseLen[k] * fsScale * scales[s]);
                if (sameDecay)
                    continue;
                gHigh[s][(size_t) k] = std::pow (10.0f, -3.0f * len[s][k] / (rt60 * (float) sr));
                gLow[s][(size_t) k] = std::pow (10.0f, -3.0f * len[s][k] / (bassRt * (float) sr));
            }
        damp = dsp::OnePole::coefficient (sr, pb (freeze) ? 20000.0f : dampHz);
        const float below = p (bassBelow);
        bassSplit = dsp::OnePole::coefficient (sr, std::abs (below - usualBassBelow) < 0.01f ? usualBassBelow : below);
        const float diffTo = 0.75f * sp.diff * p (diffusion) / 100.0f;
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
        const float erTo = sp.erAmt * (1.0f - p (early) / 100.0f) * 1.2f;
        const float lateTo = 0.5f + p (early) / 100.0f;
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
        const float oldTo = pi (mode) == hall1978 ? 1.0f : 0.0f;
        const bool starting = fresh;
        if (fresh) // after a reset nothing is ringing, so there is nothing to fade
        {
            bloomAmt.snap (bloomTo); shimmerAmt.snap (shimmerTo); echoAmt.snap (echoTo); shapeAmt.snap (shapeTo);
            oldAmt.snap (oldTo);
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

        // Two networks: only the one in use runs, and both while one takes over from the other.
        const bool inOld = oldAmt.active (oldTo), modern = oldAmt.now < 1.0f || oldTo < 1.0f;
        if (inOld && ! wasOld) oldHall.clear();
        if (modern && ! wasModern) clearLines();
        wasOld = inOld; wasModern = modern;
        // With Hall 1978 in play these three glide. The other spaces jump, as they always have.
        std::array<dsp::Glide*, 3> glides { &diffNow, &erNow, &lateNow };
        const std::array glideTo { diffTo, erTo, lateTo };
        if (! inOld || starting)
            for (size_t k = 0; k < glides.size(); ++k)
                glides[k]->snap (glideTo[k]);
        if (inOld)
        {
            dsp::OldHall::Settings s;
            s.scale = { scaleNow, scaleNext };
            s.rt60 = rt60;
            s.bassRt = bassRt;
            s.damp = damp;
            s.bassSplit = bassSplit;
            s.smooth = p (diffusion) / 100.0f;
            s.depth = p (modDepth) / 100.0f;
            s.grain = p (oldGrain) / 100.0f;
            s.frozen = frz;
            oldHall.set (s);
        }

        const float speed = dsp::pitchChoiceSpeed (pi (shimmerPitch) + 1);
        const std::array grain = shimmerGrains();
        const float echoWanted = (float) std::min ((double) maxEchoSeconds, noteDivisionBeats (firstEchoNote + pi (echoNote)) * 60.0 / std::max (20.0, c.bpm)) * (float) sr;
        const float echoFb = p (echoRepeats) / 100.0f;
        if (echoTime <= 0.0f)
            echoTime = echoWanted;
        const float echoFadeStep = 1.0f / (0.05f * (float) sr);
        if (shapeTo > 0.0f)
            shaped.set (pi (tail) == 1 ? dsp::ShapedTail::gated : dsp::ShapedTail::reversed, p (tailLength) * 0.001f);

        // Everything is worked out in runs of a few samples, stage by stage: that is several times lighter
        // than sample by sample. A run is never longer than the shortest way round in here.
        float diffTime[2][numDiff][2];
        float shortest = (float) std::min ({ longestRun, bloomer.shortest(), shaped.shortest() }) + 1.0f;
        for (size_t s = 0; s < 2; ++s)
            for (int k = 0; k < numDiff; ++k)
                for (int ch = 0; ch < 2; ++ch)
                {
                    diffTime[s][k][ch] = diffLen[k] * fsScale * std::max (0.3f, scales[s]) * (ch == 1 ? 1.07f : 1.0f);
                    shortest = std::min (shortest, diffTime[s][k][ch]);
                }
        const int most = std::max (1, (int) shortest - 1);

        for (int start = 0, m = 0; start < n; start += m)
        {
            m = std::min (most, n - start);
            const float* in[2] { b.getReadPointer (0) + start, b.getReadPointer (nch - 1) + start };
            float x[2][runRoom];

            // While Size is moving, every read blends the old size with the new one.
            float fades[runRoom];
            int fading = 0; // that many samples of this run
            for (; fading < m && sizeFade < 1.0f; ++fading)
            {
                fades[fading] = sizeFade;
                sizeFade = std::min (1.0f, sizeFade + fadeStep);
            }
            auto blend = [&] (const float* old, float* now)
            {
                for (int i = 0; i < fading; ++i)
                    now[i] = old[i] + fades[i] * (now[i] - old[i]);
            };

            // Echo In: repeats that go into the reverb, and are heard a little on their own.
            float echoOut[2][runRoom];
            for (int ch = 0; ch < 2; ++ch)
                std::copy_n (in[ch], m, x[ch]);
            if (echoing)
                for (int i = 0; i < m; ++i)
                {
                    if (echoFade >= 1.0f && std::abs (echoWanted - echoTime) > 1.0f)
                    {
                        echoOld = echoTime; // a new time fades in, so the repeats keep their pitch
                        echoTime = echoWanted;
                        echoFade = 0.0f;
                    }
                    const float a = echoAmt.next (echoTo);
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        float e = echo.read (ch, echoTime);
                        if (echoFade < 1.0f)
                        {
                            const float old = echo.read (ch, echoOld);
                            e = old + echoFade * (e - old);
                        }
                        e = echoTone[(size_t) ch].lowPass (e, 0);
                        echo.push (ch, (frz ? 0.0f : in[ch][i]) + echoFb * e);
                        echoOut[ch][i] = a * e;
                        x[ch][i] += echoOut[ch][i];
                    }
                    echo.advance();
                    echoFade = std::min (1.0f, echoFade + echoFadeStep);
                }
            if (frz)
                for (auto& side : x)
                    std::fill_n (side, m, 0.0f);

            // Pre-delay.
            if (preFade >= 1.0f && std::abs (preWanted - preTime) <= 0.01f)
            {
                for (int ch = 0; ch < 2; ++ch)
                {
                    pre.push (ch, x[ch], m);
                    pre.read (ch, preTime, x[ch], m);
                }
                pre.advance (m);
            }
            else
                for (int i = 0; i < m; ++i)
                {
                    if (preFade >= 1.0f && std::abs (preWanted - preTime) > 0.01f)
                    {
                        preOld = preTime; // a new pre-delay fades in, without clicks or a change of pitch
                        preTime = preWanted;
                        preFade = 0.0f;
                    }
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        pre.push (ch, x[ch][i]);
                        x[ch][i] = pre.read (ch, preTime);
                        if (preFade < 1.0f)
                        {
                            const float old = pre.read (ch, preOld);
                            x[ch][i] = old + preFade * (x[ch][i] - old);
                        }
                    }
                    pre.advance();
                    preFade = std::min (1.0f, preFade + preFadeStep);
                }

            float oldNow[runRoom];
            const bool reflecting = erNow.active (erTo);
            if (inOld)
            {
                diffNow.next (diffTo); // once for a run, so its steps are small
                float taken[2][runRoom];
                oldHall.takeIn (x, taken, m);
                for (int i = 0; i < m; ++i)
                {
                    oldNow[i] = oldAmt.next (oldTo);
                    for (int ch = 0; ch < 2; ++ch)
                        x[ch][i] += oldNow[i] * (taken[ch][i] - x[ch][i]);
                }
            }

            // Early reflections (tapped delay, stereo-decorrelated by tap parity).
            float erOut[2][runRoom] {}, now[runRoom], old[runRoom];
            for (int ch = 0; ch < 2; ++ch)
                er.push (ch, x[ch], m);
            if (reflecting)
                for (int t = 0; t < numTaps; ++t)
                {
                    const float d = erTime[(size_t) t];
                    const int ch = t & 1;
                    er.read (ch, d * scales[1] * (float) sr, now, m);
                    if (fading > 0)
                    {
                        er.read (ch, d * scales[0] * (float) sr, old, fading);
                        blend (old, now);
                    }
                    for (int i = 0; i < m; i += 4)
                        (Four::load (erOut[ch] + i) + erGain[(size_t) t] * Four::load (now + i)).store (erOut[ch] + i);
                }
            er.advance (m);

            // Shimmer: a pitched copy joins what goes into the tail, and climbs a second step.
            if (shimmering)
                for (int i = 0; i < m; ++i)
                {
                    const float a = shimmerAmt.next (shimmerTo);
                    const float keep = 1.0f / std::sqrt (1.0f + shimmerGain * shimmerGain * a * a); // same tail level
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        auto& h = heads[(size_t) ch];
                        h.step (speed, grain[(size_t) ch]);
                        float v = h.read (shiftLine, ch, dsp::PitchHeads::swing (speed, grain[(size_t) ch]) + 0.006f * (float) sr);
                        v = shiftTone[(size_t) ch].lowPass (v, 0);
                        v = shiftTone[(size_t) ch].lowPass (v, 1);
                        v -= shiftLow.lowPass (v, ch);
                        shiftLine.push (ch, x[ch][i] + 0.4f * v);
                        x[ch][i] = keep * (x[ch][i] + shimmerGain * a * v);
                    }
                    shiftLine.advance();
                }

            // Bloom: long all-passes spread the attack over most of a second.
            float bloomNow[runRoom];
            if (blooming)
            {
                float straight[runRoom], smeared[runRoom];
                for (int i = 0; i < m; ++i)
                {
                    bloomNow[i] = bloomAmt.next (bloomTo);
                    const bool same = i > 0 && juce::exactlyEqual (bloomNow[i], bloomNow[i - 1]);
                    straight[i] = same ? straight[i - 1] : std::cos (halfPi * bloomNow[i]);
                    smeared[i] = same ? smeared[i - 1] : std::sin (halfPi * bloomNow[i]);
                }
                for (int ch = 0; ch < 2; ++ch)
                {
                    std::copy_n (x[ch], m, now);
                    bloomer.process (now, m, ch, 0.62f);
                    for (int i = 0; i < m; ++i)
                        x[ch][i] = straight[i] * x[ch][i] + smeared[i] * now[i];
                }
                bloomer.advance (m);
            }

            // Input diffusion: Schroeder allpasses.
            for (int k = 0; k < numDiff; ++k)
            {
                auto& line = diffusers[(size_t) k];
                for (int ch = 0; ch < 2; ++ch)
                {
                    line.read (ch, diffTime[1][k][ch], now, m);
                    if (fading > 0)
                    {
                        line.read (ch, diffTime[0][k][ch], old, fading);
                        blend (old, now);
                    }
                    const float diffG = diffNow.now;
                    float in4[runRoom];
                    for (int i = 0; i < m; i += 4)
                    {
                        const Four delayed = Four::load (now + i), v = Four::load (x[ch] + i) + diffG * delayed;
                        v.store (in4 + i);
                        (delayed - diffG * v).store (x[ch] + i);
                    }
                    line.push (ch, in4, m);
                }
                line.advance (m);
            }

            float late[2][runRoom];
            if (! inOld)
                network (x, late, m, len, modSamples, fades, fading, frz);
            else
            {
                float oldLate[2][runRoom];
                if (modern)
                {
                    // Each takes in the sound as gradually as it is heard: a sound that starts in the middle would click on every trip.
                    float share[2][runRoom];
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < m; ++i)
                        {
                            share[ch][i] = (1.0f - oldNow[i]) * x[ch][i];
                            x[ch][i] *= oldNow[i];
                        }
                    network (share, late, m, len, modSamples, fades, fading, frz);
                    oldHall.process (x, oldLate, m, fades, fading);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < m; ++i)
                            x[ch][i] += share[ch][i]; // for a gated or reversed tail
                }
                else
                    oldHall.process (x, oldLate, m, fades, fading);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < m; ++i)
                        late[ch][i] = modern ? late[ch][i] + oldNow[i] * (oldLate[ch][i] - late[ch][i]) : oldLate[ch][i];
            }

            if (shaping) // a gated or reversed tail takes the place of the natural one
            {
                float shapedOut[2][runRoom];
                shaped.process ({ x[0], x[1] }, { shapedOut[0], shapedOut[1] }, m);
                for (int i = 0; i < m; ++i)
                {
                    const float a = shapeAmt.next (shapeTo);
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        late[ch][i] += a * (shapedGain * shapedOut[ch][i] - late[ch][i]);
                        erOut[ch][i] *= 1.0f - a;
                    }
                }
            }
            if (blooming)
                for (auto& side : erOut)
                    for (int i = 0; i < m; ++i)
                        side[i] *= 1.0f - bloomNow[i]; // the first reflections would give the attack away

            float* out[2] { b.getWritePointer (0) + start, b.getWritePointer (nch - 1) + start };
            dsp::Svf::Both low (lowCutF.section (0)), high (highCutF.section (0));
            for (int i = 0; i < m; ++i)
            {
                const float erMix = inOld ? erNow.next (erTo) : erTo, lateMix = inOld ? lateNow.next (lateTo) : lateTo;
                const Four wet = high.process (low.process (Four (erOut[0][i], erOut[1][i]) * erMix + Four (late[0][i], late[1][i]) * 0.35f * lateMix));
                float wetL, wetR;
                wet.store (wetL, wetR);
                if (echoing)
                {
                    wetL += echoDirect * echoOut[0][i];
                    wetR += echoDirect * echoOut[1][i];
                }
                const float inL = in[0][i], inR = in[1][i];
                const float mid = 0.5f * (wetL + wetR), side = 0.5f * (wetL - wetR) * wid;
                float duckIn = external ? 0.0f : std::max (std::abs (inL), std::abs (inR));
                if (keyCh > 0)
                {
                    duckIn = std::abs (c.sidechain->getReadPointer (0)[start + i]);
                    if (keyCh > 1)
                        duckIn = std::max (duckIn, std::abs (c.sidechain->getReadPointer (1)[start + i]));
                }
                const float dk = duckEnv.process (duckIn, 0);
                const float g = duckAmt > 0.0f ? lvl * (1.0f - duckAmt * juce::jlimit (0.0f, 1.0f, (dsp::gainToDb (dk) + 40.0f) / 34.0f)) : lvl;

                out[0][i] = inL * dryGain + (mid + side) * g;
                if (nch > 1)
                    out[1][i] = inR * dryGain + (mid - side) * g;
            }
        }
        rtShown.store (rt60);
        shapeShown.store (pi (tail));
        lengthShown.store (p (tailLength));
        const float repeats = echoTo > 0.0f ? 1.0f + 6.9f / -std::log (std::max (0.01f, echoFb)) : 0.0f;
        extraTail.store (repeats * echoTime / (float) sr + (blooming ? 1.5f : 0.0f) + (shaping ? p (tailLength) * 0.001f : 0.0f));
    }

    /** The eight lines go on swaying, and the heads of Shimmer turning. */
    void rest (const ProcessContext& c) noexcept override
    {
        const int n = c.main.getNumSamples();
        for (int first = 0; first < numLines; first += 4)
        {
            const Four step = Four::load (swayStep.data() + first);
            Four phase = Four::load (sway.data() + first);
            for (int i = 0; i < n; ++i)
                phase = dsp::turned (phase, step);
            phase.store (sway.data() + first);
        }
        if (wasOld)
            oldHall.rest (n);
        if (wasShimmering)
            for (size_t ch = 0; ch < 2; ++ch)
                heads[ch].rest (shimmerGrains()[ch], n);
    }

    bool usesSidechain() const override { return true; }
    bool usesControl (int control) const noexcept override { return control != oldGrain || pi (mode) == hall1978; }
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
    using Four = dsp::Four;
    static constexpr int numDiff = 4, numTaps = 18;
    static constexpr int longestRun = dsp::longestRun, runRoom = longestRun + 4; // they are filled in fours
    std::array<float, 2> shimmerGrains() const noexcept { return { 0.120f * (float) sr, 0.137f * (float) sr }; }

    /** The feedback delay network for `m` samples: read the eight lines, damp them, mix them (Householder)
        and write them back with the input. Four lines go through the same filters at a time. */
    void network (const float (&in)[2][runRoom], float (&late)[2][runRoom], int m, const float (&len)[2][numLines],
                  float modSamples, const float* fades, int fading, bool frozen) noexcept
    {
        float out[numLines][runRoom];
        for (int first = 0; first < numLines; first += 4)
        {
            auto four = [first] (const float* all) { return Four::load (all + first); };
            const Four length = four (len[1]), lengthWas = four (len[0]), step = four (swayStep.data());
            const Four low = four (gLow[1].data()), lowWas = four (gLow[0].data());
            const Four high = four (gHigh[1].data()), highWas = four (gHigh[0].data());
            const Four bassG = bassSplit, dampG = damp;
            Four phase = four (sway.data()), bass = four (bassState.data()), damped = four (dampState.data());
            Four now[runRoom];
            for (int i = 0; i < m; ++i)
            {
                const Four mod = modSamples * dsp::sineOfTurns (phase);
                phase = dsp::turned (phase, step);
                Four v = lines.readChannels (first, length + mod, i), l = low, h = high;
                if (i < fading)
                {
                    const Four was = lines.readChannels (first, lengthWas + mod, i), fade = fades[i];
                    v = was + fade * (v - was);
                    l = lowWas + fade * (low - lowWas);
                    h = highWas + fade * (high - highWas);
                }
                const Four lowPart = dsp::OnePole::lowPass (v, bass, bassG);
                now[i] = dsp::OnePole::lowPass (lowPart * l + (v - lowPart) * h, damped, dampG);
            }
            phase.store (sway.data() + first);
            bass.store (bassState.data() + first);
            damped.store (dampState.data() + first);
            for (int i = 0; i < m; i += 4)
            {
                transpose (now[i], now[i + 1], now[i + 2], now[i + 3]);
                for (int k = 0; k < 4; ++k)
                    now[i + k].store (out[first + k] + i);
            }
        }

        for (int i = 0; i < m; i += 4)
        {
            Four v[numLines], sum, left, right;
            for (int k = 0; k < numLines; ++k)
            {
                v[k] = Four::load (out[k] + i);
                sum += v[k];
                left += (k % 4) < 2 ? v[k] : -v[k]; // output taps with alternating signs per side
                right += (k % 4) == 0 || (k % 4) == 3 ? v[k] : -v[k];
            }
            const Four h = 2.0f / numLines * sum;
            const Four feed[2] { frozen ? Four (0.0f) : Four::load (in[0] + i) * 0.5f, frozen ? Four (0.0f) : Four::load (in[1] + i) * 0.5f };
            for (int k = 0; k < numLines; ++k)
                (v[k] - h + feed[k & 1]).store (out[k] + i);
            left.store (late[0] + i);
            right.store (late[1] + i);
        }
        for (int k = 0; k < numLines; ++k)
            lines.push (k, out[k], m);
        lines.advance (m);
    }

    double sr = 44100.0;
    dsp::DelayLine pre, er;
    std::array<dsp::DelayLine, numDiff> diffusers;
    dsp::DelayLine lines;
    float damp = 0.5f, bassSplit = 0.5f;
    std::array<float, numLines> dampState {}, bassState {}, sway {}, swayStep {};
    std::array<std::array<float, numLines>, 2> gHigh {}, gLow {};
    std::array<float, 4> decaySet {}; // what they were worked out for
    static constexpr float sizeFadeSeconds = 0.08f;
    float scaleNow = 0.0f, scaleNext = 0.0f, sizeFade = 1.0f;
    std::array<float, numTaps> erTime {}, erGain {};
    dsp::CutFilter lowCutF, highCutF;
    dsp::EnvelopeFollower duckEnv;
    std::atomic<float> rtShown { 2.0f };

    void clearLines() noexcept
    {
        lines.clear();
        dampState = {};
        bassState = {};
    }

    // After v1.3.0
    static constexpr float usualBassBelow = 250.0f; // where it was fixed before
    dsp::OldHall oldHall;
    dsp::Glide oldAmt, diffNow, erNow, lateNow;
    bool wasOld = false, wasModern = false;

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
