#pragma once

#include "EffectBase.h"
#include "dsp/Broken.h"
#include "dsp/Dynamics.h"

namespace afax
{

/** Löyly — analog warmth and grain. Warmth pushes the sound through a choice of
    analog stages (tube, tape, console, transformer, vinyl); Grain adds the hiss and
    texture of old gear, following the music so it never hisses on its own; Wobble
    adds tape wow and flutter. Loudness-matched, so warmer never just means louder.

    v0.7.0: Worn wears the machine down, from hi-fi to barely working: the tone sags and comes
    back, the lows thin out, contact comes and goes. Character Depth gives each character its own
    tone curve on top of its distortion; at 0 % they are as close as they were before. */
class Loyly final : public EffectBase
{
public:
    Loyly() : EffectBase (EffectId::loyly) {}

    enum P { warmth, grain, character, tone, wobble, autoGain, bias, body, age, crackle, grainTone, flutter, drift,
             quality,             // v0.5.0
             worn, characterDepth, // v0.7.0
             numParams };
    enum Character { tube, tape, console, transformer, vinyl, numCharacters };

    static const juce::StringArray& characterNames()
    {
        static const juce::StringArray names { "Tube", "Tape", "Console", "Transformer", "Vinyl" };
        return names;
    }

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        addFloat (g, "warmth", "Warmth", 0.0f, 100.0f, 40.0f, Unit::percent, true);
        addFloat (g, "grain", "Grain", 0.0f, 100.0f, 15.0f, Unit::percent, true);
        addChoice (g, "character", "Character", characterNames(), 0, true);
        addFloat (g, "tone", "Tone", -100.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "wobble", "Wobble", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addBool (g, "autogain", "Auto Gain", true, true);
        setGroup ("Colour");
        addFloat (g, "bias", "Even Harmonics", 0.0f, 100.0f, 35.0f, Unit::percent, false);
        addFloat (g, "body", "Body", 0.0f, 100.0f, 30.0f, Unit::percent, false);
        addFloat (g, "age", "Age", 0.0f, 100.0f, 20.0f, Unit::percent, false);
        setGroup ("Grain and wobble");
        addFloat (g, "crackle", "Crackle", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addFloat (g, "graintone", "Grain Tone", 1000.0f, 16000.0f, 6000.0f, Unit::Hz, false, 5000.0f);
        addFloat (g, "flutter", "Flutter", 0.0f, 100.0f, 35.0f, Unit::percent, false);
        addFloat (g, "drift", "Stereo Drift", 0.0f, 100.0f, 30.0f, Unit::percent, false);
        // v0.5.0 (appended): High runs the analog stage at twice the sample rate.
        setGroup ("Colour");
        addChoice (g, "quality", "Quality", { "Eco", "High (2x)" }, 0, false);
        // v0.7.0 (appended). Projects saved before 0.7.0 load with Character Depth at 0 % (see legacyDefaults).
        setVersionHint (3);
        setGroup ({});
        addFloat (g, "worn", "Worn", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        setGroup ("Colour");
        addFloat (g, "chardepth", "Character Depth", 0.0f, 100.0f, 100.0f, Unit::percent, false);
        orderUiGroups ({ juce::String(), "Colour", "Grain and wobble" });
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        baseDelay = (float) std::round (baseDelayMs * 0.001 * sr); // whole samples: no interpolation blur when Wobble is off
        line.setMaxSamples ((int) std::ceil (2.0 * baseDelay) + 8, 2);
        latency.store (juce::roundToInt (baseDelay));
        ag.prepare (sr);
        envelope.setup (sr, 5.0f, 200.0f);
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampler->initProcessing (spec.maximumBlockSize);
        input.setSize (2, (int) spec.maximumBlockSize);
        analog[1].prepare (true);
        reset();
    }

    void release() override
    {
        line.release();
        oversampler.reset();
        input.setSize (0, 0);
    }

    void reset() override
    {
        line.clear();
        for (auto& a : analog)
            a.reset();
        if (oversampler != nullptr)
            oversampler->reset();
        for (auto* f : { &bump, &lowShelf, &highShelf })
            f->reset();
        ageLp.reset(); noiseLp.reset(); noiseHp.reset(); crackleHp.reset();
        dcBlock.reset();
        envelope.reset();
        swings.reset ({ 0.0f, 0.25f, 0.0f, 0.4f });
        wander[0].reset (0.0f); wander[1].reset (0.5f);
        click = {};
        ember = {};
        lastGain = 1.0f;
        for (auto* f : { &toneLow, &toneMid, &toneTop })
            f->reset();
        earIn.reset();
        earOut.reset();
        wear.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        // With Character Depth the lows change a lot, and the ear hardly counts them, so neither does Auto Gain.
        const bool shaping = p (characterDepth) * p (warmth) > 0.0f;
        if (shapeOn.starts (shaping)) // it stood still until now (D102)
            for (auto* f : { &toneLow, &toneMid, &toneTop })
                f->reset();
        const float inRms = shaping ? rmsAboveLows (b, n, earIn) : dsp::blockRms (b, n);

        // How each analog stage behaves: drive range, even-harmonic bias scale, how much
        // the lows saturate more than the highs, tape-style emphasis, top-end roll-off,
        // low-end bump and the colour of its noise.
        struct Voicing { float maxDriveDb, biasScale, lowDrive, emphasisDb, topHz, bumpHz, bumpDb, noiseHz, noiseLevel; };
        static constexpr Voicing voicings[numCharacters] {
            { 24.0f, 1.0f, 0.0f, 0.0f, 18000.0f,  80.0f, 1.5f, 0.8f, 0.7f },  // Tube: warm, even harmonics
            { 20.0f, 0.3f, 0.3f, 6.0f, 15000.0f,  90.0f, 3.0f, 1.0f, 1.0f },  // Tape: soft top, head bump, hiss
            { 16.0f, 0.2f, 0.0f, 0.0f, 20000.0f,  60.0f, 1.0f, 1.2f, 0.5f },  // Console: tight, odd harmonics
            { 18.0f, 0.5f, 1.5f, 0.0f, 19000.0f,  50.0f, 2.5f, 0.6f, 0.6f },  // Transformer: lows saturate first
            { 14.0f, 0.4f, 0.2f, 0.0f, 12000.0f, 120.0f, 1.0f, 0.5f, 0.9f },  // Vinyl: gentle, dusty, crackly
        };
        const int model = juce::jlimit (0, numCharacters - 1, pi (character));
        const auto& v = voicings[model];

        const float W = p (warmth) / 100.0f, G = p (grain) / 100.0f, ageAmt = p (age) / 100.0f;
        // Character Depth: each character's own tone curve, and more of what makes it distort its way.
        // Full from Warmth 40 %, gone at 0 %.
        struct Curve { float lowHz, lowDb, midHz, midQ, midDb, topHz, topDb, moreBias, moreLows; };
        static constexpr Curve curves[numCharacters] {
            { 120.0f,  0.5f,  800.0f, 0.6f,  3.0f,  6000.0f, -3.0f, 0.6f, 0.0f },  // Tube: forward mids, soft top
            {  90.0f,  2.0f, 3000.0f, 0.7f, -1.0f,  8000.0f, -4.5f, 0.0f, 0.2f },  // Tape: full lows, rounded top
            {  90.0f, -2.0f, 3800.0f, 0.8f,  2.0f, 10000.0f,  3.0f, 0.0f, 0.0f },  // Console: tight, present, open
            {  80.0f,  4.5f,  450.0f, 0.7f, -2.5f, 12000.0f,  0.5f, 0.2f, 1.0f },  // Transformer: heavy lows, scooped
            { 110.0f, -5.0f, 1600.0f, 0.5f,  2.5f,  5000.0f, -8.0f, 0.2f, 0.0f },  // Vinyl: narrow and old
        };
        const auto& cv = curves[model];
        const float shaped = p (characterDepth) / 100.0f * std::min (1.0f, 2.5f * W);
        if (shaping)
        {
            toneLow.setup (dsp::Svf::Type::lowShelf, sr, cv.lowHz, 0.7f, cv.lowDb * shaped);
            toneMid.setup (dsp::Svf::Type::bell, sr, cv.midHz, cv.midQ, cv.midDb * shaped);
            toneTop.setup (dsp::Svf::Type::highShelf, sr, cv.topHz, 0.6f, cv.topDb * shaped);
        }
        const float drive = dsp::dbToGain (W * v.maxDriveDb);
        const float norm = std::pow (drive, -0.85f); // +3.6 dB at most when Auto Gain is off
        const float biasAmt = 0.6f * (p (bias) / 100.0f) * (v.biasScale + shaped * cv.moreBias);
        const float lowExtra = (v.lowDrive + shaped * cv.moreLows) * W;
        const float bodyAmt = p (body) / 100.0f;
        const float tilt = p (tone) / 100.0f;

        dcBlock.setCutoff (sr, 12.0f);
        bump.setup (dsp::Svf::Type::bell, sr, v.bumpHz, 0.9f, v.bumpDb * bodyAmt * 2.0f);
        lowShelf.setup (dsp::Svf::Type::lowShelf, sr, 250.0f, 0.7f, -4.0f * tilt);
        highShelf.setup (dsp::Svf::Type::highShelf, sr, 2500.0f, 0.7f, 4.0f * tilt);
        const float topHz = v.topHz * std::pow (0.3f, ageAmt); // age 100 % takes the top down to ~30 %
        ageLp.setup (false, sr, topHz, 2);

        // Grain: noise that follows the music, plus crackle.
        noiseLp.setCutoff (sr, juce::jlimit (500.0f, 18000.0f, p (grainTone) * v.noiseHz));
        noiseHp.setCutoff (sr, 250.0f);
        crackleHp.setCutoff (sr, 900.0f);
        const int turns = turnsAt (sr);
        const float noiseAmt = G * G * 0.35f * v.noiseLevel * std::sqrt ((float) turns); // at higher sample rates more of it lies above what people hear
        // Crackle: embers in a stove, not static. Each tick is soft, and so much quieter than the music that none
        // sticks out; low settings make them quieter as well as fewer. Before v1.0.0 a tick was a bare spike of
        // up to half of full scale, hardly any quieter in a quiet part (D76).
        const bool oldClicks = isFromBeforeV1();
        const float dust = std::min (1.0f, p (crackle) / 100.0f + 0.25f * ownDust());
        const float crackleRate = ticksPerSample();
        const float emberSpeed = 1.0f - std::exp (-1.0f / (0.00012f * (float) sr));
        const float emberGain = 0.30f * std::sqrt (G) * dust / (0.37f * emberSpeed); // the peak of a tick, next to the music
        const float spread = p (drift) / 100.0f;

        // Wobble: slow wow plus fast flutter on a short modulated delay.
        const float wob = p (wobble) / 100.0f;
        const float flutShare = p (flutter) / 100.0f;
        const float wowDepth = wob * (1.0f - 0.5f * flutShare) * 0.9f * baseDelay;
        const float flutDepth = wob * flutShare * 0.08f * baseDelay;

        // Pass 1, the analog stage: lows can be driven harder (transformer), highs
        // emphasised before and restored after (tape), with a bias for even harmonics.
        // It runs at the plugin rate (Eco) or twice that (High) so harmonics don't fold back.
        for (int ch = 0; ch < nch; ++ch)
            input.copyFrom (ch, 0, b, ch, 0, n); // the grain follows the dry input
        auto runAnalog = [&] (Analog& a, float* const* data, int num, double rate)
        {
            a.splitLp.setCutoff (rate, 220.0f);
            a.preEmph.setup (dsp::Svf::Type::highShelf, rate, 3000.0f, 0.7f, v.emphasisDb * W);
            a.deEmph.setup (dsp::Svf::Type::highShelf, rate, 3000.0f, 0.7f, -v.emphasisDb * W);
            const float still = std::tanh (biasAmt);
            a.sat.leanTo (biasAmt);
            dsp::OnePole::Both splitLp (a.splitLp);
            dsp::Svf::Both preEmph (a.preEmph), deEmph (a.deEmph);
            const dsp::LeftRight sound (data, nch);
            dsp::inRuns (num, [&] (int start, int len)
            {
                dsp::Run x;
                for (int i = 0; i < len; ++i)
                {
                    Four s = sound[start + i];
                    s = preEmph.process (s + splitLp.lowPass (s) * lowExtra);
                    x[(size_t) i] = model == console ? s * drive * 0.5f : s * drive + biasAmt;
                }
                if (model == console)
                    a.soft.process (x, len);
                else
                    a.sat.process (x, len);
                for (int i = 0; i < len; ++i)
                {
                    const Four y = model == console ? x[(size_t) i] * 2.0f : x[(size_t) i] - still;
                    sound.set (start + i, deEmph.process (y * norm));
                }
            });
        };
        const bool useHigh = pi (quality) == 1 && oversampler != nullptr;
        if (useHigh != lastHigh)
        {
            analog[useHigh ? 0 : 1].reset();
            if (useHigh)
                oversampler->reset();
            lastHigh = useHigh;
        }
        if (consoleOn.changes (model == console))
            for (auto& a : analog)
                (model == console ? a.soft.reset() : a.sat.reset());
        if (useHigh)
        {
            juce::dsp::AudioBlock<float> block (b.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
            auto up = oversampler->processSamplesUp (block);
            float* ptrs[2] { up.getChannelPointer (0), up.getChannelPointer (nch > 1 ? 1 : 0) };
            runAnalog (analog[1], ptrs, (int) up.getNumSamples(), sr * 2.0);
            oversampler->processSamplesDown (block);
        }
        else
        {
            runAnalog (analog[0], b.getArrayOfWritePointers(), n, sr);
        }

        // Pass 2: tone, grain and wobble at the plugin rate.
        const dsp::LeftRight sound (b, nch);
        dsp::OnePole::Both dc (dcBlock), hissTop (noiseLp), hissBottom (noiseHp), tickBottom (crackleHp);
        dsp::Svf::Both bumpF (bump), lowF (lowShelf), highF (highShelf), low (toneLow), middle (toneMid), top (toneTop);
        dsp::CutFilter::Both aged (ageLp);
        const float apart = spread * 0.35f;
        const Four swingSteps = stepOfSwings(), swingOffsets (0.0f, apart, 0.0f, apart);
        const float* const dry[2] { input.getReadPointer (0), input.getReadPointer (nch > 1 ? 1 : 0) };
        constexpr int stretch = 16;
        float envs[stretch] {}, hissGains[stretch];
        for (int i = 0; i < n; ++i)
        {
            const int k = i % stretch;
            if (k == 0) // how loud the sound is, and the grain that goes with it, for a stretch at once
            {
                for (int j = 0; j < std::min (stretch, n - i); ++j)
                    envs[j] = envelope.process (std::max (std::abs (dry[0][i + j]), std::abs (dry[1][i + j])), 0);
                for (int j = 0; j < stretch; j += 4)
                {
                    const Four env = Four::load (envs + j);
                    (noiseAmt * choose (env > 1.0e-30f, powerOf (env, 0.6f), 0.0f)).store (hissGains + j);
                }
            }
            const float env = envs[k], noiseGain = hissGains[k];

            throwDice (crackleRate, spread);
            float clickOut = 0.0f;
            if (oldClicks)
            {
                clickOut = click.amp * std::min (1.0f, 6.0f * std::sqrt (env)) * G;
                click.amp *= clickFall;
            }
            else if (crackleRate > 0.0f || std::abs (ember[1]) > 1.0e-9f)
            {
                // Two gentle low-passes in a row round each tick off: it swells and dies away within a millisecond.
                ember[0] += emberSpeed * (click.amp * emberGain * env - ember[0]);
                ember[1] += emberSpeed * (ember[0] - ember[1]);
                click.amp = 0.0f;
                clickOut = ember[1];
            }

            Four y = sound[i] / (1.0f + 0.5f * lowExtra);
            y = bumpF.process (dc.highPass (y));
            y = highF.process (lowF.process (aged.process (y)));
            if (shaping)
                y = top.process (middle.process (low.process (y)));

            // Grain on top.
            const Four hiss = nextHiss (spread, nch, hissTop, hissBottom);
            const Four pan (1.0f - std::max (0.0f, click.pan), 1.0f + std::min (0.0f, click.pan));
            y += noiseGain * hiss + tickBottom.highPass (clickOut * pan);

            // Wobble.
            float out[2], mod[2] {};
            y.store (out[0], out[1]);
            if (wob > 0.0f)
            {
                float swing[4];
                swings.process (swingSteps, swingOffsets).store (swing);
                for (int ch = 0; ch < nch; ++ch)
                    mod[ch] = wowDepth * (0.7f * swing[ch] + 0.3f * wander[(size_t) ch].process (sr, 0.3f, dsp::Lfo::Shape::random))
                              + flutDepth * swing[2 + ch];
            }
            else
            {
                swings.advance (swingSteps);
                for (int ch = 0; ch < nch; ++ch)
                    wander[(size_t) ch].advance (sr, 0.3f);
            }
            for (int ch = 0; ch < nch; ++ch)
            {
                line.push (ch, out[ch]);
                b.getWritePointer (ch)[i] = line.read (ch, baseDelay + mod[ch]);
            }
            line.advance();
        }

        const float gStart = lastGain;
        const float gEnd = pb (autoGain) ? ag.update (inRms, shaping ? rmsAboveLows (b, n, earOut) : dsp::blockRms (b, n), n) : 1.0f;
        lastGain = gEnd;
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* x = b.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
                x[i] *= gStart + (gEnd - gStart) * (float) (i + 1) / (float) n;
        }

        // After Auto Gain, which would otherwise try to fill the dropouts.
        wear.process (b, n, nch, p (worn) / 100.0f, sr, turns);
    }

    /** The dice for crackle and hiss, the wobble and the wear go on. */
    void rest (const ProcessContext& c) noexcept override
    {
        const int n = c.main.getNumSamples(), nch = std::min (2, c.main.getNumChannels());
        const float crackleRate = ticksPerSample(), spread = p (drift) / 100.0f, left = isFromBeforeV1() ? clickFall : 0.0f;
        dsp::OnePole::Both hissTop (noiseLp), hissBottom (noiseHp);
        for (int i = 0; i < n; ++i)
        {
            throwDice (crackleRate, spread);
            click.amp *= left;
            nextHiss (spread, nch, hissTop, hissBottom);
        }
        swings.advance (stepOfSwings(), n);
        for (int ch = 0; ch < nch; ++ch)
            wander[(size_t) ch].advance (sr, 0.3f, n);
        if (pb (autoGain))
            lastGain = ag.rest (n);
        wear.rest (n, p (worn) / 100.0f, sr, turnsAt (sr));
    }

    juce::String getStatusText() const override
    {
        // The sauna thermometer: Warmth 0-100 % reads 60-110 degrees.
        auto text = characterNames()[juce::jlimit (0, numCharacters - 1, pi (character))] + ", "
                    + juce::String (60 + juce::roundToInt (p (warmth) * 0.5f)) + juce::String::fromUTF8 (" \xc2\xb0" "C")
                    + ", grain " + juce::String (juce::roundToInt (p (grain))) + " %";
        if (p (worn) > 0.5f)
            text << ", worn " << juce::roundToInt (p (worn)) << " %";
        if (p (wobble) > 0.5f)
            text << ", wobble " << juce::roundToInt (p (wobble)) << " %";
        return text;
    }

    int getLatencySamples() const override
    {
        const int os = pi (quality) == 1 && oversampler != nullptr ? (int) std::round (oversampler->getLatencyInSamples()) : 0;
        return latency.load() + os;
    }
    bool changedInV1() const noexcept override { return true; } // the clicks of before v1.0.0
    bool changedSinceV1() const noexcept override { return true; } // D83
    double getTailSeconds() const override { return 1.5; } // grain fades out over about 1.3 s

private:
    using Four = dsp::Four;
    Four stepOfSwings() const noexcept
    {
        const float wow = (float) (0.55f / sr), flutterStep = (float) (6.5f / sr);
        return { wow, wow, flutterStep, flutterStep };
    }

    float ownDust() const noexcept { return pi (character) == vinyl ? p (grain) / 100.0f : 0.0f; } // a record crackles without being asked
    /** How likely it crackles at any one sample. */
    float ticksPerSample() const noexcept
    {
        const float crackling = p (crackle) / 100.0f;
        return (isFromBeforeV1() ? crackling * 40.0f + ownDust() * 12.0f : crackling * 30.0f + ownDust() * 5.0f) / (float) sr;
    }
    /** Does it crackle now? One tick for both channels, slightly offset in level. */
    void throwDice (float ticks, float spread) noexcept
    {
        if (ticks <= 0.0f || rng.next() * 0.5f + 0.5f >= ticks)
            return;
        const float u = 0.5f + 0.5f * rng.next();
        click.amp = (rng.next() > 0.0f ? 1.0f : -1.0f) * (isFromBeforeV1() ? u * u * u * 0.5f : 0.3f + 0.7f * u * u);
        click.pan = rng.next() * spread;
    }
    static constexpr float clickFall = 0.86f; // before v1.0.0: ~0.15 ms at 48 kHz

    /** Hiss for left and right, spread across the stereo field by Stereo Drift. */
    Four nextHiss (float spread, int nch, dsp::OnePole::Both& top, dsp::OnePole::Both& bottom) noexcept
    {
        const float shared = (1.0f - spread) * rng.next(), own = spread * rng.next(), other = nch > 1 ? spread * rng.next() : own;
        return bottom.highPass (top.lowPass (Four (shared + own, shared + other)));
    }

    static constexpr double baseDelayMs = 1.5;
    double sr = 44100.0;
    float baseDelay = 72.0f;
    std::atomic<int> latency { 0 };

    /** The analog stage, one per rate: Eco and High (2x). */
    struct Analog
    {
        dsp::Adaa<dsp::shapers::Tanh> sat;
        dsp::Adaa<dsp::shapers::Cubic> soft;
        dsp::Svf preEmph, deEmph;
        dsp::OnePole splitLp;
        void prepare (bool oversampled) { sat.stepInEarly (oversampled); soft.stepInEarly (oversampled); }
        void reset()
        {
            sat.reset(); soft.reset(); preEmph.reset(); deEmph.reset(); splitLp.reset();
        }
    };
    std::array<Analog, 2> analog;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> input;
    bool lastHigh = false;
    dsp::Svf bump, lowShelf, highShelf, toneLow, toneMid, toneTop;
    dsp::Switch shapeOn, consoleOn;
    dsp::Wear wear;
    dsp::OnePole earIn, earOut;

    float rmsAboveLows (const juce::AudioBuffer<float>& b, int n, dsp::OnePole& ear) noexcept
    {
        ear.setCutoff (sr, 200.0f);
        double sum = 0.0;
        const int nch = std::min (2, b.getNumChannels());
        const float *left = b.getReadPointer (0), *right = b.getReadPointer (nch - 1);
        dsp::OnePole::Both above (ear);
        for (int i = 0; i < n; ++i)
        {
            float l, r;
            const Four y = above.highPass ({ left[i], right[i] });
            (y * y).store (l, r);
            sum += (double) l + r;
        }
        return (float) std::sqrt (sum / std::max (1, n * 2));
    }
    dsp::CutFilter ageLp;
    dsp::OnePole noiseLp, noiseHp, crackleHp, dcBlock;
    dsp::EnvelopeFollower envelope;
    dsp::Noise rng;
    dsp::SineLfos swings; // wow left and right, flutter left and right
    dsp::Lfo wander[2];
    dsp::DelayLine line;
    dsp::AutoGain ag;
    float lastGain = 1.0f;
    struct Click { float amp = 0.0f, pan = 0.0f; } click;
    std::array<float, 2> ember {};
};

} // namespace afax
