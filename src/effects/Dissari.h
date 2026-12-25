#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"
#include "dsp/Space.h"
#include "CabinetFile.h"

namespace afax
{

/** Räyhääjä — distortion with anti-aliased (ADAA + oversampled) shapers.

    Characters 6-12 model classic pedals and amps by their voicing: an EQ before the
    clipper decides which frequencies get driven hardest, the clipper's curve (soft,
    hard, asymmetric, two stages) sets the harmonics, and an EQ after it shapes the result.
    They are appended to the list so the first six keep their saved index. Cabinet adds a
    speaker-cabinet voicing (resonance, mid shape, steep top roll-off) after the tone,
    or runs the sound through a cabinet recording of the user's own.

    Clean Low splits the lows off before the distortion and adds them back untouched. */
class Dissari final : public EffectBase
{
public:
    Dissari() : EffectBase (EffectId::dissari) {}

    enum P { drive, character, tone, autoGain, bias, dynamics, preHp, postLp, quality, cabinet,
             cleanLow, ownCab, level, // v0.6.0
             numParams };
    enum Character { warmTube, tape, crunch, fuzz, rectify, fold,
                     greenOverdrive, rodent, germanium, triangleFuzz, plexi, britishStack, usClean };
    enum Cabinet { cabOff, cab1x12, cab2x12, cab4x12, cab4x10Bass, cabRadio };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        setGroup ("Distortion");
        addFloat (g, "drive", "Drive", 0.0f, 48.0f, 12.0f, Unit::dB, true);
        addChoice (g, "character", "Character", { "Warm Tube", "Tape", "Crunch", "Fuzz", "Rectify", "Fold",
                                                    "Green Overdrive", "Rodent Distortion", "Germanium Fuzz", "Triangle Fuzz",
                                                    "Plexi Crunch", "British Stack", "US Clean Amp" }, 0, true);
        setGroup ("Tone");
        addFloat (g, "tone", "Tone", -100.0f, 100.0f, 0.0f, Unit::percent, true);
        setGroup ("Distortion");
        addBool (g, "autogain", "Auto Gain", true, true);
        addFloat (g, "bias", "Bias", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addFloat (g, "dynamics", "Dynamic Drive", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        setGroup ("Tone");
        addFloat (g, "prehp", "Pre High-Pass", 20.0f, 1000.0f, 20.0f, Unit::Hz, false, 120.0f);
        addFloat (g, "postlp", "Post Low-Pass", 1000.0f, 20000.0f, 20000.0f, Unit::Hz, false, 6000.0f);
        setGroup ("Distortion");
        addChoice (g, "quality", "Quality", { "Good (2x)", "Best (4x)" }, 0, false);
        setGroup ("Cabinet");
        addChoice (g, "cabinet", "Cabinet", { "Off", "1x12 Open Back", "2x12 Vintage", "4x12 British",
                                                "4x10 Bass", "Radio Speaker" }, 0, true);
        // v0.6.0 (appended). Own Cabinet is a switch of its own, not another choice in the
        // list, so automation recorded on Cabinet keeps pointing at the same speaker.
        setVersionHint (2);
        setGroup ("Tone");
        addFloat (g, "cleanlow", "Clean Low", 20.0f, 500.0f, 20.0f, Unit::HzOrOff, true, 120.0f);
        setGroup ("Cabinet");
        addBool (g, "owncab", "Own Cabinet", false, false);
        setGroup ("Distortion");
        addFloat (g, "level", "Level", -24.0f, 12.0f, 0.0f, Unit::dB, true);
        orderUiGroups ({ "Distortion", "Tone", "Cabinet" });
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        using OS = juce::dsp::Oversampling<float>;
        os2 = std::make_unique<OS> (spec.numChannels, 1, OS::filterHalfBandPolyphaseIIR, true, true);
        os4 = std::make_unique<OS> (spec.numChannels, 2, OS::filterHalfBandPolyphaseIIR, true, true);
        os2->initProcessing (spec.maximumBlockSize);
        os4->initProcessing (spec.maximumBlockSize);
        latency.store (juce::roundToInt ((pi (quality) == 1 ? *os4 : *os2).getLatencyInSamples())); // right before the first block
        autoGainState.prepare (sr);
        lowDelay.setMaxSamples (256, 2);
        lowBand.setSize (2, (int) spec.maximumBlockSize);
        cleanNow.prepare (sr, 15.0f);
        tanhS.stepInEarly (true); atanS.stepInEarly (true); cubicS.stepInEarly (true); // they always run oversampled
        hardS.stepInEarly (true); foldS.stepInEarly (true);
        ownCabinet.prepare (spec);
    }

    void release() override
    {
        ownCabinet.release();
        lowDelay.release();
        lowBand.setSize (0, 0);
        os2.reset();
        os4.reset();
    }

    void reset() override
    {
        if (os2) os2->reset();
        if (os4) os4->reset();
        tanhS.reset(); atanS.reset(); cubicS.reset(); hardS.reset(); foldS.reset();
        pre.reset(); post.reset(); lowShelf.reset(); highShelf.reset(); dc.reset(); envF.reset();
        clearVoice();
        clearCabinet();
        clearLowBand();
        ownCabinet.reset();
        fresh = true;
        outLevel.reset();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const bool cleaning = takeLowBand (b, n, nch);
        const float inRms = dsp::blockRms (b, n);
        const dsp::LeftRight sound (b, nch);

        // Whatever stood still until now starts empty (D102).
        const float hp = p (preHp);
        if (preOn.starts (hp > 21.0f))
            pre.reset();
        if (hp > 21.0f)
        {
            pre.setup (true, sr, hp, 2);
            dsp::CutFilter::Both cut (pre);
            for (int i = 0; i < n; ++i)
                sound.set (i, cut.process (sound[i]));
        }

        const int character_ = pi (character);
        const auto& vc = voicing (character_);
        const bool voiced = character_ >= greenOverdrive;
        if (voiceOn.starts (voiced))
            clearVoice();
        if (voiced)
        {
            voicePreLow.setup (dsp::Svf::Type::lowShelf, sr, vc.preLowHz, 0.6f, vc.preLowDb);
            voicePreHigh.setup (dsp::Svf::Type::highShelf, sr, 2000.0f, 0.6f, vc.preHighDb);
            dsp::Svf::Both low (voicePreLow), high (voicePreHigh);
            for (int i = 0; i < n; ++i)
                sound.set (i, high.process (low.process (sound[i])));
        }

        const bool best = pi (quality) == 1;
        auto& os = best ? *os4 : *os2;
        if (lastQuality.changes (best))
            os.reset();
        latency.store (juce::roundToInt (os.getLatencyInSamples()));

        juce::dsp::AudioBlock<float> block (b.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
        auto up = os.processSamplesUp (block);

        const float driveGain = dsp::dbToGain (p (drive)) * (voiced ? vc.gain : 1.0f);
        const float biasAmt = p (bias) / 100.0f;
        const float dyn = p (dynamics) / 100.0f;
        envF.setup (sr * (double) os.getOversamplingFactor(), 5.0f, 80.0f);

        float* const upper[2] { up.getChannelPointer (0), up.getChannelPointer (nch > 1 ? 1 : 0) };
        const dsp::LeftRight fast (upper, nch);
        const auto asItIs = [] (Four v) { return v; };
        auto distort = [&] (auto& curve, auto&& before, auto&& after)
        {
            if (lastCharacter.changes (character_))
                curve.reset();
            curve.leanTo (before (0.0f));
            dsp::EnvelopeFollower::Both loudness (envF);
            dsp::inRuns ((int) up.getNumSamples(), [&] (int start, int len)
            {
                dsp::Run v;
                for (int i = 0; i < len; ++i)
                {
                    const Four x = fast[start + i];
                    Four d = driveGain;
                    if (dyn > 0.0f)
                        d *= 1.0f + dyn * 3.0f * (loudness.process (abs (x)) - 0.1f);
                    v[(size_t) i] = before (x * max (0.1f, d));
                }
                curve.process (v, len);
                for (int i = 0; i < len; ++i)
                    fast.set (start + i, after (v[(size_t) i]));
            });
        };
        // A bias makes the curve lopsided, for even harmonics; what it adds on its own is taken off again.
        auto leaning = [&] (float push, float lean)
        {
            distort (tanhS, [&] (Four v) { return v * push + lean; }, [still = std::tanh (lean)] (Four y) { return y - still; });
        };
        switch (character_)
        {
            case 0: leaning (1.0f, biasAmt * 0.5f); break;
            case 1: distort (atanS, asItIs, asItIs); break;
            case 2: distort (cubicS, [] (Four v) { return v * 0.7f; }, asItIs); break;
            case 3:
            {
                const float lean = 0.2f + biasAmt * 0.5f;
                distort (hardS, [&] (Four v) { return v * 2.0f + lean; }, [&] (Four y) { return y - lean; });
                break;
            }
            case 4: distort (tanhS, asItIs, [turned = 0.5f + 0.5f * biasAmt] (Four y) { return y + turned * (abs (y) - y); }); break;
            case 5: distort (foldS, [&] (Four v) { return v * 1.5707963f + biasAmt; }, [still = dsp::shapers::SineFold::at (biasAmt).y] (Four y) { return y - still; }); break;
            case greenOverdrive: distort (atanS, asItIs, asItIs); break;                                      // diodes in the feedback loop: soft, symmetric
            case rodent:         distort (hardS, [] (Four v) { return v * 1.5f; }, asItIs); break;            // diodes to ground after a big gain: hard
            case germanium:      leaning (1.5f, 0.35f + biasAmt * 0.4f); break;                               // starved transistor: asymmetric, even harmonics
            case triangleFuzz:   distort (tanhS, [] (Four v) { return v * 1.5f; }, [] (Four y) { return tanhOf (2.5f * y); }); break; // two clipping stages in a row
            case plexi:          leaning (1.0f, 0.15f + biasAmt * 0.3f); break;
            case britishStack:                                                                                // cascaded preamp stages
            {
                const float lean = 0.2f + biasAmt * 0.3f, still = std::tanh (lean);
                distort (tanhS, [&] (Four v) { return v * 1.2f + lean; }, [&] (Four y) { return tanhOf (2.0f * (y - still)); });
                break;
            }
            case usClean:        distort (cubicS, [] (Four v) { return v * 0.5f; }, asItIs); break;           // lots of headroom, breaks up late
            default:             up.clear(); break;
        }
        os.processSamplesDown (block);

        // Post: DC blocker, tone tilt around 800 Hz, optional low-pass.
        const float t = p (tone) / 100.0f;
        lowShelf.setup (dsp::Svf::Type::lowShelf, sr, 800.0f, 0.5f, -6.0f * t);
        highShelf.setup (dsp::Svf::Type::highShelf, sr, 800.0f, 0.5f, 6.0f * t);
        dc.setCutoff (sr, 12.0f);
        const float lp = p (postLp);
        const bool useLp = lp < 19900.0f;
        if (postOn.starts (useLp))
            post.reset();
        if (useLp)
            post.setup (false, sr, lp, 2);
        const bool tilted = std::abs (t) > 0.01f;
        if (toneOn.starts (tilted))
        {
            lowShelf.reset();
            highShelf.reset();
        }

        {
            dsp::OnePole::Both centre (dc);
            dsp::Svf::Both low (lowShelf), high (highShelf);
            dsp::CutFilter::Both top (post);
            for (int i = 0; i < n; ++i)
            {
                Four v = centre.highPass (sound[i]);
                if (tilted)
                    v = high.process (low.process (v));
                if (useLp)
                    v = top.process (v);
                sound.set (i, v);
            }
        }

        if (voiced)
        {
            voicePostLow.setup (dsp::Svf::Type::lowShelf, sr, vc.preLowHz, 0.6f, vc.postLowDb);
            voicePostMid.setup (dsp::Svf::Type::bell, sr, vc.midHz, vc.midQ, vc.midDb);
            voicePostMid2.setup (dsp::Svf::Type::bell, sr, 2800.0f, 0.8f, vc.presenceDb);
            voiceLp.setup (false, sr, vc.lpHz, 2);
            dsp::Svf::Both low (voicePostLow), mid (voicePostMid), mid2 (voicePostMid2);
            dsp::CutFilter::Both top (voiceLp);
            for (int i = 0; i < n; ++i)
                sound.set (i, top.process (mid2.process (mid.process (low.process (sound[i])))));
        }

        const int cab = pi (cabinet);
        if (ownCabOn.starts (pb (ownCab)))
            ownCabinet.reset();
        const bool own = pb (ownCab) && ownCabinet.process (b, n, nch);
        const bool usesCab = cab != cabOff && ! own;
        if (cabOn.starts (usesCab))
            clearCabinet();
        if (usesCab)
        {
            const auto& cv = cabinetVoicing (cab);
            cabHp.setup (true, sr, cv.hpHz, 2);
            cabLp.setup (false, sr, cv.lpHz, 4);
            for (size_t k = 0; k < cabBell.size(); ++k)
                cabBell[k].setup (dsp::Svf::Type::bell, sr, cv.bell[k].hz, cv.bell[k].q, cv.bell[k].db);
            dsp::CutFilter::Both bottom (cabHp), top (cabLp);
            dsp::Svf::Both bell0 (cabBell[0]), bell1 (cabBell[1]), bell2 (cabBell[2]);
            for (int i = 0; i < n; ++i)
                sound.set (i, top.process (bell2.process (bell1.process (bell0.process (bottom.process (sound[i]))))));
        }

        if (pb (autoGain))
        {
            const float g = autoGainState.update (inRms, dsp::blockRms (b, n), n);
            b.applyGain (0, n, g);
        }
        if (cleaning)
            returnLowBand (b, n, nch);
        outLevel.apply (b, n, nch, p (level));
    }

    void rest (const ProcessContext& c) noexcept override
    {
        if (pb (autoGain))
            autoGainState.rest (c.main.getNumSamples());
    }

    void messageThreadTick (juce::AudioProcessorValueTreeState& state) override { ownCabinet.tick (state); }
    /** The user's cabinet recording (message thread). */
    CabinetFile& getOwnCabinet() noexcept { return ownCabinet; }
    bool isWarning() const override { return pb (ownCab) && ! ownCabinet.isLoaded(); }

    int getLatencySamples() const override { return latency.load(); }
    bool changedInV1() const noexcept override { return true; }
    int getCrossovers (float* hz) const noexcept override
    {
        hz[0] = p (cleanLow);
        return ! isFromBeforeV1() && hz[0] > 20.05f ? 1 : 0;
    }

    juce::String getStatusText() const override
    {
        static const char* cabs[] = { "", "1x12", "2x12", "4x12", "4x10 Bass", "Radio" };
        const auto names = juce::StringArray { "Warm Tube", "Tape", "Crunch", "Fuzz", "Rectify", "Fold", "Green OD",
                                               "Rodent", "Germanium", "Triangle Fuzz", "Plexi", "British Stack", "US Clean" };
        auto text = names[juce::jlimit (0, names.size() - 1, pi (character))] + ", " + juce::String (p (drive), 1) + " dB";
        const int cab = pi (cabinet);
        if (isWarning())
            return "No cabinet file loaded";
        if (pb (ownCab))
            text << " into own cabinet";
        else if (cab > 0 && cab < 6)
            text << " into " << cabs[cab];
        return text;
    }

private:
    using Four = dsp::Four;
    struct Voicing
    {
        float preLowHz, preLowDb, preHighDb, postLowDb, midHz, midDb, midQ, presenceDb, lpHz, gain;
    };

    static const Voicing& voicing (int character) noexcept
    {
        //                                  preLowHz preLow preHigh postLow  midHz  midDb midQ presence  lpHz    gain
        static const Voicing table[] = {
            /* green overdrive */         { 720.0f, -12.0f,  0.0f,   8.0f,   900.0f,  3.0f, 0.7f,  0.0f, 4500.0f, 2.0f },
            /* rodent distortion */       { 300.0f,  -6.0f,  2.0f,   3.0f,  1200.0f,  1.0f, 0.7f, -2.0f, 3000.0f, 3.0f },
            /* germanium fuzz */          { 200.0f,  -3.0f,  0.0f,   2.0f,   800.0f,  1.0f, 0.7f,  0.0f, 5500.0f, 3.0f },
            /* triangle fuzz */           { 150.0f,   0.0f,  0.0f,   2.0f,  1000.0f, -9.0f, 0.6f,  1.0f, 6000.0f, 2.5f },
            /* plexi crunch */            { 200.0f,  -6.0f,  4.0f,   3.0f,   700.0f,  2.0f, 0.8f,  2.0f, 7000.0f, 1.5f },
            /* british stack */           { 250.0f,  -9.0f,  6.0f,   5.0f,   500.0f, -4.0f, 0.8f,  3.0f, 6500.0f, 2.0f },
            /* us clean amp */            { 120.0f,   0.0f,  2.0f,   1.0f,   450.0f, -5.0f, 0.7f,  2.0f, 9000.0f, 1.0f },
        };
        return table[juce::jlimit (0, 6, character - greenOverdrive)];
    }

    struct CabinetVoicing
    {
        float hpHz, lpHz;
        struct Bell { float hz, db, q; } bell[3];
    };

    static const CabinetVoicing& cabinetVoicing (int cab) noexcept
    {
        static const CabinetVoicing table[] = {
            /* 1x12 open back */ {  90.0f, 5500.0f, { { 120.0f,  1.0f, 1.0f }, {  400.0f, -3.0f, 0.8f }, { 2500.0f, 3.0f, 1.0f } } },
            /* 2x12 vintage */   {  80.0f, 5000.0f, { { 120.0f,  2.0f, 1.0f }, {  600.0f, -2.0f, 0.8f }, { 2000.0f, 4.0f, 1.0f } } },
            /* 4x12 british */   {  70.0f, 4800.0f, { { 100.0f,  4.0f, 1.2f }, {  500.0f, -4.0f, 0.8f }, { 3000.0f, 5.0f, 1.2f } } },
            /* 4x10 bass */      {  40.0f, 4000.0f, { {  80.0f,  3.0f, 0.9f }, {  700.0f, -2.0f, 0.7f }, { 1500.0f, 2.0f, 0.9f } } },
            /* radio speaker */  { 300.0f, 3500.0f, { { 400.0f,  2.0f, 1.0f }, { 1500.0f,  6.0f, 1.0f }, { 2600.0f, 2.0f, 1.5f } } },
        };
        return table[juce::jlimit (0, 4, cab - 1)];
    }

    /** Splits the lows off the sound, before anything else touches it. */
    bool takeLowBand (juce::AudioBuffer<float>& b, int n, int nch) noexcept
    {
        const float hz = p (cleanLow), to = hz > 20.05f ? 1.0f : 0.0f;
        if (fresh)
            cleanNow.snap (to);
        fresh = false;
        if (! cleanNow.active (to))
        {
            if (wasCleaning)
                clearLowBand();
            wasCleaning = false;
            return false;
        }
        wasCleaning = true;
        if (to > 0.0f)
            split.setCutoff (sr, hz);
        const dsp::LeftRight sound (b, nch), lows (lowBand, nch);
        for (int i = 0; i < n; ++i)
        {
            const float amount = cleanNow.next (to);
            const Four x = sound[i];
            Four lo, hi;
            split.split (x, lo, hi);
            lows.set (i, amount * lo);
            sound.set (i, x + amount * (hi - x));
        }
        return true;
    }

    /** Adds the clean lows back, delayed as much as the oversampling delayed the rest. */
    void returnLowBand (juce::AudioBuffer<float>& b, int n, int nch) noexcept
    {
        const int late = latency.load();
        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < nch; ++ch)
            {
                lowDelay.push (ch, lowBand.getReadPointer (ch)[i]);
                b.getWritePointer (ch)[i] += lowDelay.readInt (ch, late);
            }
            lowDelay.advance();
        }
    }

    void clearVoice() noexcept
    {
        voicePreLow.reset(); voicePreHigh.reset(); voicePostLow.reset(); voicePostMid.reset(); voicePostMid2.reset(); voiceLp.reset();
    }
    void clearCabinet() noexcept
    {
        cabHp.reset(); cabLp.reset();
        for (auto& f : cabBell) f.reset();
    }
    void clearLowBand() noexcept
    {
        split.reset();
        lowDelay.clear();
    }

    double sr = 44100.0;
    dsp::Crossover split;
    dsp::DelayLine lowDelay;
    juce::AudioBuffer<float> lowBand;
    dsp::Glide cleanNow;
    bool fresh = true, wasCleaning = false;
    dsp::Switch preOn, voiceOn, lastCharacter, lastQuality, toneOn, postOn, ownCabOn, cabOn;
    dsp::OutLevel outLevel;
    CabinetFile ownCabinet;
    std::unique_ptr<juce::dsp::Oversampling<float>> os2, os4;
    dsp::Adaa<dsp::shapers::Tanh> tanhS;
    dsp::Adaa<dsp::shapers::Atan> atanS;
    dsp::Adaa<dsp::shapers::Cubic> cubicS;
    dsp::Adaa<dsp::shapers::HardClip> hardS;
    dsp::Adaa<dsp::shapers::SineFold> foldS;
    dsp::CutFilter pre, post;
    dsp::Svf lowShelf, highShelf;
    dsp::Svf voicePreLow, voicePreHigh, voicePostLow, voicePostMid, voicePostMid2;
    dsp::CutFilter voiceLp, cabHp, cabLp;
    std::array<dsp::Svf, 3> cabBell;
    dsp::OnePole dc;
    dsp::EnvelopeFollower envF;
    dsp::AutoGain autoGainState;
    std::atomic<int> latency { 0 };
};

} // namespace afax
