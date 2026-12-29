#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"
#include "dsp/EchoMachine.h"
#include "dsp/Space.h"

namespace afax
{

/** Kaikuu — stereo delay with tempo sync, ping-pong, ducking, and digital / tape / BBD
    characters in the feedback loop.

    The echoes keep the pitch of the input. When the delay time changes (the Time knob, a new
    note value or a tempo change) the old echo crossfades into the new one over 50 ms instead
    of gliding, which would bend the pitch. Repitch brings back the tape-machine glide, and
    Modulation (off by default) adds wow and flutter, for when a bend is wanted.

    v0.6.0 adds, all off by default: Smear, a resonant filter and an octave or fifth inside the
    loop (so they build up with every repeat), reversed echoes, and rhythmic Patterns. Nothing
    in the loop ever adds gain, so Feedback alone decides how long the echo lives.

    The last two modes (D130) are machines with several heads and one motor, dsp::EchoMachine. */
class Diilei final : public EffectBase
{
public:
    Diilei() : EffectBase (EffectId::diilei) {}

    enum P { sync, note, feedback, level, tone, duck, mode,
             timeMs, pingPong, lowCut, modulation, drive, spread, width, freeze, killDry, repitch,
             scSource,                                                               // v0.5.0
             smear, reverse, filterType, filterFreq, filterReso, pitch, pitchAmt, pattern, // v0.6.0
             heads, motor, // after v1.3.0
             numParams };

    static constexpr int firstMachine = 3, drumEcho = 4; // in the Mode list

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        const juce::String mainRow, repeatRow ("Repeats"), timeRow ("Time"), filterRow ("Filter"), stereoRow ("Stereo"), outRow ("Output");
        addBool (g, "sync", "Sync", true, true);
        addChoice (g, "note", "Note", noteDivisionNames(), 7, true); // 1/8 dotted
        addFloat (g, "feedback", "Feedback", 0.0f, 110.0f, 35.0f, Unit::percent, true);
        addFloat (g, "level", "Echo Level", 0.0f, 100.0f, 50.0f, Unit::percent, true);
        addFloat (g, "tone", "Tone", 500.0f, 20000.0f, 7000.0f, Unit::Hz, true, 4000.0f);
        addFloat (g, "duck", "Duck", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addChoice (g, "mode", "Mode", { "Digital", "Tape", "BBD", "Three-Head Tape", "Drum Echo" }, 1, true, firstMachine);
        setGroup (timeRow);
        addFloat (g, "time", "Time", 1.0f, 2000.0f, 375.0f, Unit::ms, false, 300.0f);
        setGroup (stereoRow);
        addBool (g, "pingpong", "Ping-Pong", false, false);
        setGroup (filterRow);
        addFloat (g, "lowcut", "Low Cut", 20.0f, 2000.0f, 120.0f, Unit::Hz, false, 200.0f);
        setGroup (repeatRow);
        addFloat (g, "mod", "Modulation", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addFloat (g, "drive", "Saturation", 0.0f, 100.0f, 20.0f, Unit::percent, false);
        setGroup (stereoRow);
        addFloat (g, "spread", "L/R Offset", 0.0f, 50.0f, 0.0f, Unit::percent, false);
        addFloat (g, "width", "Width", 0.0f, 100.0f, 100.0f, Unit::percent, false);
        setGroup (outRow);
        addBool (g, "freeze", "Freeze", false, false);
        addBool (g, "killdry", "Kill Dry", false, false);
        setGroup (timeRow);
        addBool (g, "repitch", "Repitch", false, false); // glide to a new time like tape, bending the pitch
        // v0.5.0 (appended): Duck listens to the sidechain (key) input when External.
        setGroup (outRow);
        addChoice (g, "scsource", "Duck Source", { "Internal", "External" }, 0, false);

        // v0.6.0 (appended).
        setVersionHint (2);
        setGroup (mainRow);
        addFloat (g, "smear", "Smear", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        setGroup (timeRow);
        addBool (g, "reverse", "Reverse", false, false);
        setGroup (filterRow);
        addChoice (g, "filter", "Echo Filter", { "Off", "Low-Pass", "Band-Pass", "High-Pass" }, 0, false);
        addFloat (g, "filterfreq", "Filter Freq", 80.0f, 12000.0f, 1000.0f, Unit::Hz, false, 1000.0f);
        addFloat (g, "filterreso", "Resonance", 0.0f, 100.0f, 40.0f, Unit::percent, false);
        setGroup (repeatRow);
        addChoice (g, "pitch", "Echo Pitch", { "Off", "Octave Up", "Fifth Up", "Octave Down" }, 0, false);
        addFloat (g, "pitchamt", "Pitch Amount", 0.0f, 100.0f, 50.0f, Unit::percent, false);
        setGroup (timeRow);
        addChoice (g, "pattern", "Pattern", { "Off", "Gallop", "Triplets", "Dotted Pair", "Rising", "Bouncing Ball", "Scatter" }, 0, false);

        // After v1.3.0 (appended).
        setVersionHint (8);
        addChoice (g, "heads", "Heads", { "All", "1", "2", "3", "4", "1+2", "1+3", "1+4", "2+3", "2+4", "3+4", "1+2+3", "1+2+4", "1+3+4", "2+3+4" }, 0, false);
        addFloat (g, "motor", "Motor", 20.0f, 4000.0f, 400.0f, Unit::ms, false, 500.0f);
        orderUiGroups ({ mainRow, timeRow, repeatRow, filterRow, stereoRow, outRow });
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        line.setMaxSamples ((int) std::ceil (sr * 4.2), 2); // 4 s plus modulation headroom
        curDelay = -1.0f;
        fadePos = 1.0f;
        blur.prepare (sr, { 13.1f, 23.9f, 37.3f, 53.9f });
        for (auto* a : { &smearAmt, &reverseAmt, &filterAmt, &pitchMix })
            a->prepare (sr, 15.0f);
        smearAmt.prepare (sr, 30.0f);
        freqGlide.prepare (sr / filterEvery, 20.0f);
        resoGlide.prepare (sr / filterEvery, 20.0f);
        pitchHeads.jitterSamples = 0.002f * (float) sr;
        machine.prepare (sr, 4.2f);
        machineMix.prepare (sr, 15.0f);
    }

    void release() override { line.release(); blur.release(); machine.release(); }

    void reset() override
    {
        line.clear();
        lp.reset(); hp.reset(); sat.reset(); wear.reset(); duckEnv.reset();
        swings.reset ({ 0.0f, 0.3f });
        fb = {};
        curDelay = -1.0f;
        fadePos = 1.0f;

        blur.clear();
        pitchHeads.reset();
        machine.reset();
        loopFilter.reset();
        plainFilter.reset();
        reversePos = 0;
        reverseLen = 0;
        wetGuard = 1.0f;
        patternNow = patternOld = 0;
        fresh = true;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());

        const float ms = echoMs (c.bpm), targetDelay = echoSamples (ms);
        if (curDelay < 0.0f)
            curDelay = targetDelay;

        const int m = pi (mode);
        const float fbAmt = p (feedback) / 100.0f;
        const bool frz = pb (freeze);
        const float toneHz = m == 2 ? std::min (p (tone), 4500.0f) : p (tone);
        lp.setup (false, sr, toneHz, 2);
        hp.setup (true, sr, p (lowCut), 2);
        wear.setCutoff (sr, 12000.0f); // tape and bucket brigades lose a little treble on every pass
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

        // v0.6.0 stages. Each one costs nothing while it is off.
        const float smearTo = p (smear) / 100.0f, reverseTo = pb (reverse) ? 1.0f : 0.0f;
        const float filterTo = pi (filterType) > 0 ? 1.0f : 0.0f, pitchTo = pi (pitch) > 0 ? p (pitchAmt) / 100.0f : 0.0f;
        const int patternTo = m >= firstMachine ? 0 : juce::jlimit (0, (int) patterns.size() - 1, pi (pattern)); // the heads are the rhythm of a machine
        const float machineTo = m >= firstMachine ? 1.0f : 0.0f;
        if (fresh)
        {
            machineMix.snap (machineTo);
            smearAmt.snap (smearTo); reverseAmt.snap (reverseTo); filterAmt.snap (filterTo); pitchMix.snap (pitchTo);
            freqGlide.snap (p (filterFreq)); resoGlide.snap (p (filterReso));
            patternNow = patternOld = patternTo;
            fresh = false;
        }
        const bool smearing = smearAmt.active (smearTo), reversing = reverseAmt.active (reverseTo);
        const bool filtering = filterAmt.active (filterTo), pitching = pitchMix.active (pitchTo);
        const bool machining = machineMix.active (machineTo);
        if (machining)
        {
            if (m >= firstMachine)
                isDrum = m == drumEcho;
            const auto to = machineSettings (targetDelay);
            if (machineOn.starts (true) || ! machine.hasStarted())
                machine.start (to);
            else
                machine.set (to);
        }
        else
            machineOn.changes (0);
        // What was left in a part when it was last on must not come back (D102).
        if (smearOn.starts (smearing))
            blur.clear();
        if (filterOn.starts (filtering))
        {
            loopFilter.reset();
            plainFilter.reset();
        }
        if (inputOn.starts (! frz))
        {
            lp.reset(); hp.reset(); sat.reset();
        }
        if (plainOn.starts (machineTo < 1.0f || machineMix.now < 1.0f))
            sat.reset();
        if (wearOn.starts (! frz && m != 0 && m < firstMachine))
            wear.reset();
        if (pi (pitch) > 0)
            speed = dsp::pitchChoiceSpeed (pi (pitch));
        if (pi (filterType) > 0)
            shownFilter = pi (filterType);
        const bool guarded = fbAmt > 0.95f, oldLoop = isFromBeforeV1();
        const float guardBack = 1.0f - dsp::msToCoeff (150.0f, sr);

        const Four swingSteps = stepOfSwings();
        dsp::CutFilter::Both top (lp), bottom (hp);
        dsp::OnePole::Both worn (wear);
        for (int i = 0; i < n; ++i)
        {
            if (glideMode)
            {
                curDelay += glide * (targetDelay - curDelay); // bends the pitch while it moves
                fadePos = 1.0f;
            }
            else if (fadePos >= 1.0f && (std::abs (targetDelay - curDelay) > 1.0f || patternNow != patternTo))
            {
                patternOld = patternNow;
                patternNow = patternTo;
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
            const float duckGain = duckAmt > 0.0f ? 1.0f - duckAmt * juce::jlimit (0.0f, 1.0f, (dsp::gainToDb (d) + 40.0f) / 34.0f) : 1.0f;

            // Wow (slow) and flutter (fast) for tape/BBD; tiny drift for digital.
            // Depth at 100 %: wow ±1.5 ms, flutter ±0.15 ms, about ±18 cents on each pass.
            float modS = 0.0f;
            if (modAmt > 0.0f)
            {
                float wow, flutter;
                swings.process (swingSteps, 0.0f).store (wow, flutter);
                modS = modAmt * (0.0015f * (float) sr * wow + 0.00015f * (float) sr * flutter);
            }
            else
                swings.advance (swingSteps);

            float wet[2] {};
            float byMachine = 0.0f, lift = 1.0f;
            if (machining)
            {
                byMachine = machineMix.next (machineTo);
                machine.step();
                lift = 1.0f + byMachine * (machine.getLift() - 1.0f);
            }
            for (int ch = 0; ch < 2 && byMachine < 1.0f; ++ch)
            {
                const float scale = ch == 1 ? 1.0f + spr : 1.0f, wobble = modS * (ch == 1 ? -1.0f : 1.0f);
                wet[ch] = line.read (ch, curDelay * scale + wobble);
                if (fading)
                    wet[ch] = wet[ch] * fadeIn + line.read (ch, prevDelay * scale + wobble) * (1.0f - fadeIn);
            }
            if (glideMode)
                patternNow = patternOld = patternTo;

            float held[2] { wet[0], wet[1] }; // Freeze loops this, untouched by the stages below
            if (machining)
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float scale = ch == 1 ? 1.0f + spr : 1.0f;
                    held[ch] += byMachine * ((frz ? machine.playLast (line, ch, scale) : 0.0f) - held[ch]);
                    wet[ch] += byMachine * (machine.play (line, ch, scale) - wet[ch]);
                }
            if (pitching)
            {
                const float grain = grainNow();
                pitchHeads.step (speed, std::max (shortestGrain, grain));
                const float a = pitchMix.next (pitchTo);
                const float shortest = dsp::PitchHeads::swing (speed, grain) + pitchHeads.jitterSamples + 2.0f, base = std::max (curDelay, shortest);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float scale = ch == 1 ? 1.0f + spr : 1.0f;
                    float shifted = byMachine < 1.0f ? pitchHeads.read (line, ch, base * scale) : 0.0f;
                    if (machining)
                        shifted += byMachine * (machine.play (line, ch, scale, pitchHeads, shortest) - shifted);
                    wet[ch] += a * (shifted - wet[ch]);
                }
            }
            if (reversing)
            {
                // One echo length at a time, played backwards; the edges fade so chunks join softly.
                const float a = reverseAmt.next (reverseTo);
                if (++reversePos >= reverseLen)
                {
                    float len = curDelay;
                    while (len * (1.0f + (pitching ? std::max (1.0f, speed) : 1.0f)) > 4.1f * (float) sr)
                        len *= 0.5f; // the longest notes don't fit, so they turn over twice as often
                    reverseLen = std::max (64, (int) len);
                    reversePos = 0;
                }
                const float edge = std::min (0.012f * (float) sr, 0.25f * (float) reverseLen);
                const float in = std::min ({ 1.0f, (float) reversePos / edge, (float) (reverseLen - reversePos) / edge });
                const float window = in * in * (3.0f - 2.0f * in);
                const float pm = pitching ? pitchMix.now : 0.0f;
                for (int ch = 0; ch < 2; ++ch)
                {
                    float r = line.read (ch, 2.0f * (float) reversePos + 1.0f);
                    if (pitching)
                        r += pm * (line.read (ch, (1.0f + speed) * (float) reversePos + 1.0f) - r);
                    wet[ch] += a * (window * r - wet[ch]);
                }
                lift += a * (1.0f - lift); // backwards, a whole turn plays at once
            }
            if (smearing)
            {
                const float a = smearAmt.next (smearTo);
                for (int ch = 0; ch < 2; ++ch)
                    wet[ch] += a * (blur.process (wet[ch], ch, 0.6f) - wet[ch]);
                blur.advance();
            }
            float ring = 1.0f;
            float back[2] { wet[0], wet[1] }; // what goes round again
            if (filtering)
            {
                if (--filterWait <= 0)
                {
                    filterWait = filterEvery;
                    const float q = 0.707f * std::pow (17.0f, resoGlide.next (p (filterReso)) / 100.0f); // up to 12
                    loopFilter.setup (shownFilter == 1 ? dsp::Svf::Type::lowPass : shownFilter == 2 ? dsp::Svf::Type::bandPass
                                                                                                    : dsp::Svf::Type::highPass,
                                      sr, freqGlide.next (p (filterFreq)), q);
                    // Low-pass and high-pass go round without their peak, a little further open so that the
                    // tone Resonance picks out lasts as long as the rest. So Resonance neither turns the
                    // echoes down nor starts a howl. Until v1.0.0 the whole filter went round, turned down
                    // until its peak sat at 0 dB, and a high Resonance ended the echo at any Feedback.
                    if (const bool was = std::exchange (plainLoop, ! oldLoop && shownFilter != 2); plainLoop && ! was)
                        plainFilter.reset();
                    if (plainLoop)
                        plainFilter.setup (shownFilter == 1 ? dsp::Svf::Type::lowPass : dsp::Svf::Type::highPass, sr,
                                           shownFilter == 1 ? std::min (0.45f * (float) sr, 1.6f * freqGlide.now) : freqGlide.now / 1.6f, 0.707f);
                    peak = shownFilter == 2 ? 1.0f : std::max (1.0f, q / std::sqrt (std::max (0.01f, 1.0f - 0.25f / (q * q))));
                }
                const float a = filterAmt.next (filterTo);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float x = wet[ch];
                    wet[ch] += a * (loopFilter.process (x, ch) / peak - x);
                    back[ch] = plainLoop ? x + a * (plainFilter.process (x, ch) - x) : wet[ch];
                }
                ring = 1.0f + a * (std::pow (peak, 0.7f) - 1.0f); // what you hear gets most of it back
            }

            const float again = frz ? 1.0f : machining ? fbAmt + byMachine * (machine.getLoopGain() - fbAmt) : fbAmt;
            float send[2];
            if (pp)
            {
                const float monoIn = frz ? 0.0f : 0.5f * (inL + inR);
                send[0] = monoIn + again * fb[1];
                send[1] = again * fb[0];
            }
            else
            {
                send[0] = (frz ? 0.0f : inL) + again * fb[0];
                send[1] = (frz ? 0.0f : inR) + again * fb[1];
            }

            if (! frz)
            {
                Four s = bottom.process (top.process ({ send[0], send[1] }));
                const Four clean = s;
                if (byMachine < 1.0f)
                {
                    s = sat.process (s * drv) / drv; // keeps runaway feedback musical
                    if (m != 0 && m < firstMachine)
                        s = worn.lowPass (s);
                }
                if (machining)
                    s += byMachine * (machine.record (clean) - s);
                s.store (send[0], send[1]);
                if (m == 2)
                    for (float& x : send)
                        x += 0.0004f * noiseGen.next();
            }
            for (int ch = 0; ch < 2; ++ch)
            {
                line.push (ch, send[ch]);
                fb[(size_t) ch] = frz ? held[ch] : back[ch];
            }
            line.advance();

            for (float& w : wet)
                w *= ring;
            if (machining)
                for (int ch = 0; ch < 2; ++ch)
                    wet[ch] += byMachine * (lift * machine.colour (wet[ch], ch) - wet[ch]);
            if (patternNow != 0 || (fading && patternOld != 0))
                addPattern (wet, fading, fadeIn, 1.0f + spr);

            // Width on the echoes only.
            const float mid = 0.5f * (wet[0] + wet[1]), side = 0.5f * (wet[0] - wet[1]) * wid;
            float outL = (mid + side) * lvl * duckGain, outR = (mid - side) * lvl * duckGain;
            if (guarded)
            {
                // Runaway echoes may fill the room up to full scale, never past it.
                wetGuard += guardBack * (1.0f - wetGuard);
                for (const auto& [dry, w] : { std::pair { inL * dryGain, outL }, std::pair { inR * dryGain, outR } })
                    if (std::abs (dry) + std::abs (w) * wetGuard > 0.98f && std::abs (w) > 1.0e-6f)
                        wetGuard = std::max (0.0f, 0.98f - std::abs (dry)) / std::abs (w);
                outL *= wetGuard;
                outR *= wetGuard;
            }
            b.getWritePointer (0)[i] = inL * dryGain + outL;
            if (nch > 1)
                b.getWritePointer (1)[i] = inR * dryGain + outR;
        }
        delayMs.store (m >= firstMachine ? machine.getDelay() * 1000.0f / (float) sr : ms); // the motor may still be on its way
    }

    /** Wow and flutter, the motor, the heads of Echo Pitch and the turns of Reverse go on. */
    void rest (const ProcessContext& c) noexcept override
    {
        const int n = c.main.getNumSamples();
        swings.advance (stepOfSwings(), n);
        if (pitchMix.now > 0.0f)
            pitchHeads.rest (std::max (shortestGrain, grainNow()), n);
        if (reverseAmt.now > 0.0f)
            reversePos = (reversePos + n) % reverseLen;
        if (machineMix.now > 0.0f && machine.hasStarted())
        {
            machine.set (machineSettings (echoSamples (echoMs (c.bpm)))); // the tempo may change in a pause
            machine.rest (n);
        }
        filterWait = dsp::countedDown (filterWait, n, filterEvery);
    }

    bool usesSidechain() const override { return true; }
    bool changedInV1() const noexcept override { return true; }
    double getTailSeconds() const override { return 10.0; }
    /** At Level 0 % nobody hears whether the echoes still go round. */
    bool canRest() const noexcept override { return p (level) > 0.0f; }
    juce::String getStatusText() const override { return juce::String (juce::roundToInt (delayMs.load())) + " ms"; }

    struct Tap { float at, gain, pan; }; // fraction of the echo time, level, -1 left to +1 right
    struct Pattern { int count; float mainGain; std::array<Tap, 5> taps; };
    static constexpr std::array<Pattern, 7> patterns { {
        { 0, 1.0f, {} },
        { 2, 0.9f, { { { 0.5f, 0.75f, -0.5f }, { 0.75f, 0.65f, 0.5f } } } },                                    // Gallop
        { 2, 0.9f, { { { 1.0f / 3, 0.7f, -0.7f }, { 2.0f / 3, 0.8f, 0.7f } } } },                               // Triplets
        { 1, 0.9f, { { { 0.75f, 0.9f, 0.0f } } } },                                                             // Dotted Pair
        { 3, 1.0f, { { { 0.25f, 0.25f, -0.8f }, { 0.5f, 0.45f, 0.8f }, { 0.75f, 0.7f, -0.4f } } } },            // Rising
        { 4, 0.35f, { { { 0.4f, 1.0f, 0.0f }, { 0.68f, 0.75f, -0.4f }, { 0.84f, 0.55f, 0.4f }, { 0.94f, 0.42f, -0.2f } } } }, // Bouncing Ball
        { 5, 0.6f, { { { 0.13f, 0.5f, 0.9f }, { 0.29f, 0.6f, -0.9f }, { 0.47f, 0.5f, 0.5f }, { 0.62f, 0.65f, -0.6f }, { 0.83f, 0.5f, 1.0f } } } }, // Scatter
    } };

    /** Scales a pattern so that all its repeats together are as loud as the plain echo. */
    static float patternGain (const Pattern& pat) noexcept
    {
        float power = pat.mainGain * pat.mainGain;
        for (int t = 0; t < pat.count; ++t)
        {
            const auto& tap = pat.taps[(size_t) t];
            const float quiet = 1.0f - std::abs (tap.pan); // the channel it leans away from
            power += tap.gain * tap.gain * 0.5f * (1.0f + quiet * quiet);
        }
        return 1.0f / std::sqrt (power);
    }

private:
    using Four = dsp::Four;
    Four stepOfSwings() const noexcept { return { (float) (0.6f / sr), (float) (6.5f / sr) }; } // wow, flutter
    float echoMs (double bpm) const noexcept
    {
        const double beats = noteDivisionBeats (pi (note));
        return pb (sync) ? (float) (beats * 60000.0 / std::max (20.0, bpm)) : p (timeMs);
    }
    float echoSamples (float ms) const noexcept { return juce::jlimit (1.0f, (float) (sr * 4.0), ms * 0.001f * (float) sr); }
    dsp::EchoMachine::Settings machineSettings (float delay) const noexcept
    {
        return { .drum = isDrum, .heads = dsp::EchoMachine::headsFor (pi (heads), isDrum), .delay = delay, .motorMs = p (motor),
                 .wobble = p (modulation) / 100.0f, .drive = p (drive) / 100.0f, .feedback = p (feedback) / 100.0f };
    }
    float grainNow() const noexcept { return std::min (0.085f * (float) sr, 1.6f * curDelay); } // of Echo Pitch
    static constexpr float shortestGrain = 64.0f;

    double sr = 44100.0;
    dsp::DelayLine line;
    dsp::CutFilter lp, hp;
    dsp::Adaa<dsp::shapers::Tanh> sat;
    dsp::OnePole wear;
    dsp::EnvelopeFollower duckEnv;
    dsp::SineLfos swings; // wow and flutter
    dsp::Noise noiseGen;
    std::array<float, 2> fb {};
    float curDelay = -1.0f, prevDelay = 0.0f; // samples; prevDelay is the time being faded out
    float fadePos = 1.0f;                     // 0..1 through a crossfade, 1 when none is running
    std::atomic<float> delayMs { 0.0f };

    // v0.6.0
    /** Extra repeats between the main ones. Together they are as loud as the plain echo. */
    void addPattern (float (&wet)[2], bool fading, float fadeIn, float rightScale) const noexcept
    {
        const float plain[2] { wet[0], wet[1] };
        auto play = [&] (int which, float delay, float (&out)[2])
        {
            const auto& pat = patterns[(size_t) which];
            const float norm = patternGain (pat);
            for (int ch = 0; ch < 2; ++ch)
                out[ch] = norm * pat.mainGain * plain[ch];
            for (int t = 0; t < pat.count; ++t)
            {
                const auto& tap = pat.taps[(size_t) t];
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float side = 1.0f + (ch == 0 ? -tap.pan : tap.pan); // 0..2, one in the middle
                    out[ch] += norm * tap.gain * std::min (1.0f, side)
                               * line.read (ch, std::max (1.0f, delay * tap.at * (ch == 1 ? rightScale : 1.0f)));
                }
            }
        };
        float now[2];
        play (patternNow, curDelay, now);
        if (fading)
        {
            float old[2];
            play (patternOld, prevDelay, old);
            for (int ch = 0; ch < 2; ++ch)
                now[ch] = old[ch] + fadeIn * (now[ch] - old[ch]);
        }
        wet[0] = now[0];
        wet[1] = now[1];
    }

    static constexpr int filterEvery = 16;
    dsp::Smear blur;
    dsp::PitchHeads pitchHeads;
    dsp::EchoMachine machine;
    dsp::Svf loopFilter, plainFilter;
    dsp::Glide machineMix, smearAmt, reverseAmt, filterAmt, pitchMix, freqGlide, resoGlide;
    int reversePos = 0, reverseLen = 0, filterWait = 0, shownFilter = 1, patternNow = 0, patternOld = 0;
    float speed = 2.0f, peak = 1.0f, wetGuard = 1.0f;
    bool fresh = true, plainLoop = false, isDrum = false;
    dsp::Switch smearOn, filterOn, inputOn, wearOn, plainOn, machineOn;
};

} // namespace afax
