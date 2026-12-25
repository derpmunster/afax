#pragma once

#include "EffectBase.h"
#include "dsp/Dynamics.h"
#include "dsp/Space.h"

namespace afax
{

/** MultiKompro — 3-band compressor with downward and upward ("both ways") compression
    on phase-coherent Linkwitz-Riley crossovers. Density pulls every band towards its own
    average level from both sides, so it needs no threshold and keeps the tone. */
class Moltibandi final : public EffectBase
{
public:
    Moltibandi() : EffectBase (EffectId::moltibandi) {}

    static constexpr int numBands = 3;
    enum P { lowAmount, midAmount, highAmount, speed, upward, lowX, highX,
             lowThr, lowGain, midThr, midGain, highThr, highGain,
             autoGain, scSource,                       // v0.5.0
             lowSolo, midSolo, highSolo, lowBypass, midBypass, highBypass, // v0.6.0
             density, lowAttack, midAttack, highAttack, lowRelease, midRelease, highRelease,
             numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        setGroup ("Main");
        addFloat (g, "lowamount", "Low Amount", 0.0f, 100.0f, 30.0f, Unit::percent, true);
        addFloat (g, "midamount", "Mid Amount", 0.0f, 100.0f, 30.0f, Unit::percent, true);
        addFloat (g, "highamount", "High Amount", 0.0f, 100.0f, 30.0f, Unit::percent, true);
        addFloat (g, "speed", "Speed", 0.0f, 100.0f, 50.0f, Unit::percent, true);
        addFloat (g, "upward", "Upward", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        setGroup ("Crossovers");
        addFloat (g, "lowx", "Low/Mid", 40.0f, 1000.0f, 200.0f, Unit::Hz, false, 200.0f);
        addFloat (g, "highx", "Mid/High", 1000.0f, 12000.0f, 3000.0f, Unit::Hz, false, 3000.0f);
        setGroup ("Low band");
        addFloat (g, "lowthr", "Low Threshold", -60.0f, 0.0f, -24.0f, Unit::dB, false);
        addFloat (g, "lowgain", "Low Gain", -12.0f, 12.0f, 0.0f, Unit::dB, false);
        setGroup ("Mid band");
        addFloat (g, "midthr", "Mid Threshold", -60.0f, 0.0f, -24.0f, Unit::dB, false);
        addFloat (g, "midgain", "Mid Gain", -12.0f, 12.0f, 0.0f, Unit::dB, false);
        setGroup ("High band");
        addFloat (g, "highthr", "High Threshold", -60.0f, 0.0f, -24.0f, Unit::dB, false);
        addFloat (g, "highgain", "High Gain", -12.0f, 12.0f, 0.0f, Unit::dB, false);
        // v0.5.0 (appended). Projects saved before 0.5.0 load with Auto Gain off (see legacyDefaults).
        setGroup ("Main");
        addBool (g, "autogain", "Auto Gain", true, true);
        setGroup ("Sidechain");
        addChoice (g, "scsource", "Sidechain", { "Internal", "External" }, 0, false);
        // v0.6.0 (appended).
        setVersionHint (2);
        const char* bandGroups[numBands] { "Low band", "Mid band", "High band" };
        const char* bandIds[numBands] { "low", "mid", "high" };
        const char* labels[numBands] { "Low", "Mid", "High" };
        for (int k = 0; k < numBands; ++k)
        {
            setGroup (bandGroups[k]);
            addBool (g, juce::String (bandIds[k]) + "solo", juce::String (labels[k]) + " Solo", false, false);
        }
        for (int k = 0; k < numBands; ++k)
        {
            setGroup (bandGroups[k]);
            addBool (g, juce::String (bandIds[k]) + "bypass", juce::String (labels[k]) + " Bypass", false, false);
        }
        setGroup ("Main");
        addFloat (g, "density", "Density", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        for (const bool isAttack : { true, false })
            for (int k = 0; k < numBands; ++k)
            {
                setGroup (bandGroups[k]);
                addFloat (g, juce::String (bandIds[k]) + (isAttack ? "attack" : "release"),
                          juce::String (labels[k]) + (isAttack ? " Attack" : " Release"), 0.1f, 10.0f, 1.0f, Unit::x, false, 1.0f);
            }
        orderUiGroups ({ "Main", "Crossovers", "Low band", "Mid band", "High band", "Sidechain" });
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        ag.prepare (sr, 0.4f, 300.0f);
        densityNow.prepare (sr, 20.0f);
        reduction.assign (spec.maximumBlockSize, 0.0f);
    }

    void release() override { reduction = {}; }

    void reset() override
    {
        for (auto* f : { &x1, &x2, &ap2, &k1, &k2, &kap2 })
            f->reset();
        env = gainDb = 0.0f;
        bandOut = -1.0f;
        lastGain = 1.0f;
        fresh = true;
        clearDensity();
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const float inRms = dsp::blockRms (b, n);

        const float f1 = p (lowX);
        const float f2 = dsp::belowNyquist (std::max (p (highX), f1 * 1.5f), sr);
        x1.setCutoff (sr, f1);
        x2.setCutoff (sr, f2);
        ap2.setCutoff (sr, f2);

        // External key: split it with its own crossovers so each band listens to the
        // same band of the key (kick ducks the lows, vocal ducks the mids).
        // External listens only to the key: with no key connected, nothing is compressed.
        const bool external = pi (scSource) == 1;
        keyWatch.update (external, c.sidechain, n, sr);
        const int kch = external && c.sidechain != nullptr ? std::min (2, c.sidechain->getNumChannels()) : 0;
        const float* key[2] {};
        if (kch > 0)
        {
            k1.setCutoff (sr, f1);
            k2.setCutoff (sr, f2);
            kap2.setCutoff (sr, f2);
            key[0] = c.sidechain->getReadPointer (0);
            key[1] = c.sidechain->getReadPointer (kch - 1);
        }

        const float sp = p (speed) / 100.0f;
        const float attackMs = 30.0f * std::pow (1.0f / 30.0f, sp);   // 30 ms .. 1 ms
        const float releaseMs = 400.0f * std::pow (0.1f, sp);         // 400 ms .. 40 ms
        // From here on, the three bands sit side by side in the first three of Four.
        auto perBand = [] (auto&& of) { return Four (of (0), of (1), of (2), 0.0f); };
        // Speed sets the pace of all three bands; each band can then be slower or faster.
        auto pace = [&] (bool attack, float part)
        {
            return perBand ([&] (int k)
            {
                const float ms = attack ? std::max (0.1f, attackMs * p (lowAttack + k)) : std::max (5.0f, releaseMs * p (lowRelease + k));
                return dsp::msToCoeff (ms * part, sr);
            });
        };
        const Four envAtt = pace (true, 0.5f), envRel = pace (false, 0.5f), gAtt = pace (true, 1.0f), gRel = pace (false, 1.0f);

        const Four amount = perBand ([&] (int k) { return p (std::array { lowAmount, midAmount, highAmount }[(size_t) k]) / 100.0f; });
        const Four thr = perBand ([&] (int k) { return p (std::array { lowThr, midThr, highThr }[(size_t) k]); });
        const Four makeup = perBand ([&] (int k) { return p (std::array { lowGain, midGain, highGain }[(size_t) k]); });
        const Four squash = 1.0f - 1.0f / (1.0f + amount * 7.0f);
        const float up = p (upward) / 100.0f;

        // Solo and Bypass per band, faded over a few milliseconds.
        const bool anySolo = pb (lowSolo) || pb (midSolo) || pb (highSolo);
        const Four outTo = perBand ([&] (int k) { return ! anySolo || pb (lowSolo + k) ? 1.0f : 0.0f; });
        const Four workTo = perBand ([&] (int k) { return pb (lowBypass + k) ? 0.0f : 1.0f; });
        const float fadeC = dsp::msToCoeff (3.0f, sr);
        if (bandOut.first() < 0.0f) // first block
        {
            bandOut = outTo;
            bandWork = workTo;
        }
        double allLeft = 0.0, allRight = 0.0; // power of all three bands together, so Solo doesn't upset Auto Gain

        const float densityTo = p (density) / 100.0f;
        if (fresh)
            densityNow.snap (densityTo);
        fresh = false;
        const bool dense = densityNow.active (densityTo);
        if (! dense && wasDense)
            clearDensity();
        wasDense = dense;

        // The louder side of each band.
        auto peaks = [] (Four low, Four mid, Four high) { return Four (louder (low), louder (mid), louder (high), 0.0f); };

        const dsp::LeftRight sound (b, nch);
        Four blockGr = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            Four low, rest, mid, high;
            x1.split (sound[i], low, rest);
            x2.split (rest, mid, high);
            low = ap2.allPass (low); // keep the low band phase-aligned with mid + high

            Four level = 0.0f;
            if (kch > 0)
            {
                Four keyLow, keyRest, keyMid, keyHigh;
                k1.split ({ key[0][i], key[1][i] }, keyLow, keyRest);
                k2.split (keyRest, keyMid, keyHigh);
                level = peaks (kap2.allPass (keyLow), keyMid, keyHigh);
            }
            else if (! external)
                level = peaks (low, mid, high);

            env = level + choose (level > env, envAtt, envRel) * (env - level);
            const Four db = dsp::gainToDb (env), under = thr - db;
            Four target = 0.0f;
            if (up > 0.0f)
                target = choose (db > -80.0f, min (under * up * 0.5f * amount, 12.0f) * min (max ((db + 70.0f) / 20.0f, 0.0f), 1.0f), 0.0f);
            target = choose (db > thr, under * squash, target);
            gainDb = target + choose (target < gainDb, gAtt, gRel) * (gainDb - target);

            const Four total = dense ? gainDb + densityDb (db, gainDb, densityNow.next (densityTo), gAtt, gRel) : gainDb;
            blockGr = choose (abs (total) > abs (blockGr), total, blockGr); // the biggest move, up or down
            bandWork = workTo + fadeC * (bandWork - workTo);
            bandOut = outTo + fadeC * (bandOut - outTo);

            float moved[4], gain[4], out[4];
            total.store (moved);
            (1.0f + bandWork * (dsp::dbToGain (total + makeup) - 1.0f)).store (gain);
            bandOut.store (out);
            reduction[(size_t) i] = std::min ({ 0.0f, moved[0], moved[1], moved[2] });
            low *= gain[0];
            mid *= gain[1];
            high *= gain[2];

            float all[2];
            (low + mid + high).store (all[0], all[1]);
            allLeft += (double) all[0] * all[0];
            allRight += (double) all[1] * all[1];
            sound.set (i, out[0] * low + out[1] * mid + out[2] * high);
        }
        const double allBands = nch > 1 ? allLeft + allRight : allLeft;

        // Auto Gain (v0.5.0): keep the output as loud as the input, so the
        // compression is judged by its sound, not by being quieter.
        const float gStart = lastGain;
        const float gEnd = pb (autoGain) ? ag.update (inRms, (float) std::sqrt (allBands / std::max (1, n * nch)), n) : 1.0f;
        lastGain = gEnd;
        if (std::abs (gStart - 1.0f) > 1.0e-6f || std::abs (gEnd - 1.0f) > 1.0e-6f)
        {
            // Beyond 18 dB, Auto Gain only makes up for reduction that is happening right now,
            // so the first hit after a pause can't jump out by the whole amount.
            const bool deep = std::max (gStart, gEnd) > 8.0f;
            for (int i = 0; i < n; ++i)
            {
                float g = gStart + (gEnd - gStart) * (float) (i + 1) / (float) n;
                if (deep)
                    g = std::min (g, 8.0f * dsp::dbToGain (-reduction[(size_t) i]));
                for (int ch = 0; ch < nch; ++ch)
                    b.getWritePointer (ch)[i] *= g;
            }
        }

        float worst = 0.0f, biggest[4];
        blockGr.store (biggest);
        for (int k = 0; k < numBands; ++k)
        {
            const float gr = pb (lowBypass + k) ? 0.0f : -biggest[k];
            bandGr[(size_t) k].store (gr);
            worst = std::max (worst, gr);
        }
        grNow.store (worst);
    }

    bool canRest() const noexcept override
    {
        return dsp::largest (env) < 1.0e-5f && dsp::largest (dsp::abs (gainDb) + dsp::abs (densityGain)) < 1.0e-6f; // long releases take their time
    }
    void rest (const ProcessContext& c) noexcept override
    {
        if (pb (autoGain))
            lastGain = ag.rest (c.main.getNumSamples());
    }

    bool usesSidechain() const override { return true; }
    bool changedInV1() const noexcept override { return true; }
    int getCrossovers (float* hz) const noexcept override
    {
        if (isFromBeforeV1())
            return 0;
        hz[0] = p (lowX);
        hz[1] = dsp::belowNyquist (std::max (p (highX), hz[0] * 1.5f), sr);
        return 2;
    }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }
    int getNumGainReductionBands() const override { return numBands; }
    float getBandGainReductionDb (int k) const override { return bandGr[(size_t) k].load(); }
    juce::String getGainReductionBandName (int k) const override { return k == 0 ? "L" : (k == 1 ? "M" : "H"); }
    bool isWarning() const override { return keyWatch.isMissing(); }
    juce::String getStatusText() const override
    {
        if (keyWatch.isMissing())
            return "No key: route a sidechain in";
        auto change = [this] (int k) // upward compression lifts a band, so the sign can go both ways
        {
            const float db = -bandGr[(size_t) k].load();
            return std::abs (db) < 0.05f ? juce::String ("0.0") : (db > 0.0f ? "+" : "") + juce::String (db, 1);
        };
        return "Low " + change (0) + ", mid " + change (1) + ", high " + change (2) + " dB";
    }

private:
    using Four = dsp::Four;

    /** Density: how far each band moves towards its own average level (dB). The average
        follows the loud parts only, so pauses don't pull it down. */
    Four densityDb (Four levelDb, Four compressedBy, float amountNow, Four attC, Four relC) noexcept
    {
        const Four now = levelDb + compressedBy;
        const auto counts = (levelDb > -70.0f) & ((averaged < 1.0f) | (now > average - 25.0f));
        averaged = choose (counts, min (averaged + 1.0f, (float) (int) (3.0 * sr)), averaged); // three seconds at most
        average = choose (counts, average + (now - average) / averaged, average);
        const Four away = now - average;
        const Four audible = min (max ((levelDb + 75.0f) / 20.0f, 0.0f), 1.0f);
        const Four down = max (-0.75f * amountNow * away, -18.0f);
        // Lift quiet detail, but leave the noise floor where it is.
        const Four lift = min (-0.6f * amountNow * away, 15.0f) * audible * min (max ((away + 45.0f) / 15.0f, 0.0f), 1.0f);
        const Four to = choose (away > 0.0f, down, lift);
        densityGain = to + choose (to < densityGain, attC, relC) * (densityGain - to);
        // Attack is quicker than release, which leaves a band a little low on average, lows more
        // than highs. Taking that average out is what keeps the tone.
        densityBias = choose (counts, densityBias + (densityGain - densityBias) / averaged, densityBias);
        return densityGain - densityBias * audible;
    }

    void clearDensity() noexcept { average = averaged = densityGain = densityBias = 0.0f; }

    double sr = 44100.0;
    dsp::Glide densityNow;
    Four average, averaged, densityGain, densityBias;
    bool fresh = true, wasDense = false;
    std::vector<float> reduction;
    dsp::Crossover x1, x2, ap2, k1, k2, kap2;
    dsp::AutoGain ag;
    float lastGain = 1.0f;
    Four env, gainDb, bandOut { -1.0f }, bandWork { 1.0f };
    dsp::KeyWatch keyWatch;
    std::array<std::atomic<float>, numBands> bandGr {};
    std::atomic<float> grNow { 0.0f };
};

} // namespace afax
