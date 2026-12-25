#pragma once

#include "EffectBase.h"
#include "dsp/Broken.h"
#include "dsp/DspCore.h"
#include <atomic>
#include <complex>

namespace afax
{

/** Suodatin: a creative filter. Two filters (A, and B tuned relative to A) in five routings,
    eighteen filter types in six characters, and three modulation sources on the cutoff: an
    envelope follower, an LFO and a step sequencer.

    The Poly, Ladder, Grit and State types cover the owner's TapparSAW synth filters; Comb, Vowel
    (the eight Finnish vowels) and the extra State shapes are ÄfÄX additions. Non-linear types run
    at twice the sample rate (two filter ticks per sample, averaged). Resonance is capped below
    self-oscillation, so the filter always rings out once the input stops.

    v0.7.0: Ring Mod multiplies the sound by a tone at Cutoff. Shift Up and Shift Down move every
    frequency by the same number of Hz (a twentieth of Cutoff, so 1 Hz to 1 kHz), and Resonance
    feeds the result back for spirals. Formant moves the vowels without changing which vowel it is,
    and Pattern offers ready-made step patterns. */
class Suodatin final : public EffectBase
{
public:
    Suodatin() : EffectBase (EffectId::suodatin) {}

    enum P
    {
        type, cutoff, resonance, drive, envAmount, lfoDepth, lfoRate,
        routing, balance, spread,
        typeB, offsetB, resonanceB,
        envAttack, envRelease, envSens, scSource,
        lfoShape, lfoSync, lfoNote, lfoStereo,
        seqAmount, seqSteps, seqNote, seqGlide, step1, step2, step3, step4, step5, step6, step7, step8,
        autoGain, // v0.5.0, appended
        formant, pattern, level, // v0.7.0
        numParams
    };

    enum Type
    {
        poly24, poly12, polyBp, poly24Hp, ladder24, ladder12, gritLp, gritHp,
        stateLp, stateBp, stateNotch, stateHp, statePeak, stateAllPass, combPlus, combMinus, vowel, gritBp,
        ringMod, shiftUp, shiftDown, // v0.7.0
        numTypes
    };

    enum Routing { single, serial, parallel, stereoSplit, midSide };
    enum Shape { sine, triangle, sawUp, sawDown, square, randomSteps, randomSmooth };

    static const juce::StringArray& typeNames()
    {
        static const juce::StringArray t { "Poly 24 LP", "Poly 12 LP", "Poly BP", "Poly 24 HP", "Ladder 24 LP", "Ladder 12 LP",
                                           "Grit LP", "Grit HP", "State LP", "State BP", "State Notch", "State HP", "State Peak",
                                           "State All-Pass", "Comb +", "Comb -", "Vowel", "Grit BP",
                                           "Ring Mod", "Shift Up", "Shift Down" };
        return t;
    }

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addChoice (g, "type", "Type", typeNames(), ladder24, true, ringMod);
        addFloat (g, "cutoff", "Cutoff", 20.0f, 20000.0f, 1200.0f, Unit::Hz, true, 1000.0f);
        addFloat (g, "resonance", "Resonance", 0.0f, 100.0f, 25.0f, Unit::percent, true);
        addFloat (g, "drive", "Drive", 0.0f, 100.0f, 10.0f, Unit::percent, true);
        addFloat (g, "envamount", "Envelope", -100.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "lfodepth", "LFO Depth", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "lforate", "LFO Rate", 0.02f, 20.0f, 1.0f, Unit::Hz, true, 1.0f);

        setGroup ("Routing");
        addChoice (g, "routing", "Routing", { "Single", "Serial", "Parallel", "Stereo (A left, B right)", "Mid/Side (A mid, B side)" }, single, false);
        addFloat (g, "balance", "A/B Balance", -100.0f, 100.0f, 0.0f, Unit::percent, false);
        addFloat (g, "spread", "Stereo Spread", -24.0f, 24.0f, 0.0f, Unit::semitones, false);

        setGroup ("Filter B");
        addChoice (g, "typeb", "B Type", typeNames(), stateBp, false, ringMod);
        addFloat (g, "offsetb", "B Offset", -48.0f, 48.0f, 12.0f, Unit::semitones, false);
        addFloat (g, "resonanceb", "B Resonance", 0.0f, 100.0f, 25.0f, Unit::percent, false);

        setGroup ("Envelope");
        addFloat (g, "envattack", "Attack", 0.1f, 500.0f, 5.0f, Unit::ms, false, 20.0f);
        addFloat (g, "envrelease", "Release", 5.0f, 2000.0f, 150.0f, Unit::ms, false, 150.0f);
        addFloat (g, "envsens", "Sensitivity", -24.0f, 24.0f, 0.0f, Unit::dB, false);
        addChoice (g, "scsource", "Sidechain", { "Internal", "External" }, 0, false);

        setGroup ("LFO");
        addChoice (g, "lfoshape", "Shape", { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random Steps", "Random Smooth" }, sine, false);
        addBool (g, "lfosync", "Sync", false, false);
        addChoice (g, "lfonote", "Note", noteDivisionNames(), 9, false); // 1/4
        addFloat (g, "lfostereo", "Stereo Phase", 0.0f, 180.0f, 0.0f, Unit::degrees, false);

        setGroup ("Sequencer");
        addFloat (g, "seqamount", "Amount", -100.0f, 100.0f, 0.0f, Unit::percent, false);
        addChoice (g, "seqsteps", "Steps", { "2", "3", "4", "5", "6", "7", "8" }, 6, false);
        addChoice (g, "seqnote", "Step Length", noteDivisionNames(), 3, false); // 1/16
        addFloat (g, "seqglide", "Glide", 0.0f, 100.0f, 10.0f, Unit::percent, false);
        const float usual[8] { 100.0f, 20.0f, 60.0f, 0.0f, 80.0f, 35.0f, 50.0f, 10.0f };
        for (int s = 0; s < 8; ++s)
            addFloat (g, "step" + juce::String (s + 1), "Step " + juce::String (s + 1), 0.0f, 100.0f, usual[s], Unit::percent, false);

        // v0.5.0 (appended). Projects saved before 0.5.0 load with Auto Gain off (see legacyDefaults).
        setGroup ({});
        addBool (g, "autogain", "Auto Gain", true, false);
        // v0.7.0 (appended).
        setVersionHint (3);
        addFloat (g, "formant", "Formant", -12.0f, 12.0f, 0.0f, Unit::semitones, false);
        setGroup ("Sequencer");
        addChoice (g, "pattern", "Pattern", patternNames(), 0, false);
        setGroup ({});
        addFloat (g, "level", "Level", -24.0f, 12.0f, 0.0f, Unit::dB, false);
        orderUiGroups ({ juce::String() }); // shown with the main controls
    }

    /** Ready-made step patterns; the first uses the Step knobs. */
    static const juce::StringArray& patternNames()
    {
        static const juce::StringArray names { "Own Steps", "Rise", "Fall", "Arch", "Zigzag", "Stairs", "Off-Beats", "Pump", "Trance", "Gallop", "Acid" };
        return names;
    }
    static float patternStep (int which, int step) noexcept
    {
        static constexpr float steps[][8] { { 0, 14, 28, 43, 57, 71, 86, 100 },    { 100, 86, 71, 57, 43, 28, 14, 0 },  { 0, 33, 66, 100, 100, 66, 33, 0 },
                                            { 0, 100, 25, 100, 50, 100, 75, 100 }, { 0, 0, 33, 33, 66, 66, 100, 100 },  { 0, 0, 100, 60, 0, 0, 100, 60 },
                                            { 0, 45, 80, 100, 0, 45, 80, 100 },    { 100, 0, 100, 100, 0, 100, 100, 0 }, { 100, 0, 60, 80, 100, 0, 60, 80 },
                                            { 100, 20, 60, 0, 85, 35, 100, 50 } };
        return steps[juce::jlimit (0, (int) std::size (steps) - 1, which - 1)][step & 7] / 100.0f;
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        combSize = juce::nextPowerOfTwo ((int) std::ceil (sr / minHz) + 8);
        for (auto* bank : { &coresA, &coresB })
            for (auto& c : *bank)
                c.comb.assign ((size_t) combSize, 0.0f);
        envelope.setup (sr, p (envAttack), p (envRelease));
        ag.prepare (sr, 3.0f);
        agByEar.prepare (sr, 3.0f);
        earIn.prepare (sr);
        earOut.prepare (sr);
        {
            const juce::SpinLock::ScopedLockType sl (analyserLock);
            if (analyser.empty())
                analyser.assign ((size_t) analyserSize, 0.0f);
        }
        reset();
    }

    void release() override
    {
        for (auto* bank : { &coresA, &coresB })
            for (auto& c : *bank)
            {
                c.comb.clear();
                c.comb.shrink_to_fit();
            }
        const juce::SpinLock::ScopedLockType sl (analyserLock);
        analyser.clear();
        analyser.shrink_to_fit();
    }

    void reset() override
    {
        for (auto* bank : { &coresA, &coresB })
            for (auto& c : *bank)
                c.clear();
        envelope.reset();
        lfoPhase = 0.0;
        for (auto& r : lfoRandom)
            r = { 0.0f, 0.0f };
        lfoSmoothed = { 0.0f, 0.0f };
        seqClock = 0.0;
        seqValue = -1.0f;
        smoothedCutoff = -1.0f;
        liveModOct.store (0.0f);
        lastGain = 1.0f;
        lastModels = -1;
        outLevel.reset();
        dcIn = { 0.0f, 0.0f };
        dcOut = { 0.0f, 0.0f };
        earIn.reset();
        earOut.reset();
        controlCountdown = 0;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const bool earToo = pb (autoGain) && ! isFromV1();
        const float inRms = dsp::blockRms (b, n), inByEar = earToo ? earIn.measure (b, n) : 0.0f;
        float* L = b.getWritePointer (0);
        float* R = nch > 1 ? b.getWritePointer (1) : nullptr;

        int route = pi (routing);
        if (nch < 2 && (route == stereoSplit || route == midSide))
            route = single;
        const bool useB = route != single;
        const int tA = juce::jlimit (0, numTypes - 1, pi (type));
        const int tB = juce::jlimit (0, numTypes - 1, pi (typeB));

        envelope.setup (sr, p (envAttack), p (envRelease));
        const bool external = pi (scSource) == 1 && c.sidechain != nullptr && c.sidechain->getNumChannels() > 0;
        const float sensGain = dsp::dbToGain (p (envSens));

        const float bal = p (balance) / 100.0f; // equal-power A/B mix for Parallel
        const float wA = std::cos ((bal + 1.0f) * 0.25f * juce::MathConstants<float>::pi) * 1.41421f;
        const float wB = std::sin ((bal + 1.0f) * 0.25f * juce::MathConstants<float>::pi) * 1.41421f;
        const float parallelNorm = 0.5f;

        if (const int now = turnsAt (sr); now != turns)
        {
            turns = now;
            for (auto* bank : { &coresA, &coresB })
                for (auto& core : *bank)
                    core.clear();
        }

        const bool both = route == serial || route == parallel;
        const std::array used { std::pair { &coresA[0], true }, std::pair { &coresA[1], nch > 1 && (route == single || both) },
                                std::pair { &coresB[0], both }, std::pair { &coresB[1], nch > 1 && useB } };
        for (size_t k = 0; k < used.size(); ++k)
            if (coreOn[k].starts (used[k].second))
                used[k].first->clear(); // it stood still until now (D102)

        const Pace pace = paceFor (c.bpm);
        const bool feed = analyserWanted.load (std::memory_order_relaxed) && ! analyser.empty();
        int wp = analyserPos.load (std::memory_order_relaxed);

        for (int i = 0; i < n; ++i)
        {
            // Envelope follower: on the input, or on the sidechain when asked.
            float d;
            if (external)
            {
                const auto& sc = *c.sidechain;
                d = std::abs (sc.getReadPointer (0)[i]);
                if (sc.getNumChannels() > 1)
                    d = std::max (d, std::abs (sc.getReadPointer (1)[i]));
            }
            else
            {
                d = std::abs (L[i]);
                if (R != nullptr)
                    d = std::max (d, std::abs (R[i]));
            }
            const float env = envelope.process (d * sensGain, 0);

            if (--controlCountdown < 0)
            {
                controlCountdown = turns * controlStep - 1;
                move (pace);
                tune (env, tA, tB, useB);
            }

            float xl = L[i];
            float xr = R != nullptr ? R[i] : 0.0f;
            const float inMono = R != nullptr ? 0.5f * (xl + xr) : xl;

            switch (route)
            {
                case single:
                    xl = tick (coresA[0], coefA[0], xl);
                    if (R != nullptr) xr = tick (coresA[1], coefA[1], xr);
                    break;
                case serial:
                    xl = tick (coresB[0], coefB[0], tick (coresA[0], coefA[0], xl));
                    if (R != nullptr) xr = tick (coresB[1], coefB[1], tick (coresA[1], coefA[1], xr));
                    break;
                case parallel:
                {
                    const float al = tick (coresA[0], coefA[0], xl), bl = tick (coresB[0], coefB[0], xl);
                    xl = (wA * al + wB * bl) * parallelNorm * 1.41421f;
                    if (R != nullptr)
                    {
                        const float ar = tick (coresA[1], coefA[1], xr), br = tick (coresB[1], coefB[1], xr);
                        xr = (wA * ar + wB * br) * parallelNorm * 1.41421f;
                    }
                    break;
                }
                case stereoSplit:
                    xl = tick (coresA[0], coefA[0], xl);
                    xr = tick (coresB[1], coefB[1], xr);
                    break;
                case midSide:
                {
                    const float m = tick (coresA[0], coefA[0], 0.5f * (xl + xr));
                    const float s = tick (coresB[1], coefB[1], 0.5f * (xl - xr));
                    xl = m + s;
                    xr = m - s;
                    break;
                }
                default: break;
            }

            L[i] = xl;
            if (R != nullptr)
                R[i] = xr;

            if (feed)
            {
                analyser[(size_t) wp] = inMono;
                wp = (wp + 1) & (analyserSize - 1);
            }
        }
        if (feed)
            analyserPos.store (wp, std::memory_order_release);

        // DC blocker (v0.5.0): the ladder left a tiny offset (about -88 dBFS) that never
        // decayed, so hosts could never let the plugin sleep after the music stopped.
        const float dcR = 1.0f - 2.0f * dsp::pi * 5.0f / (float) sr;
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* d = b.getWritePointer (ch);
            float x1 = dcIn[(size_t) ch], y1 = dcOut[(size_t) ch];
            for (int i = 0; i < n; ++i)
            {
                const float y = d[i] - x1 + dcR * y1;
                x1 = d[i];
                y1 = std::abs (y) < 1.0e-20f ? 0.0f : y;
                d[i] = y1;
            }
            dcIn[(size_t) ch] = x1;
            dcOut[(size_t) ch] = y1;
        }

        // Auto Gain (v0.5.0): slow (3 s), so band-pass and formant settings come back up
        // to the input's level while LFO, envelope and sequencer pulses keep their shape.
        // Another filter model can be 15 dB louder or quieter, so then it catches up at once.
        const int models = pi (type) + 64 * pi (typeB) + 4096 * pi (routing);
        if (models != lastModels && lastModels >= 0)
        {
            ag.hurry();
            agByEar.hurry();
        }
        lastModels = models;
        const float gStart = lastGain;
        float gEnd = pb (autoGain) ? ag.update (inRms, dsp::blockRms (b, n), n) : 1.0f;
        if (earToo) // neither bigger nor louder than it was: a kick has most of the power, but not of what the ear hears (D88)
            gEnd = std::min (gEnd, agByEar.update (inByEar, earOut.measure (b, n), n));
        lastGain = gEnd;
        if (std::abs (gStart - 1.0f) > 1.0e-6f || std::abs (gEnd - 1.0f) > 1.0e-6f)
            for (int ch = 0; ch < nch; ++ch)
            {
                auto* d = b.getWritePointer (ch);
                for (int i = 0; i < n; ++i)
                    d[i] *= gStart + (gEnd - gStart) * (float) (i + 1) / (float) n;
            }
        outLevel.apply (b, n, nch, p (level));
    }

    /** LFO, sequencer, envelope and the tones of Ring Mod and Shift go on. */
    void rest (const ProcessContext& c) noexcept override
    {
        const int n = c.main.getNumSamples();
        const int tA = juce::jlimit (0, numTypes - 1, pi (type)), tB = juce::jlimit (0, numTypes - 1, pi (typeB));
        const bool useB = pi (routing) != single, turning = tA >= ringMod || (useB && tB >= ringMod);
        const Pace pace = paceFor (c.bpm);
        float untuned = -1.0f;
        for (int i = 0; i < n; ++i)
        {
            const float env = envelope.process (0.0f, 0);
            if (--controlCountdown < 0)
            {
                controlCountdown = turns * controlStep - 1;
                move (pace);
                if (turning)
                    tune (env, tA, tB, useB);
                else
                    untuned = env;
            }
            if (turning)
                for (size_t ch = 0; ch < 2; ++ch)
                {
                    coresA[ch].carrier.turn (coefA[ch].turn);
                    coresB[ch].carrier.turn (coefB[ch].turn);
                }
        }
        if (untuned >= 0.0f) // the last time in this block is enough
            tune (untuned, tA, tB, useB);
        for (auto* bank : { &coresA, &coresB })
            for (auto& core : *bank)
                core.skip (n);

        lastGain = pb (autoGain) ? ag.rest (n) : 1.0f;
        if (pb (autoGain) && ! isFromV1())
            lastGain = std::min (lastGain, agByEar.rest (n));
    }

    juce::String getStatusText() const override
    {
        const float hz = displayCutoff();
        const juce::String f = hz >= 1000.0f ? fixed (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz" : fixed (hz, hz < 100.0f ? 1 : 0) + " Hz";
        const int t = juce::jlimit (0, numTypes - 1, pi (type));
        if (isShift (t))
            return typeNames()[t] + ", " + fixed (hz * shiftPerCutoff, hz < 2000.0f ? 1 : 0) + " Hz";
        return typeNames()[t] + ", " + f + ", resonance "
               + juce::String (juce::roundToInt (p (resonance))) + " %";
    }

    /** The dashboard needle follows the live cutoff on a log scale from 20 Hz to 20 kHz. */
    float getGaugePosition() const override
    {
        return juce::jlimit (0.0f, 1.0f, std::log2 (juce::jmax (20.0f, displayCutoff()) / 20.0f) / std::log2 (1000.0f));
    }

    /** Drive or resonance close to the edge: the editor can point it out. */
    bool isWarning() const override { return p (resonance) > 85.0f || p (drive) > 70.0f; }

    bool changedSinceV1() const noexcept override { return true; } // D83, D85 and D88
    bool usesSidechain() const override { return true; }
    double getTailSeconds() const override { return 1.5; }

    // Spectrum feed behind the response curve.
    bool hasAnalyser() const override { return true; }
    void setAnalyserActive (bool wanted) override { analyserWanted.store (wanted); }
    int readAnalyser (float* dest, int num, double& rate) override
    {
        const juce::SpinLock::ScopedTryLockType sl (analyserLock);
        if (! sl.isLocked() || analyser.empty() || num > analyserSize)
            return 0;
        rate = sr;
        const int w = analyserPos.load (std::memory_order_acquire);
        for (int i = 0; i < num; ++i)
            dest[i] = analyser[(size_t) ((w - num + i) & (analyserSize - 1))];
        return num;
    }

    /** Response of the filter as it is right now (live cutoff, with modulation). */
    bool hasResponseCurve() const override { return true; }
    float getResponseDb (float freqHz) const override
    {
        const float fA = displayCutoff();
        const float fB = fA * std::pow (2.0f, p (offsetB) / 12.0f);
        const auto a = response (juce::jlimit (0, numTypes - 1, pi (type)), fA, p (resonance) / 100.0f, freqHz);
        std::complex<float> h = a;
        switch (pi (routing))
        {
            case serial: h = a * response (juce::jlimit (0, numTypes - 1, pi (typeB)), fB, p (resonanceB) / 100.0f, freqHz); break;
            case parallel:
            {
                const float bal = p (balance) / 100.0f;
                const float wa = std::cos ((bal + 1.0f) * 0.25f * juce::MathConstants<float>::pi);
                const float wb = std::sin ((bal + 1.0f) * 0.25f * juce::MathConstants<float>::pi);
                h = (wa * a + wb * response (juce::jlimit (0, numTypes - 1, pi (typeB)), fB, p (resonanceB) / 100.0f, freqHz));
                break;
            }
            case stereoSplit:
            case midSide:
            {
                const auto bb = response (juce::jlimit (0, numTypes - 1, pi (typeB)), fB, p (resonanceB) / 100.0f, freqHz);
                h = 0.5f * (std::abs (a) + std::abs (bb));
                break;
            }
            default: break;
        }
        return dsp::gainToDb (std::max (1.0e-4f, std::abs (h)));
    }

    /** Resonance (0..1) as each model's damping/feedback amount. Capped below self-oscillation. */
    static float feedbackFor (int t, float reso) noexcept
    {
        reso = juce::jlimit (0.0f, 1.0f, reso);
        if (t <= ladder12) // TapparSAW's curve, scaled so the whole knob is used and it stops short of self-oscillation
            return (t >= ladder24 ? 3.86f : 3.9f) * reso * (2.0f - reso);
        if (t == gritLp || t == gritHp || t == gritBp)
            return std::max (0.06f, 2.0f - 2.04f * std::sqrt (reso));
        return 2.0f - 1.94f * std::sqrt (reso);
    }

    /** Formants (Hz) of the eight Finnish vowels in the order Vowel sweeps them: U O A Ä E Ö Y I. */
    static constexpr float vowelFormants[8][3] { { 320, 720, 2300 },  { 450, 800, 2500 },  { 700, 1150, 2500 }, { 650, 1650, 2500 },
                                                 { 450, 1950, 2600 }, { 450, 1550, 2350 }, { 300, 1750, 2100 }, { 290, 2250, 3000 } };

    /** Where Vowel sits (0 = U .. 7 = I) for a cutoff. */
    static float vowelPosition (float cutoffHz) noexcept
    {
        return juce::jlimit (0.0f, 7.0f, std::log2 (cutoffHz / 100.0f) / std::log2 (100.0f) * 7.0f); // 100 Hz .. 10 kHz
    }

    static void vowelAt (float pos, float out[3]) noexcept
    {
        const int i0 = juce::jlimit (0, 7, (int) pos), i1 = std::min (7, i0 + 1);
        const float t = pos - (float) i0;
        for (int f = 0; f < 3; ++f)
            out[f] = vowelFormants[i0][f] * std::pow (vowelFormants[i1][f] / vowelFormants[i0][f], t);
    }

private:
    static bool isShift (int t) noexcept { return t == shiftUp || t == shiftDown; }
    static bool isComb (int t) noexcept { return t == combPlus || t == combMinus; }
    static bool isFourPole (int t) noexcept { return t <= ladder12; }
    static bool usesLine (int t) noexcept { return isComb (t) || t >= ringMod; }
    static bool usesPoles (int t) noexcept { return ! usesLine (t) && t != vowel; }
    static constexpr float shiftPerCutoff = 0.05f;
    static constexpr float minHz = 16.0f;
    static constexpr int controlStep = 8;
    static constexpr float vowelGains[3] { 1.0f, 0.7f, 0.45f };

    struct Coef
    {
        int type = stateLp;
        int apart = 1;     // how many Memories take the samples in turns: a power of two
        bool twice = true; // two filter steps for each sample
        // 4-pole cascade (Poly/Ladder) and state-variable (Grit/State) coefficients, at 2x rate
        float G = 0, bq = 1, k = 2, fb = 1, a1 = 1, a2 = 0, a3 = 0;
        float m0 = 0, m1 = 0, m2 = 1; // clean SVF output mix
        float driveGain = 0.5f, makeup = 2.0f;
        // Comb (1x rate, or that of one Memory)
        float delay = 100.0f, combFb = 0.0f, combNorm = 1.0f;
        // Vowel (1x rate): three band-passes
        float va1[3] {}, va2[3] {}, va3[3] {}, vk[3] {};
        // Ring Mod and Shift (1x rate): cycles per sample, and what goes round again
        float turn = 0.0f, again = 0.0f;
    };

    /** What a filter keeps from one step to the next. */
    struct Memory
    {
        float z[4] {};
        float last = 0.0f, top = 0.0f;
        float combLp = 0.0f;
    };

    struct Core
    {
        std::array<Memory, dsp::InTurns<Memory>::most> memories;
        float vz[3][2] {};
        std::vector<float> comb;
        int combPos = 0, clock = 0;
        dsp::Carrier carrier;

        void clear()
        {
            memories = {};
            for (auto& v : vz)
                v[0] = v[1] = 0.0f;
            std::fill (comb.begin(), comb.end(), 0.0f);
            combPos = clock = 0;
            carrier.reset();
        }
        /** Another model takes over: what both of them use goes on, and what stood still until now starts empty (D102). */
        void change (int from, int to) noexcept
        {
            const auto starts = [from, to] (bool (*uses) (int)) { return uses (to) && ! uses (from); };
            for (auto& m : memories)
            {
                if (starts (usesPoles))
                    m.z[0] = m.z[1] = m.last = m.top = 0.0f;
                if (starts (isFourPole))
                    m.z[2] = m.z[3] = 0.0f;
                if (starts (isComb))
                    m.combLp = 0.0f;
            }
            if (to == vowel)
                for (auto& v : vz)
                    v[0] = v[1] = 0.0f;
            if (starts (usesLine))
                std::fill (comb.begin(), comb.end(), 0.0f);
            if (starts (isShift))
                carrier.reset();
        }
        /** `n` samples of silence later. */
        void skip (int n) noexcept
        {
            clock = (clock + n) & (dsp::InTurns<Memory>::most - 1);
            if (! comb.empty())
                combPos = (combPos + n) % (int) comb.size();
        }
    };

    static float tanhFast (float x) noexcept
    {
        x = juce::jlimit (-3.0f, 3.0f, x);
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    static constexpr float ladderLean = 0.06f, ladderLean2 = ladderLean * ladderLean;
    static constexpr float ladderStill = ladderLean * (27.0f + ladderLean2) / (27.0f + 9.0f * ladderLean2); // its tanhFast, so that silence stays silent

    static bool isNonLinear (int t) noexcept { return t <= gritHp || t == gritBp; }

    /** The four-pole types lose passband level as resonance rises; give most of it back so
        turning up Resonance doesn't make the sound drop away (an effect, not a synth voice). */
    static float passbandMakeup (int t, float k) noexcept
    {
        switch (t)
        {
            case poly24: case poly12:     return std::pow (1.0f + k, 0.35f);
            case ladder24: case ladder12: return std::pow (1.0f + k, 0.75f);
            case poly24Hp:                return 1.0f / (1.0f + 0.45f * k); // HP passband isn't cut, so cancel the bass boost
            default:                      return 1.0f;
        }
    }

    /** Output gain for a resonance setting: the passband make-up, but never letting the resonant
        peak rise more than 18 dB above the input. Past that point a higher Resonance narrows the
        peak and thins the rest, as an analog filter does, instead of getting louder. */
    static float resonanceMakeup (int t, float k) noexcept
    {
        constexpr float peakCap = 7.94f; // +18 dB
        if (t <= ladder12)
        {
            const float ota = t <= poly24Hp ? 1.0f + 0.45f * k : 1.0f;
            const float shape = t == poly12 || t == ladder12 ? 0.5f : t == polyBp ? 1.0f : 0.25f; // |response| at the cutoff, no feedback
            const float rawPeak = shape * ota / std::max (0.01f, 1.0f - 0.25f * k);
            return std::min (passbandMakeup (t, k), peakCap / rawPeak);
        }
        if (t == stateLp || t == stateHp || t == gritLp || t == gritHp)
            return std::min (1.0f, peakCap * k); // a 2-pole peak is 1/k high
        return 1.0f;
    }

    /** Drive gain into the filter and the make-up after it: a -12 dBFS signal comes out at the same
        level at any Drive, so Drive adds density and grit rather than volume. */
    static float driveGainFor (float drive01) noexcept { return 0.5f * std::exp2 (drive01 * 5.0f); }
    static float driveMakeup (float drive01) noexcept
    {
        constexpr float ref = 0.25f;
        return ref / (1.6f * std::tanh (0.625f * driveGainFor (drive01) * ref));
    }

    void makeCoef (Coef& c, int t, float hz, float reso, float drive01) const
    {
        c.type = t;
        c.apart = 1;
        c.k = feedbackFor (t, reso);
        c.driveGain = driveGainFor (drive01);
        c.makeup = driveMakeup (drive01) * resonanceMakeup (t, c.k);
        if (t <= poly24Hp)
            c.driveGain *= 1.0f + 0.45f * c.k; // OTA style: the bass holds up as resonance rises

        if (t == combPlus || t == combMinus)
        {
            c.apart = turns;
            const double rate = sr / turns;
            hz = juce::jlimit (minHz, (float) (0.45 * rate), hz);
            c.delay = juce::jlimit (2.0f, (float) (combSize / turns - 4), (float) (rate / hz));
            // Feedback never rings longer than ~1.5 s, however low the comb is tuned.
            const float maxFb = std::min (0.96f, std::pow (10.0f, -3.0f * (c.delay / (float) rate) / 1.5f));
            c.combFb = (t == combPlus ? 1.0f : -1.0f) * maxFb * std::sqrt (juce::jlimit (0.0f, 1.0f, reso));
            c.combNorm = 1.0f - 0.6f * std::abs (c.combFb);
            return;
        }
        if (t == ringMod || isShift (t))
        {
            c.apart = t == ringMod ? 1 : turns;
            c.turn = hz / (float) sr * (t == ringMod ? 1.0f : t == shiftUp ? shiftPerCutoff : -shiftPerCutoff);
            c.again = (t == ringMod ? 0.6f : 0.85f) * reso; // a ring modulator's peaks are 3 dB up: below 1 all the way round
            c.delay = std::min ((float) (combSize - 4), 0.012f * (float) sr);
            c.makeup *= 1.0f - 0.35f * reso;
            return;
        }
        if (t == vowel)
        {
            float f[3];
            vowelAt (vowelPosition (hz), f);
            const float moved = std::exp2 (p (formant) / 12.0f);
            for (auto& v : f)
                v *= moved;
            const float q = 5.0f + 20.0f * reso;
            c.makeup *= std::sqrt (q / 5.0f); // narrower formants pass less, so they get a little more level back
            for (int k = 0; k < 3; ++k)
            {
                const float g = std::tan (juce::MathConstants<float>::pi * std::min (f[k], (float) (0.45 * sr)) / (float) sr);
                c.vk[k] = 1.0f / q;
                c.va1[k] = 1.0f / (1.0f + g * (g + c.vk[k]));
                c.va2[k] = g * c.va1[k];
                c.va3[k] = g * c.va2[k];
            }
            return;
        }

        // At 88.2 and 96 kHz a step for each sample is as many as two at 44.1 and 48 kHz: with more of them, what clips
        // inside the filter would clip more often. At 176.4 and 192 kHz two Memories take turns at that.
        c.twice = turns == 1;
        c.apart = std::max (1, turns / 2);
        const double fs = 2.0 * sr / turns;
        hz = juce::jlimit (minHz, (float) std::min (20000.0, 0.45 * sr), hz);
        float g = std::tan (juce::MathConstants<float>::pi * hz / (float) fs);
        c.G = g / (1.0f + g);
        c.bq = 1.0f - c.G;
        c.fb = 1.0f / (1.0f + c.k * c.G * c.G * c.G * c.G);

        float k = c.k;
        c.m0 = 0; c.m1 = 0; c.m2 = 1;
        switch (t)
        {
            case stateBp:      c.m1 = std::max (0.5f, k); c.m2 = 0; break;
            case stateNotch:   c.m0 = 1; c.m1 = -k; c.m2 = 0; break;
            case stateHp:      c.m0 = 1; c.m1 = -k; c.m2 = -1; break;
            case stateAllPass: c.m0 = 1; c.m1 = -2.0f * k; c.m2 = 0; break;
            case statePeak:
            {
                // A resonant boost: Resonance sets both the height (+3..+18 dB) and the narrowness.
                const float A = std::pow (10.0f, (3.0f + 15.0f * reso) / 40.0f);
                const float q = 0.7f + 6.0f * reso;
                k = 1.0f / (q * A);
                c.m0 = 1; c.m1 = k * (A * A - 1.0f); c.m2 = 0;
                break;
            }
            default: break;
        }
        c.k = k;
        c.a1 = 1.0f / (1.0f + g * (g + k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
    }

    /** One filter step at the oversampled rate. */
    static float step (Memory& s, const Coef& c, float x) noexcept
    {
        const int t = c.type;
        if (t <= poly24Hp || t == ladder24 || t == ladder12)
        {
            const float G = c.G, b = c.bq, k = c.k;
            float u = (x - k * (b * (s.z[3] + G * (s.z[2] + G * (s.z[1] + G * s.z[0]))))) * c.fb;
            u = t <= poly24Hp ? 1.6f * tanhFast (u * 0.625f) : tanhFast (u + ladderLean) - ladderStill; // the ladder is softer and lopsided
            const float v1 = (u - s.z[0]) * G, y1 = v1 + s.z[0]; s.z[0] = y1 + v1;
            const float v2 = (y1 - s.z[1]) * G, y2 = v2 + s.z[1]; s.z[1] = y2 + v2;
            const float v3 = (y2 - s.z[2]) * G, y3 = v3 + s.z[2]; s.z[2] = y3 + v3;
            const float v4 = (y3 - s.z[3]) * G, y4 = v4 + s.z[3]; s.z[3] = y4 + v4;
            switch (t)
            {
                case poly24: case ladder24: return y4;
                case poly12: case ladder12: return y2;
                case polyBp: return 4.0f * (y2 - 2.0f * y3 + y4);
                default:     return u - 4.0f * y1 + 6.0f * y2 - 4.0f * y3 + y4;
            }
        }

        const bool grit = t == gritLp || t == gritHp || t == gritBp;
        if (grit)
            x = tanhFast (x * 1.4f) * 0.9f;
        const float v3 = x - s.z[1];
        const float v1 = c.a1 * s.z[0] + c.a2 * v3;
        const float v2 = s.z[1] + c.a2 * s.z[0] + c.a3 * v3;
        s.z[0] = 2.0f * v1 - s.z[0];
        s.z[1] = 2.0f * v2 - s.z[1];
        if (grit)
        {
            // Diode-style clipping inside the loop: the scream.
            s.z[0] = s.z[0] > 0.0f ? tanhFast (s.z[0]) : 1.35f * tanhFast (s.z[0] * 0.74f);
            s.z[1] = 2.5f * tanhFast (s.z[1] * 0.4f);
            if (t == gritLp) return v2;
            if (t == gritHp) return x - c.k * v1 - v2;
            return v1 * std::max (0.5f, c.k);
        }
        s.z[0] = 4.0f * tanhFast (s.z[0] * 0.25f); // keeps a clean filter bounded at the highest resonance
        return c.m0 * x + c.m1 * v1 + c.m2 * v2;
    }

    float tick (Core& s, const Coef& c, float x) const noexcept
    {
        const int t = c.type, which = s.clock & (c.apart - 1);
        auto& m = s.memories[(size_t) which];
        s.clock = (s.clock + 1) & (dsp::InTurns<Memory>::most - 1);
        if (t == combPlus || t == combMinus)
        {
            if (s.comb.empty())
                return x;
            const float pre = 1.6f * tanhFast (x * c.driveGain * 0.625f);
            const int size = (int) s.comb.size() / c.apart; // of what belongs to this Memory: every `apart`-th sample
            const int first = s.combPos % c.apart;
            float rp = (float) (s.combPos / c.apart) - c.delay;
            while (rp < 0.0f)
                rp += (float) size;
            const int i0 = (int) rp;
            const float frac = rp - (float) i0;
            const float d = s.comb[(size_t) ((i0 % size) * c.apart + first)] * (1.0f - frac) + s.comb[(size_t) (((i0 + 1) % size) * c.apart + first)] * frac;
            m.combLp += 0.65f * (d - m.combLp); // damping in the loop
            const float y = pre + c.combFb * m.combLp;
            s.comb[(size_t) s.combPos] = y;
            s.combPos = (s.combPos + 1) % (int) s.comb.size();
            return y * c.combNorm * c.makeup;
        }
        if (t == ringMod || isShift (t))
        {
            float in = x * c.driveGain;
            if (c.again > 0.0f && ! s.comb.empty()) // round again a little later, moved once more each time
                in += c.again * s.comb[(size_t) ((s.combPos - (int) c.delay + (int) s.comb.size()) % (int) s.comb.size())];
            in = 1.6f * tanhFast (in * 0.625f);
            const float y = t == ringMod ? s.carrier.ring (in, c.turn) : s.carrier.shift (in, c.turn, which);
            if (! s.comb.empty())
            {
                s.comb[(size_t) s.combPos] = y;
                s.combPos = (s.combPos + 1) % (int) s.comb.size();
            }
            return y * c.makeup;
        }
        if (t == vowel)
        {
            const float pre = 1.6f * tanhFast (x * c.driveGain * 0.625f);
            float y = 0.0f;
            for (int f = 0; f < 3; ++f)
            {
                auto& z = s.vz[f];
                const float v3 = pre - z[1];
                const float v1 = c.va1[f] * z[0] + c.va2[f] * v3;
                const float v2 = z[1] + c.va2[f] * z[0] + c.va3[f] * v3;
                z[0] = 2.0f * v1 - z[0];
                z[1] = 2.0f * v2 - z[1];
                y += vowelGains[f] * v1 * c.vk[f] * 2.0f; // unity-peak band-pass, a little louder
            }
            return y * c.makeup;
        }

        float in = x * c.driveGain;
        if (! isNonLinear (t))
            in = 1.6f * tanhFast (in * 0.625f); // clean types still saturate when driven
        if (! c.twice)
            return step (m, c, in) * c.makeup;
        const float mid = 0.5f * (m.last + in);
        m.last = in;
        const float a = step (m, c, mid);
        const float b = step (m, c, in);
        const float y = 0.5f * (a + b) * c.makeup;
        if (isFromV1())
            return y;
        // Going half way to the next sample and back took 1.4 dB away at 10 kHz and 3.6 dB at 16 kHz. This gives it back.
        return m.top = y + (y - m.top) / 3.0f;
    }

    float lfoValue (int shape, double phase, int ch) noexcept
    {
        const float ph = (float) (phase - std::floor (phase));
        switch (shape)
        {
            case sine:      return std::sin (juce::MathConstants<float>::twoPi * ph);
            case triangle:  return 1.0f - 4.0f * std::abs (ph - 0.5f);
            case sawUp:     return 2.0f * ph - 1.0f;
            case sawDown:   return 1.0f - 2.0f * ph;
            case square:    return ph < 0.5f ? 1.0f : -1.0f;
            case randomSteps: return lfoRandom[(size_t) ch].first;
            case randomSmooth:
            {
                const float t = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * ph);
                return lfoRandom[(size_t) ch].second + (lfoRandom[(size_t) ch].first - lfoRandom[(size_t) ch].second) * t;
            }
            default: return 0.0f;
        }
    }

    /** What moves by itself does so once every `controlStep` samples: how far, during this block. */
    struct Pace
    {
        double lfoStep = 0.0, stepSamples = 1.0; // of the LFO's cycle; a step of the sequencer
        float knob = 1.0f, lfo = 1.0f, glide = 1.0f; // how much of the way to where it should be
    };
    Pace paceFor (double bpm) const noexcept
    {
        const double dt = (double) (turns * controlStep) / sr;
        const auto part = [dt] (double seconds) { return (float) (1.0 - std::exp (-dt / seconds)); };
        Pace k;
        k.lfoStep = (pb (lfoSync) ? bpm / 60.0 / noteDivisionBeats (pi (lfoNote)) : (double) p (lfoRate)) * dt;
        k.stepSamples = std::max (1.0, noteDivisionBeats (pi (seqNote)) * 60.0 / std::max (20.0, bpm) * sr);
        k.knob = part (0.015);
        k.lfo = part (0.002);
        k.glide = part (0.002 + (p (seqGlide) / 100.0) * k.stepSamples / sr * 0.6);
        return k;
    }

    void move (const Pace& pace) noexcept
    {
        // Cutoff knob, smoothed in octaves so sweeps are even.
        const float target = std::log2 (p (cutoff));
        if (smoothedCutoff < 0.0f)
            smoothedCutoff = target;
        smoothedCutoff += (target - smoothedCutoff) * pace.knob;

        // LFO
        const double before = lfoPhase;
        lfoPhase += pace.lfoStep;
        const double stereoOffset = p (lfoStereo) / 360.0;
        for (int ch = 0; ch < 2; ++ch)
        {
            const double off = ch == 1 ? stereoOffset : 0.0;
            if ((long long) std::floor (lfoPhase + off) != (long long) std::floor (before + off)) // a new cycle: new random value
            {
                lfoRandom[(size_t) ch].second = lfoRandom[(size_t) ch].first;
                lfoRandom[(size_t) ch].first = rng.next();
            }
        }
        if (lfoPhase > 1.0e6)
            lfoPhase -= std::floor (lfoPhase);
        for (int ch = 0; ch < 2; ++ch)
        {
            // Square and random steps jump; a 2 ms smoother keeps those jumps from clicking.
            const float lfoNow = lfoValue (pi (lfoShape), lfoPhase + (ch == 1 ? stereoOffset : 0.0), ch);
            lfoSmoothed[(size_t) ch] += (lfoNow - lfoSmoothed[(size_t) ch]) * pace.lfo;
        }

        // Sequencer
        const int numSteps = 2 + pi (seqSteps);
        seqClock += turns * controlStep;
        const int stepIndex = (int) std::fmod (std::floor (seqClock / pace.stepSamples), (double) numSteps);
        const int ready = pi (pattern);
        const float stepTarget = ready > 0 ? patternStep (ready, stepIndex) : p (step1 + stepIndex) / 100.0f;
        if (seqValue < 0.0f)
            seqValue = stepTarget;
        seqValue += (stepTarget - seqValue) * pace.glide;
        if (seqClock > 1.0e12)
            seqClock = 0.0;
    }

    /** Tunes the filters to where everything is now. */
    void tune (float env, int tA, int tB, bool useB) noexcept
    {
        // Envelope follower: -40 dBFS .. 0 dBFS maps to 0..1.
        const float envDb = dsp::gainToDb (std::max (env, 1.0e-6f));
        const float e = juce::jlimit (0.0f, 1.0f, (envDb + 40.0f) / 40.0f);

        const float envOct = p (envAmount) / 100.0f * 4.0f * e;
        const float seqOct = p (seqAmount) / 100.0f * 4.0f * seqValue;
        const float depth = p (lfoDepth) / 100.0f * 3.0f;
        const float spreadOct = p (spread) / 12.0f * 0.5f;
        const float drive01 = p (drive) / 100.0f;
        const float offB = p (offsetB) / 12.0f;
        const auto apply = [&] (Core& core, Coef& coef, int t, float hz, float reso)
        {
            if (t != coef.type)
                core.change (coef.type, t);
            makeCoef (coef, t, hz, reso, drive01);
        };

        for (int ch = 0; ch < 2; ++ch)
        {
            const float oct = smoothedCutoff + envOct + seqOct + depth * lfoSmoothed[(size_t) ch] + (ch == 0 ? -spreadOct : spreadOct);
            const float hzA = std::exp2 (juce::jlimit (4.0f, 14.3f, oct));
            apply (coresA[(size_t) ch], coefA[(size_t) ch], tA, hzA, p (resonance) / 100.0f);
            if (useB)
                apply (coresB[(size_t) ch], coefB[(size_t) ch], tB, std::exp2 (juce::jlimit (4.0f, 14.3f, oct + offB)), p (resonanceB) / 100.0f);
            if (ch == 0)
                liveModOct.store (envOct + seqOct + depth * lfoSmoothed[0] - spreadOct);
        }
    }

    /** Analog-prototype response of one filter type, for the display. */
    std::complex<float> response (int t, float fc, float reso, float f) const
    {
        using C = std::complex<float>;
        if (t >= ringMod)
            return 1.0f; // these move frequencies instead of picking them
        const C s (0.0f, f / std::max (1.0f, fc));
        const float k = feedbackFor (t, reso);
        if (t <= ladder12)
        {
            const C p1 = 1.0f / (1.0f + s);
            const C p4 = p1 * p1 * p1 * p1;
            const float gain = (t <= poly24Hp ? 1.0f + 0.45f * k : 1.0f) * resonanceMakeup (t, k);
            const C u = gain / (1.0f + k * p4);
            switch (t)
            {
                case poly24: case ladder24: return u * p4;
                case poly12: case ladder12: return u * p1 * p1;
                case polyBp: return 4.0f * u * s * s * p4;
                default:     return u * (s * p1) * (s * p1) * (s * p1) * (s * p1);
            }
        }
        if (t == combPlus || t == combMinus)
        {
            const float fb = (t == combPlus ? 1.0f : -1.0f) * 0.96f * std::sqrt (reso);
            const C z = std::polar (1.0f, -juce::MathConstants<float>::twoPi * f / std::max (1.0f, fc));
            return (1.0f - 0.6f * std::abs (fb)) / (1.0f - fb * z);
        }
        if (t == vowel)
        {
            float fr[3];
            vowelAt (vowelPosition (fc), fr);
            for (auto& v : fr)
                v *= std::exp2 (p (formant) / 12.0f);
            const float q = 5.0f + 20.0f * reso;
            C y = 0.0f;
            for (int i = 0; i < 3; ++i)
            {
                const C si (0.0f, f / fr[i]);
                y += vowelGains[i] * 2.0f * (si / q) / (si * si + si / q + 1.0f);
            }
            return y * std::sqrt (q / 5.0f);
        }
        const C den = s * s + k * s + 1.0f;
        switch (t)
        {
            case gritLp: case stateLp: return resonanceMakeup (t, k) / den;
            case gritHp: case stateHp: return resonanceMakeup (t, k) * s * s / den;
            case gritBp: case stateBp: return std::max (0.5f, k) * s / den;
            case stateNotch: return (s * s + 1.0f) / den;
            case stateAllPass: return (s * s - k * s + 1.0f) / den;
            case statePeak:
            {
                const float A = std::pow (10.0f, (3.0f + 15.0f * reso) / 40.0f);
                const float kp = 1.0f / ((0.7f + 6.0f * reso) * A);
                return (s * s + kp * A * A * s + 1.0f) / (s * s + kp * s + 1.0f);
            }
            default: return 1.0f;
        }
    }

    double sr = 44100.0;
    int combSize = 4096, turns = 1;
    std::array<Core, 2> coresA, coresB;
    std::array<Coef, 2> coefA, coefB;
    std::array<dsp::Switch, 4> coreOn; // left and right of A, then of B
    dsp::EnvelopeFollower envelope;
    dsp::Noise rng;
    dsp::AutoGain ag, agByEar;
    dsp::EarRms earIn, earOut;
    dsp::OutLevel outLevel;
    float lastGain = 1.0f;
    int lastModels = -1;
    std::array<float, 2> dcIn {}, dcOut {};
    double lfoPhase = 0.0;
    std::array<std::pair<float, float>, 2> lfoRandom {}; // (current, previous)
    std::array<float, 2> lfoSmoothed {};
    double seqClock = 0.0;
    float seqValue = -1.0f;
    float smoothedCutoff = -1.0f;
    int controlCountdown = 0;
    // Octaves the envelope, LFO and sequencer add to the Cutoff knob right now (left channel).
    // The display adds them to the knob, so turning Cutoff shows at once even with no audio running.
    std::atomic<float> liveModOct { 0.0f };

    float displayCutoff() const noexcept
    {
        return std::exp2 (juce::jlimit (4.0f, 14.3f, std::log2 (p (cutoff)) + liveModOct.load()));
    }

    static constexpr int analyserSize = 8192;
    std::vector<float> analyser;
    std::atomic<int> analyserPos { 0 };
    std::atomic<bool> analyserWanted { false };
    juce::SpinLock analyserLock;
};

} // namespace afax
