#pragma once

#include "EffectBase.h"
#include "dsp/ClassicCompressors.h"
#include "dsp/Dynamics.h"
#include "dsp/Space.h"

namespace afax
{

/** PaineKompura — single-band compressor in the spirit of FL Pressure.
    The first five characters are one engine with different numbers. The six after them (D118) are models of
    studio classics with an engine of their own, dsp::ClassicCompressor. */
class Presoori final : public EffectBase
{
public:
    Presoori() : EffectBase (EffectId::presoori) {}

    enum P { threshold, ratio, attack, releaseTime, makeup, character,
             knee, autoMakeup, autoRelease, rmsBlend, link, lookahead, scSource, scHighPass, saturation,
             punch, scListen, // v0.6.0
             tubeTime, midSide, // after v1.3.0
             numParams };

    static constexpr int firstClassic = 5; // in the Character list

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        setGroup ("Compress");
        addFloat (g, "threshold", "Threshold", -60.0f, 0.0f, -18.0f, Unit::dB, true);
        addFloat (g, "ratio", "Ratio", 1.0f, 20.0f, 4.0f, Unit::ratio, true, 4.0f);
        addFloat (g, "attack", "Attack", 0.05f, 200.0f, 10.0f, Unit::ms, true, 10.0f);
        addFloat (g, "release", "Release", 5.0f, 2000.0f, 120.0f, Unit::ms, true, 150.0f);
        setGroup ("Output");
        addFloat (g, "makeup", "Gain", -12.0f, 24.0f, 0.0f, Unit::dB, true);
        setGroup ("Compress");
        addChoice (g, "character", "Character", { "Clean", "Opto", "FET", "VCA", "Vari-Mu",
                                               "Tube Opto", "All Buttons", "Tube Bus", "Diode Bridge", "Console Bus", "Talkback Smash" }, 0, true, firstClassic);
        addFloat (g, "knee", "Knee", 0.0f, 24.0f, 6.0f, Unit::dB, false);
        setGroup ("Output");
        addBool (g, "automakeup", "Auto Gain", true, false);
        setGroup ("Timing");
        addBool (g, "autorelease", "Auto Release", false, false);
        setGroup ("Listens to");
        addFloat (g, "rms", "Peak/RMS", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        addFloat (g, "link", "Stereo Link", 0.0f, 100.0f, 100.0f, Unit::percent, false);
        setGroup ("Timing");
        addFloat (g, "lookahead", "Lookahead", 0.0f, 10.0f, 0.0f, Unit::ms, false);
        setGroup ("Listens to");
        addChoice (g, "scsource", "Sidechain", { "Internal", "External" }, 0, false);
        addFloat (g, "schp", "SC High-Pass", 20.0f, 1000.0f, 20.0f, Unit::Hz, false, 120.0f);
        setGroup ("Shape");
        addFloat (g, "saturation", "Saturation", 0.0f, 100.0f, 0.0f, Unit::percent, false);
        // v0.6.0 (appended).
        setVersionHint (2);
        addFloat (g, "punch", "Punch", -100.0f, 100.0f, 0.0f, Unit::percent, true);
        setGroup ("Listens to");
        addBool (g, "sclisten", "Sidechain Listen", false, false);
        // After v1.3.0 (appended).
        setVersionHint (8);
        setGroup ("Timing");
        addChoice (g, "tubetime", "Tube Time", { "1: 0.3 s", "2: 0.8 s", "3: 2 s", "4: 5 s", "5: 2-10 s", "6: 0.3-25 s" }, 0, true);
        showBehind ("tubetime", "release");
        setGroup ("Listens to");
        addBool (g, "midside", "Mid/Side", false, false);
        showBehind ("midside", "link");
        orderUiGroups ({ "Compress", "Shape", "Timing", "Output", "Listens to" });
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        comp.prepare (sr);
        classic.prepare (sr);
        colour.prepare (sr);
        lookaheadLine.setMaxSamples ((int) std::ceil (0.011 * sr), 4); // the sound, and what the detector hears
        hits.prepare (sr);
        history.prepare (sr);
        punchNow.prepare (sr, 20.0f);
        listenNow.prepare (sr, 10.0f);
        latency.store ((int) std::round (p (lookahead) * 0.001 * sr)); // right before the first block
    }

    void release() override { lookaheadLine.release(); }

    void reset() override
    {
        comp.reset();
        classic.reset();
        colour.reset();
        lookaheadLine.clear();
        scFilter.reset();
        sat.reset();
        hits.reset();
        history.reset();
        fresh = true;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());

        dsp::Compressor::Settings s;
        s.threshold = p (threshold);
        s.ratio = p (ratio);
        s.knee = p (knee);
        s.attackMs = p (attack);
        s.releaseMs = p (releaseTime);
        s.rmsBlend = p (rmsBlend) / 100.0f;
        s.link = p (link) / 100.0f;
        s.autoRelease = pb (autoRelease);
        const int type = pi (character);
        const bool isClassic = type >= firstClassic;
        s.character = isClassic ? dsp::Compressor::Character::clean : static_cast<dsp::Compressor::Character> (type);
        const auto model = modelOf (type);

        // Mid/Side: the detector and the gains work on the middle and the sides instead of left and right.
        const bool sides = pb (midSide) && nch > 1;
        if (sides)
            s.link = 0.0f;

        // Another engine goes on from the reduction of the last one, and the gains of the two are blended.
        if (! fresh && (((isClassic || wasClassic) && type != lastType) || sides != wasSides))
        {
            const Four now = wasClassic ? classic.getReduction() : comp.getReduction(), both = max (now, swapped (now));
            if (isClassic)
                classic.startFrom (both);
            else
                comp.startFrom (both);
            if (isClassic && ! wasClassic)
                colour.reset();
            ownBefore = ownLast;
            crossBefore = crossLast;
            handOver = 1.0f;
        }
        lastType = type;
        wasClassic = isClassic;
        wasSides = sides;
        if (isClassic)
            classic.setSettings (model, classicSettings (s.link));
        else
            comp.setSettings (s);

        // External listens only to the key: with no key input, nothing is compressed (and
        // there is nothing for Auto Gain to make up for).
        const bool external = pi (scSource) == 1;
        const int keyCh = external && c.sidechain != nullptr ? c.sidechain->getNumChannels() : 0;
        const bool noInput = external && keyCh == 0;
        keyWatch.update (external, c.sidechain, n, sr);
        const float makeupDb = p (makeup) + (pb (autoMakeup) && ! noInput ? (isClassic ? dsp::ClassicCompressor::autoMakeupDb (model, s.threshold, s.ratio) : dsp::Compressor::autoMakeupDb (s)) : 0.0f);
        const float makeupGain = dsp::dbToGain (makeupDb);
        const float makeupFrom = fresh ? makeupGain : lastMakeup, makeupStep = (makeupGain - makeupFrom) / (float) std::max (1, n);
        lastMakeup = makeupGain;
        const float hp = p (scHighPass);
        const bool useHp = hp > 21.0f;
        if (cutOn.starts (useHp))
            scFilter.reset();
        if (useHp)
            scFilter.setup (true, sr, hp, 2);
        latency.store ((int) std::round (p (lookahead) * 0.001 * sr));
        const int la = latency.load();
        const float satAmt = p (saturation) / 100.0f;
        const float drive = 1.0f + satAmt * 4.0f;
        const bool fet = s.character == dsp::Compressor::Character::fet;

        const float punchTo = p (punch) / 100.0f, listenTo = pb (scListen) ? 1.0f : 0.0f;
        if (fresh)
        {
            punchNow.snap (punchTo);
            listenNow.snap (listenTo);
        }
        const bool punching = std::abs (punchNow.now) + std::abs (punchTo) > 0.0f, listening = listenNow.active (listenTo);
        if (punching && ! wasPunching)
            hits.reset();
        wasPunching = punching;

        if (fresh)
            handOver = 0.0f;
        const float handStep = (float) (1.0 / (0.015 * sr));
        const dsp::LeftRight sound (b, nch);
        const float* key[2] {};
        if (keyCh > 0)
            for (int ch = 0; ch < 2; ++ch)
                key[ch] = c.sidechain->getReadPointer (std::min (ch, std::min (keyCh, nch) - 1));
        dsp::CutFilter::Both keyCut (scFilter);
        const bool dirty = satAmt > 0.0f || fet;
        if (satOn.starts (dirty))
            sat.reset();
        const float push = fet ? drive * 1.3f : drive;
        dsp::inRuns (n, [&] (int start, int len)
        {
            dsp::Run in, heard, gains;
            sound.get (start, len, in);
            const auto run = (size_t) len;
            for (int i = 0; i < len; ++i)
            {
                const Four x = noInput ? Four (0.0f) : external ? Four (key[0][start + i], key[1][start + i]) : in[(size_t) i];
                heard[(size_t) i] = useHp ? keyCut.process (x) : x;
            }
            if (sides)
                for (size_t i = 0; i < run; ++i)
                    heard[i] = toMidSide (heard[i]);
            dsp::Run reduction;
            if (isClassic)
            {
                classic.process (heard, reduction, len);
                for (size_t i = 0; i < run; ++i)
                    gains[i] = dsp::dbToGain (-reduction[i]);
            }
            else
                comp.process (heard, gains, len);
            for (size_t i = 0; i < run; ++i)
                history.push (louder (heard[i]), min (gains[i], swapped (gains[i])).first());
            if (sides) // the sidechain is listened to as it came in
                for (size_t i = 0; i < run; ++i)
                    heard[i] = fromMidSide (heard[i]);

            // Without Lookahead the line only listens, so that it holds no old sound when Lookahead starts (D102).
            float late[4][dsp::longestRun];
            float* const lines[] { late[0], late[1], late[2], late[3] };
            for (size_t i = 0; i < run; ++i)
            {
                in[i].store (late[0][i], late[1][i]);
                heard[i].store (late[2][i], late[3][i]);
            }
            lookaheadLine.delay (lines, 4, len, la);
            if (la > 0)
                for (size_t i = 0; i < run; ++i)
                {
                    in[i] = { late[0][i], late[1][i] };
                    heard[i] = { late[2][i], late[3][i] };
                }

            // Punch measures the sound before compression, so it adds the same hit however
            // hard the compressor works.
            const auto punched = [&] (size_t i) { return punching ? hits.process (louder (in[i]), punchNow.next (punchTo)) : 1.0f; };
            if (! sides && handOver <= 0.0f)
                for (size_t i = 0; i < run; ++i)
                    in[i] = in[i] * gains[i] * punched (i);
            else
                for (size_t i = 0; i < run; ++i)
                {
                    // Gains for the middle and the sides, as what each side keeps of itself and gets from the other.
                    Four own = gains[i], cross = 0.0f;
                    if (sides)
                    {
                        const Four other = swapped (gains[i]);
                        own = 0.5f * (gains[i] + other);
                        cross = 0.5f * (gains[i] - other) * Four (1.0f, -1.0f);
                    }
                    handOver = std::max (0.0f, handOver - handStep);
                    const float before = handOver * handOver * (3.0f - 2.0f * handOver); // starts and ends softly
                    ownLast = own + before * (ownBefore - own);
                    crossLast = cross + before * (crossBefore - cross);
                    in[i] = (in[i] * ownLast + swapped (in[i]) * crossLast) * punched (i);
                }
            if (! sides && handOver <= 0.0f)
            {
                ownLast = gains[run - 1];
                crossLast = 0.0f;
            }
            if (isClassic)
            {
                if (sides)
                    for (size_t i = 0; i < run; ++i)
                        reduction[i] = max (reduction[i], swapped (reduction[i]));
                colour.process (model, s.threshold, in, reduction, len);
            }
            if (dirty)
            {
                for (size_t i = 0; i < run; ++i)
                    in[i] *= push;
                sat.process (in, len);
                for (size_t i = 0; i < run; ++i)
                    in[i] = in[i] / push;
            }
            for (int i = 0; i < len; ++i)
            {
                Four v = in[(size_t) i] * (makeupFrom + makeupStep * (float) (start + i + 1)); // a ramp, so a moving Gain makes no steps
                if (listening)
                    v += listenNow.next (listenTo) * (heard[(size_t) i] - v);
                sound.set (start + i, v);
            }
        });
        grNow.store (isClassic ? classic.takeGainReduction() : comp.takeGainReduction());
        fresh = false;
    }

    /** The opto cell forgets how hard it has worked. */
    void rest (const ProcessContext& c) noexcept override
    {
        if (pi (character) >= firstClassic)
            classic.rest (c.main.getNumSamples());
    }

    bool canRest() const noexcept override { return wasClassic ? classic.hasLetGo() : comp.hasLetGo(); }

    int getLatencySamples() const override { return latency.load(); }
    bool usesSidechain() const override { return true; }
    bool hasGainReductionMeter() const override { return true; }
    float getGainReductionDb() const override { return grNow.load(); }
    juce::String getStatusText() const override
    {
        if (keyWatch.isMissing())
            return "No key: route a sidechain in";
        return pb (scListen) ? juce::String ("Listening to the sidechain") : "GR -" + juce::String (grNow.load(), 1) + " dB";
    }

    /** The originals had fixed positions for most of this. A control that a model doesn't have is out of use, and a
        knob between two positions shows the one it stands for. */
    bool usesControl (int control) const noexcept override
    {
        const int type = pi (character);
        if (control == tubeTime)
            return type == firstClassic + (int) dsp::Classic::tubeBus;
        if (control == link)
            return ! pb (midSide);
        if (type < firstClassic)
            return true;
        const auto m = modelOf (type);
        switch (control)
        {
            case ratio:       return dsp::classics::hasRatio (m);
            case attack:      return dsp::classics::hasAttack (m);
            case releaseTime: return dsp::classics::hasRelease (m) && ! (dsp::classics::hasAutoRelease (m) && pb (autoRelease));
            case autoRelease: return dsp::classics::hasAutoRelease (m);
            case knee:
            case rmsBlend:    return false;
            default:          return true;
        }
    }
    bool getWorkingValue (int control, float& value) const noexcept override
    {
        const bool moved = EffectBase::getWorkingValue (control, value);
        const int type = pi (character);
        if (type < firstClassic || ! usesControl (control))
            return moved;
        const auto m = modelOf (type);
        const float asked = value;
        if (control == ratio)
            value = dsp::classics::ratio (m, asked);
        else if (control == attack)
            value = dsp::classics::attackMs (m, asked);
        else if (control == releaseTime)
            value = dsp::classics::releaseMs (m, asked);
        return moved || ! juce::exactlyEqual (value, asked);
    }
    bool isWarning() const override { return keyWatch.isMissing(); }
    bool hasGainHistory() const override { return true; }
    unsigned readGainHistory (GainMoment* dest, int num) const override
    {
        return history.read (num, [dest] (int k, float levelDb, float reductionDb) { dest[k] = { levelDb, reductionDb }; });
    }

private:
    using Four = dsp::Four;

    static dsp::Classic modelOf (int type) noexcept { return static_cast<dsp::Classic> (juce::jlimit (0, 5, type - firstClassic)); }
    dsp::ClassicSettings classicSettings (float linkNow) const noexcept
    {
        dsp::ClassicSettings s;
        s.threshold = p (threshold);
        s.ratio = p (ratio);
        s.attackMs = p (attack);
        s.releaseMs = p (releaseTime);
        s.autoRelease = pb (autoRelease);
        s.tubeTime = pi (tubeTime);
        s.link = linkNow;
        return s;
    }
    /** The middle and the sides in place of left and right, and back. */
    static Four toMidSide (Four x) noexcept { return 0.5f * (x * Four (1.0f, -1.0f) + swapped (x)); }
    static Four fromMidSide (Four x) noexcept { return x * Four (1.0f, -1.0f) + swapped (x); }

    double sr = 44100.0;
    dsp::Compressor comp;
    dsp::ClassicCompressor classic;
    dsp::ClassicColour colour;
    dsp::CutFilter scFilter;
    dsp::Adaa<dsp::shapers::Tanh> sat;
    dsp::DelayLine lookaheadLine;
    dsp::KeyWatch keyWatch;
    dsp::Punch hits;
    dsp::GainHistory history;
    dsp::Glide punchNow, listenNow;
    float handOver = 0.0f; // 1 right after a change of engine, 0 when the old gain has gone
    Four ownLast { 1.0f }, crossLast, ownBefore, crossBefore; // gains of a sample: from the same side and from the other
    dsp::Switch cutOn, satOn;
    bool fresh = true, wasPunching = false, wasClassic = false, wasSides = false;
    int lastType = 0;
    float lastMakeup = 1.0f;
    std::atomic<int> latency { 0 };
    std::atomic<float> grNow { 0.0f };
};

} // namespace afax
