#pragma once

#include "EffectBase.h"
#include "dsp/Dynamics.h"
#include "dsp/Space.h"
#include "dsp/SubNote.h"

namespace afax
{

/** Nakkimuki — the fattener. Two macros (Fat, Grease) drive multiband saturation,
    psychoacoustic bass, parallel squash and a harmonic exciter, loudness-matched so
    "fatter" never just means "louder". Lard adds punch on top: a transient shaper
    that lifts every hit, a heavily squashed parallel layer and extra low-end weight.
    Sub Note plays a clean tone under the note, for kicks and basses that have none. */
class Nakkimuki final : public EffectBase
{
public:
    Nakkimuki() : EffectBase (EffectId::nakkimuki) {}

    enum P { fat, grease, lard, source, autoGain, low, mid, high, sub, squash, ceiling, monoBass,
             quality, // v0.5.0
             level,   // v0.6.0
             subNote, subOctave, // v0.8.0
             numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        const juce::String main ("Main"), lows ("Lows"), drive ("Drive"), output ("Output");
        setGroup (main);
        addFloat (g, "fat", "Fat", 0.0f, 100.0f, 35.0f, Unit::percent, true);
        addFloat (g, "grease", "Grease", 0.0f, 100.0f, 20.0f, Unit::percent, true);
        addFloat (g, "lard", "Lard", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        // New sources are appended so saved projects keep their source.
        addChoice (g, "source", "Source", { "Drums", "Bass", "Vocal", "Synth", "Mix Bus", "Kick", "Snare", "Hat", "Cymbals" }, 0, true);
        setGroup (output);
        addBool (g, "autogain", "Auto Gain", true, true);
        setGroup (drive);
        addFloat (g, "low", "Low Drive", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "mid", "Mid Drive", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        addFloat (g, "high", "Exciter", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        setGroup (lows);
        addFloat (g, "sub", "Sub Weight", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        setGroup (drive);
        addFloat (g, "squash", "Squash", 0.0f, 200.0f, 100.0f, Unit::percent, false);
        setGroup (output);
        addBool (g, "ceiling", "Ceiling Clip", true, false);
        setGroup (lows);
        addBool (g, "monobass", "Mono Bass", true, false);
        // v0.5.0 (appended): High runs the saturation at twice the sample rate.
        setGroup (output);
        addChoice (g, "quality", "Quality", { "Eco", "High (2x)" }, 0, false);
        // v0.6.0 (appended).
        setVersionHint (2);
        addFloat (g, "level", "Level", -24.0f, 12.0f, 0.0f, Unit::dB, true);
        // v0.8.0 (appended).
        setVersionHint (4);
        setGroup (lows);
        addFloat (g, "subnote", "Sub Note", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addChoice (g, "suboct", "Sub Octave", { "Auto", "Same", "One Down" }, 0, false);
        orderUiGroups ({ main, lows, drive, output });
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampler->initProcessing (spec.maximumBlockSize);
        cores[0].prepare (sr, spec.maximumBlockSize, false);
        cores[1].prepare (sr * 2.0, spec.maximumBlockSize * 2, true);
        ag.prepare (sr);
        before.prepare (sr);
        after.prepare (sr);
    }

    void release() override
    {
        oversampler.reset();
        for (auto& k : cores)
            k.subTone = {};
    }

    void reset() override
    {
        for (auto& k : cores)
            k.reset();
        if (oversampler != nullptr)
            oversampler->reset();
        lastGain = 1.0f;
        subHz.store (0.0f);
        before.reset();
        after.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const float inRms = dsp::blockRms (b, n);

        // Source re-maps the crossovers, how hard each region is pushed, and how Lard
        // finds the hits (punch = transient lift, slowMs = how long a hit's attack lasts).
        struct Voicing { float f1, f2, low, mid, high, sub, squash, punch, slowMs; };
        static constexpr Voicing voicings[] {
            { 150.0f, 2500.0f, 1.0f, 0.8f, 1.1f, 1.0f, 1.0f, 1.0f, 14.0f },  // Drums (whole kit)
            { 110.0f, 1500.0f, 1.2f, 0.9f, 0.9f, 1.3f, 0.6f, 0.6f, 20.0f },  // Bass
            { 220.0f, 3500.0f, 0.5f, 1.0f, 0.9f, 0.2f, 0.8f, 0.4f, 20.0f },  // Vocal
            { 160.0f, 3000.0f, 0.9f, 1.0f, 1.0f, 0.8f, 0.7f, 0.7f, 16.0f },  // Synth
            { 120.0f, 4000.0f, 0.6f, 0.5f, 0.8f, 0.6f, 0.5f, 0.5f, 25.0f },  // Mix bus (gentle)
            {  90.0f, 2200.0f, 1.4f, 0.7f, 1.2f, 1.5f, 0.9f, 1.2f, 12.0f },  // Kick: thump, weight and beater click
            { 180.0f, 3200.0f, 0.8f, 1.3f, 1.5f, 0.3f, 1.2f, 1.1f, 10.0f },  // Snare: body, crack and ring
            { 450.0f, 5000.0f, 0.2f, 2.5f, 1.6f, 0.0f, 1.5f, 0.9f,  4.0f },  // Hat: tight tick and sizzle, short and quiet, so driven harder
            { 300.0f, 5000.0f, 0.2f, 1.5f, 1.3f, 0.0f, 1.4f, 0.5f,  8.0f },  // Cymbals: wash and shimmer
        };
        // Where Sub Note looks for the note in each of them.
        static constexpr dsp::SubNote::Voice subVoices[] {
            {  35.0f, 130.0f, 200.0f, 20.0f, 110.0f, false }, // Drums: the kick, or a low tom
            {  28.0f, 220.0f, 450.0f, 10.0f,  60.0f, false }, // Bass
            {  75.0f, 400.0f, 900.0f, 10.0f,  60.0f, false }, // Vocal
            {  30.0f, 250.0f, 450.0f, 10.0f,  60.0f, false }, // Synth
            {  35.0f, 120.0f, 150.0f, 10.0f,  60.0f, false }, // Mix bus: the bass line
            {  35.0f, 150.0f, 300.0f, 20.0f, 100.0f, true },  // Kick
            { 120.0f, 260.0f, 500.0f, 20.0f,  80.0f, true },  // Snare
            {}, {},                                           // Hat and cymbals have no note
        };
        constexpr int numSources = (int) std::size (voicings);
        static_assert (std::size (subVoices) == std::size (voicings));
        const int from = juce::jlimit (0, numSources - 1, pi (source));
        const auto& v = voicings[from];
        const auto& subVoice = subVoices[from];
        const float subTo = subVoice.lowHz > 0.0f ? p (subNote) / 100.0f : 0.0f;

        if (metersWanted.exchange (false, std::memory_order_relaxed))
            meterFor = juce::roundToInt (0.5 * sr);
        const bool metering = meterFor > 0;
        meterFor = std::max (0, meterFor - n);
        if (metering)
            before.measure (b, nch, n, v.f1, v.f2);
        const float F = p (fat) / 100.0f, G = p (grease) / 100.0f, L = p (lard) / 100.0f;
        const float lowDrive = 1.0f + 9.0f * F * v.low * (p (low) / 100.0f) * (1.0f + 0.6f * L);
        const float midDrive = 1.0f + 7.0f * (0.4f * F + G) * v.mid * p (mid) / 100.0f;
        const float midBias = 0.45f * G;
        const float exciter = 0.55f * (0.6f * F + 0.4f * G) * v.high * p (high) / 100.0f;
        const float subAmt = F * v.sub * (p (sub) / 100.0f) * (1.0f + 0.5f * L);
        const float squashMix = F * v.squash * p (squash) / 100.0f;

        // Lard: up to +12 dB on each attack, plus a squashed, saturated parallel layer.
        const float punchAmt = 1.6f * L * v.punch;
        const float lardMix = 0.4f * L;
        const bool clipOn = pb (ceiling);
        const bool lardStarts = lardOn.starts (lardMix > 0.0f), clipStarts = ceilingOn.starts (clipOn);
        // The whole saturation core runs on `data` at `rate`: the plugin rate (Eco), or
        // twice that inside the oversampler (High), which keeps harmonics from folding back.
        auto runCore = [&] (Core& k, float* const* data, int num, double rate)
        {
            k.x1.setCutoff (rate, v.f1);
            k.x2.setCutoff (rate, v.f2);
            k.ap2.setCutoff (rate, v.f2);
            k.subLp.setCutoff (rate, v.f1 * 0.8f);
            k.subHp.setCutoff (rate, 30.0f);

            k.punchFast.setup (rate, 0.3f, 90.0f);
            k.punchSlow.setup (rate, v.slowMs, 90.0f);
            const bool mono = pb (monoBass);

            dsp::Compressor::Settings cs;
            cs.threshold = -30.0f; cs.ratio = 6.0f; cs.knee = 6.0f; cs.attackMs = 3.0f; cs.releaseMs = 80.0f; cs.link = 1.0f;
            k.squashComp.setSettings (cs);
            dsp::Compressor::Settings ls;
            ls.threshold = -30.0f; ls.ratio = 10.0f; ls.knee = 6.0f; ls.attackMs = 6.0f; ls.releaseMs = 40.0f; ls.link = 1.0f;
            k.lardComp.setSettings (ls);
            if (lardStarts) // they stood still until now (D102)
            {
                k.lardComp.reset();
                k.lardSat.reset();
            }
            const float lardMakeup = dsp::dbToGain (6.0f);

            const bool subWasOn = k.subOn;
            k.subOn = k.subAmount.active (subTo);
            if (subTo > 0.0f)
                k.sub.setup (subVoice, (dsp::SubNote::Octave) pi (subOctave), { v.f1, v.f2 });
            else if (subWasOn && ! k.subOn)
                k.sub.reset();

            // The lows and the mids of both channels share one saturator: left low, right low, left mid, right mid.
            const float still = std::tanh (midBias), lowOut = std::sqrt (lowDrive), midOut = std::sqrt (midDrive);
            const Four drive (lowDrive, lowDrive, midDrive, midDrive), lean (0.0f, 0.0f, midBias, midBias);
            const Four rest (0.0f, 0.0f, still, still), driven (lowOut, lowOut, midOut, midOut);
            k.lowMidSat.leanTo (lean);
            dsp::OnePole::Both subLp (k.subLp), subHp (k.subHp);
            const dsp::LeftRight sound (data, nch);
            dsp::inRuns (num, [&] (int start, int len)
            {
                dsp::Run in, lo, mi, hi, out, gains;
                sound.get (start, len, in);
                const auto run = (size_t) len;
                if (k.subOn)
                    for (int i = start; i < start + len; ++i)
                        k.subTone[(size_t) i] = k.subAmount.next (subTo) * k.sub.process (0.5f * (data[0][i] + data[nch - 1][i]));

                for (size_t i = 0; i < run; ++i)
                {
                    Four above;
                    k.x1.split (in[i], lo[i], above);
                    k.x2.split (above, mi[i], hi[i]);
                    lo[i] = k.ap2.allPass (lo[i]);
                    if (mono && nch == 2)
                    {
                        float l, r;
                        lo[i].store (l, r);
                        lo[i] = 0.5f * (l + r);
                    }
                }

                // Low: warm saturation plus psychoacoustic harmonics of the sub.
                // Mid: asymmetric "grease" saturation and parallel squash.
                k.squashComp.process (mi, gains, len);
                for (size_t i = 0; i < run; ++i)
                {
                    const Four bent = (k.lowMidSat.process (firstHalves (lo[i], mi[i]) * drive + lean) - rest) / driven;
                    const Four harm = subHp.highPass (abs (subLp.lowPass (lo[i])) * 2.0f);
                    const Four lows = bent + subAmt * harm;
                    const Four mids = lastHalves (bent, bent) + squashMix * mi[i] * gains[i] * 2.0f;
                    out[i] = lows + mids;
                }

                // High: keep the original, add saturated harmonics on top (exciter).
                dsp::Run bright;
                for (size_t i = 0; i < run; ++i)
                    bright[i] = hi[i] * 4.0f;
                k.highSat.process (bright, len);
                for (size_t i = 0; i < run; ++i)
                    out[i] += hi[i] + exciter * bright[i];

                if (lardMix > 0.0f)
                {
                    k.lardComp.process (out, gains, len);
                    for (size_t i = 0; i < run; ++i)
                        gains[i] = out[i] * gains[i] * lardMakeup;
                    k.lardSat.process (gains, len);
                    for (size_t i = 0; i < run; ++i)
                        out[i] += lardMix * gains[i];
                }

                // Transient detector on the dry input, linked across channels.
                if (punchAmt > 0.0f)
                {
                    float rise[dsp::longestRun] {};
                    for (size_t i = 0; i < run; ++i)
                    {
                        const float d = louder (in[i]), fastEnv = k.punchFast.process (d, 0), slowEnv = k.punchSlow.process (d, 0);
                        rise[i] = (fastEnv + 1.0e-6f) / (slowEnv + 1.0e-6f);
                    }
                    for (int i = 0; i < len; i += 4)
                        dsp::dbToGain (min (max (dsp::gainToDb (Four::load (rise + i)) * punchAmt, 0.0f), 12.0f)).store (rise + i);
                    for (size_t i = 0; i < run; ++i)
                        out[i] *= rise[i];
                }
                sound.set (start, len, out);
            });
        };

        // Loudness match first, then the ceiling, so the clip guards the real output
        // and Lard's lifted hits are not shaved off before Auto Gain brings them down.
        auto finish = [&] (Core& k, float* const* data, int num)
        {
            float outRms = dsp::blockRms (juce::AudioBuffer<float> (data, nch, num), num);
            if (k.subOn)
                outRms *= k.addSub (data, nch, num);
            const float gStart = lastGain;
            const float gEnd = (pb (autoGain) ? ag.update (inRms, outRms, n) : 1.0f) * dsp::dbToGain (p (level));
            lastGain = gEnd;
            if (clipStarts)
                k.clip.reset();
            const dsp::LeftRight sound (data, nch);
            dsp::inRuns (num, [&] (int start, int len)
            {
                dsp::Run out;
                for (int i = 0; i < len; ++i)
                    out[(size_t) i] = sound[start + i] * (gStart + (gEnd - gStart) * (float) (start + i + 1) / (float) num);
                if (clipOn) // unity gain below the knee, 0.98 at most (v0.5.0: was +3.5 dB)
                {
                    for (auto& x : out)
                        x = x / 1.47f;
                    k.clip.process (out, len);
                    for (auto& x : out)
                        x = 0.98f * x;
                }
                sound.set (start, len, out);
            });
        };

        const bool useHigh = pi (quality) == 1 && oversampler != nullptr;
        if (useHigh != lastHigh)
        {
            cores[useHigh ? 0 : 1].reset(); // the idle core starts clean next time
            if (useHigh)
                oversampler->reset();
            lastHigh = useHigh;
        }
        if (! useHigh)
        {
            runCore (cores[0], b.getArrayOfWritePointers(), n, sr);
            finish (cores[0], b.getArrayOfWritePointers(), n);
        }
        else
        {
            juce::dsp::AudioBlock<float> block (b.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
            auto up = oversampler->processSamplesUp (block);
            float* ptrs[2] { up.getChannelPointer (0), up.getChannelPointer (nch > 1 ? 1 : 0) };
            runCore (cores[1], ptrs, (int) up.getNumSamples(), sr * 2.0);
            finish (cores[1], ptrs, (int) up.getNumSamples());
            oversampler->processSamplesDown (block);
            if (clipOn) // the filter on the way down can swing a clipped edge a little over
                for (int ch = 0; ch < nch; ++ch)
                    juce::FloatVectorOperations::clip (b.getWritePointer (ch), b.getReadPointer (ch), -1.0f, 1.0f, n);
        }
        const auto& used = cores[useHigh ? 1 : 0];
        subHz.store (used.subOn ? used.sub.getNoteHz() : 0.0f, std::memory_order_relaxed);
        if (metering)
            after.measure (b, nch, n, v.f1, v.f2);
    }

    /** Auto Gain forgets, and the tone of Sub Note turns on: an octave below the note, it depends on that which half of the wave comes first. */
    void rest (const ProcessContext& c) noexcept override
    {
        const int n = c.main.getNumSamples();
        lastGain = (pb (autoGain) ? ag.rest (n) : 1.0f) * dsp::dbToGain (p (level));
        cores[lastHigh ? 1 : 0].rest (lastHigh ? 2 * n : n);
    }

    /** How loud the lows, mids and highs are going in and coming out, in dB below full scale,
        split where Source splits them. Measured only while somebody keeps asking. Any thread. */
    struct BandLevels { std::array<float, 3> in, out; };
    BandLevels getBandLevels() const noexcept
    {
        metersWanted.store (true, std::memory_order_relaxed);
        return { before.read(), after.read() };
    }

    /** The note Sub Note plays now, or 0. Any thread. */
    float getSubHz() const noexcept { return subHz.load (std::memory_order_relaxed); }

    int getLatencySamples() const override
    {
        return pi (quality) == 1 && oversampler != nullptr ? (int) std::round (oversampler->getLatencyInSamples()) : 0;
    }

    juce::String getStatusText() const override
    {
        static const char* names[] = { "Drums", "Bass", "Vocal", "Synth", "Mix bus", "Kick", "Snare", "Hat", "Cymbals" };
        auto text = juce::String (names[juce::jlimit (0, 8, pi (source))]) + ", fat " + juce::String (juce::roundToInt (p (fat)))
                    + " %, grease " + juce::String (juce::roundToInt (p (grease))) + " %";
        if (p (lard) > 0.5f)
            text << ", lard " << juce::roundToInt (p (lard)) << " %";
        if (const float hz = getSubHz(); hz > 0.0f)
            text << ", sub " << juce::roundToInt (hz) << " Hz ("
                 << juce::MidiMessage::getMidiNoteName (juce::roundToInt (69.0f + 12.0f * std::log2 (hz / 440.0f)), true, false, 0) << ")";
        return text;
    }

private:
    using Four = dsp::Four;
    double sr = 44100.0;
    /** Everything that depends on the rate it runs at: one core for Eco, one for High. */
    struct Core
    {
        dsp::Crossover x1, x2, ap2;
        dsp::Adaa<dsp::shapers::Tanh> lowMidSat;
        dsp::Adaa<dsp::shapers::Atan> highSat;
        dsp::Adaa<dsp::shapers::Tanh> lardSat;
        dsp::Adaa<dsp::shapers::Cubic> clip;
        dsp::OnePole subLp, subHp;
        dsp::Compressor squashComp, lardComp;
        dsp::EnvelopeFollower punchFast, punchSlow;
        dsp::SubNote sub;
        dsp::Glide subAmount;
        std::vector<float> subTone; // one block of it
        bool subOn = false;
        dsp::Svf ear, earSub;
        float without = 0.0f, with = 0.0f, earPace = 0.0f;

        void prepare (double rate, juce::uint32 maxBlock, bool oversampled)
        {
            for (auto* sat : { &lowMidSat, &lardSat })
                sat->stepInEarly (true); // each works on part of the sound, or beside it
            highSat.stepInEarly (true);
            clip.stepInEarly (oversampled);
            squashComp.prepare (rate);
            lardComp.prepare (rate);
            sub.prepare (rate);
            subAmount.prepare (rate, 20.0f);
            subTone.assign (maxBlock, 0.0f);
            for (auto* f : { &ear, &earSub }) // how loudness meters hear the lows (ITU-R BS.1770)
                f->setup (dsp::Svf::Type::highPass, rate, 38.0f, 0.5f);
            earPace = -1.0f / (0.4f * (float) rate);
        }
        void reset()
        {
            for (auto* f : { &x1, &x2, &ap2 })
                f->reset();
            lowMidSat.reset(); highSat.reset(); lardSat.reset(); clip.reset();
            subLp.reset(); subHp.reset();
            squashComp.reset(); lardComp.reset();
            punchFast.reset(); punchSlow.reset();
            sub.reset(); subAmount.snap (0.0f);
            subOn = false;
            ear.reset(); earSub.reset();
            without = with = 0.0f;
        }

        /** Adds the sub, and returns how much louder that makes the sound to the ear, which hears
            tones this low far quieter than a level meter shows them. */
        float addSub (float* const* data, int nch, int num) noexcept
        {
            float a = 0.0f, b = 0.0f;
            for (int i = 0; i < num; ++i)
            {
                const float tone = subTone[(size_t) i], heard = earSub.process (tone, 0);
                for (int ch = 0; ch < nch; ++ch)
                {
                    const float dry = ear.process (data[ch][i], ch);
                    a += dry * dry;
                    b += (dry + heard) * (dry + heard);
                    data[ch][i] += tone;
                }
            }
            const float keep = std::exp (earPace * (float) num);
            without = a + keep * (without - a);
            with = b + keep * (with - b);
            return std::sqrt ((with + 1.0e-6f) / (without + 1.0e-6f));
        }

        void rest (int num) noexcept
        {
            if (! subOn)
                return;
            for (int i = 0; i < num; ++i)
                sub.process (0.0f);
            const float keep = std::exp (earPace * (float) num);
            without *= keep;
            with *= keep;
        }
    };

    /** The level of the lows, mids and highs over the last moment. */
    struct BandMeter
    {
        void prepare (double sampleRate) { rate = sampleRate; }
        void reset()
        {
            low.reset();
            high.reset();
            for (auto& s : shown)
                s.store (0.0f);
        }
        void measure (const juce::AudioBuffer<float>& b, int nch, int n, float f1, float f2) noexcept
        {
            low.setCutoff (rate, f1);
            high.setCutoff (rate, f2);
            const float *left = b.getReadPointer (0), *right = b.getReadPointer (nch - 1);
            Four sum[3];
            for (int i = 0; i < n; ++i)
            {
                Four part[3], rest;
                low.split ({ left[i], right[i] }, part[0], rest);
                high.split (rest, part[1], part[2]);
                for (int k = 0; k < 3; ++k)
                    sum[k] += part[k] * part[k];
            }
            const float keep = std::exp (-(float) n / (0.2f * (float) rate));
            for (size_t k = 0; k < 3; ++k)
            {
                float l, r;
                sum[k].store (l, r);
                shown[k].store (keep * shown[k].load (std::memory_order_relaxed) + (1.0f - keep) * (l + r) / (float) (2 * n), std::memory_order_relaxed);
            }
        }
        std::array<float, 3> read() const noexcept
        {
            std::array<float, 3> db;
            for (size_t k = 0; k < 3; ++k)
                db[k] = 0.5f * dsp::gainToDb (shown[k].load (std::memory_order_relaxed));
            return db;
        }

    private:
        dsp::Crossover low, high;
        std::array<std::atomic<float>, 3> shown {};
        double rate = 48000.0;
    };

    std::array<Core, 2> cores;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    bool lastHigh = false;
    dsp::Switch lardOn, ceilingOn;
    dsp::AutoGain ag;
    float lastGain = 1.0f;
    std::atomic<float> subHz { 0.0f };
    BandMeter before, after;
    mutable std::atomic<bool> metersWanted { false };
    int meterFor = 0; // samples left to measure
};

} // namespace afax
