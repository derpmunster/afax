#pragma once

#include "EffectBase.h"
#include "dsp/DspCore.h"
#include "dsp/DynamicEq.h"
#include "dsp/Space.h"

namespace afax
{

/** Iikuu — 8-band parametric EQ with per-band stereo/mid/side routing and dynamic bands.

    v0.6.0 adds, all off by default: bands 7 and 8, Make Room (dips only where the sidechain
    track has its energy), Tame (turns down whatever frequency sticks out), Listen for one
    band at a time, and Auto Gain. */
class Iikuu final : public EffectBase
{
public:
    Iikuu() : EffectBase (EffectId::iikuu) {}

    static constexpr int numBands = 8, firstBands = 6; // bands 7 and 8 came in v0.6.0
    enum BandType { bell, lowShelf, highShelf, lowCut, highCut, notch, bandPass };
    enum Routing { stereo, mid, side, left, right };
    enum BandParam { on, type, freq, gain, q, slope, routing, dynThr, dynRange, perBand };
    enum P { makeRoom = numBands * perBand, tame, listen, autoGain, numParams };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        // Simple view = a console-style strip: Low Cut, Low, Low Mid, High Mid, High, High Cut.
        struct Def { BandType t; float f; const char* simpleLabel; bool simpleIsFreq; };
        const Def defs[numBands] { { lowCut, 20.0f, "Low Cut", true },   { lowShelf, 100.0f, "Low", false },
                                   { bell, 400.0f, "Low Mid", false },    { bell, 2500.0f, "High Mid", false },
                                   { highShelf, 8000.0f, "High", false }, { highCut, 22000.0f, "High Cut", true },
                                   { bell, 200.0f, nullptr, false },      { bell, 5000.0f, nullptr, false } };
        const juce::StringArray types { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" };
        const juce::StringArray routes { "Stereo", "Mid", "Side", "Left", "Right" };

        for (int bnd = 0; bnd < numBands; ++bnd)
        {
            const bool extra = bnd >= firstBands; // appended, off until used, Advanced only
            if (extra)
                setVersionHint (2);
            const juce::String n = "b" + juce::String (bnd + 1);
            const juce::String L = "B" + juce::String (bnd + 1) + " ";
            const auto& d = defs[bnd];
            setGroup ("Band " + juce::String (bnd + 1));
            addBool (g, n + "on", L + "On", ! extra, false);
            addChoice (g, n + "type", L + "Type", types, (int) d.t, false);
            addFloat (g, n + "freq", d.simpleIsFreq ? juce::String (d.simpleLabel) : L + "Freq", 20.0f, 22000.0f, d.f, Unit::Hz, d.simpleIsFreq, 1000.0f);
            addFloat (g, n + "gain", d.simpleIsFreq || extra ? L + "Gain" : juce::String (d.simpleLabel), -24.0f, 24.0f, 0.0f, Unit::dB, ! d.simpleIsFreq && ! extra);
            addFloat (g, n + "q", L + "Q", 0.1f, 18.0f, 0.71f, Unit::none, false, 1.0f);
            addChoice (g, n + "slope", L + "Slope", { "12 dB", "24 dB", "36 dB", "48 dB" }, 1, false);
            addChoice (g, n + "route", L + "Stereo", routes, 0, false);
            addFloat (g, n + "dynthr", L + "Dyn Thresh", -60.0f, 0.0f, -24.0f, Unit::dB, false);
            addFloat (g, n + "dynrange", L + "Dyn Range", -24.0f, 24.0f, 0.0f, Unit::dB, false);
        }

        const juce::String mixRow ("Fit and listen");
        setGroup (mixRow);
        addFloat (g, "makeroom", "Make Room", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        addFloat (g, "tame", "Tame", 0.0f, 100.0f, 0.0f, Unit::percent, true);
        juce::StringArray listenTo { "Off" };
        for (int k = 1; k <= numBands; ++k)
            listenTo.add ("Band " + juce::String (k));
        addChoice (g, "listen", "Listen", listenTo, 0, false);
        addBool (g, "autogain", "Auto Gain", false, false);
        orderUiGroups ({ mixRow });
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        const juce::SpinLock::ScopedLockType sl (analyserLock);
        if ((int) analyser.size() != analyserSize)
        {
            analyser.assign ((size_t) analyserSize, 0.0f);
            analyserIn.assign ((size_t) analyserSize, 0.0f);
        }
        room.prepare (sr, 90.0f, 9000.0f, 1.7f, 1.4f, 12.0f, 160.0f);
        harsh.prepare (sr, 1000.0f, 11000.0f, 5.0f, 4.5f, 6.0f, 90.0f);
        roomAmt.prepare (sr, 20.0f);
        tameAmt.prepare (sr, 20.0f);
        listenAmt.prepare (sr, 10.0f);
        makeup.prepare (sr, 60.0f);
    }

    void release() override
    {
        const juce::SpinLock::ScopedLockType sl (analyserLock);
        analyser = {};
        analyserIn = {};
    }

    bool hasAnalyser() const override { return true; }
    void setAnalyserActive (bool wanted) override { analyserWanted.store (wanted); }

    int readAnalyser (float* dest, int num, double& rate) override { return readTap (analyser, dest, num, rate); }
    int readAnalyserBefore (float* dest, int num, double& rate) override { return readTap (analyserIn, dest, num, rate); }

    int readTap (const std::vector<float>& tap, float* dest, int num, double& rate)
    {
        const juce::SpinLock::ScopedTryLockType sl (analyserLock);
        if (! sl.isLocked() || tap.empty() || num > analyserSize)
            return 0;
        rate = sr;
        const int wp = analyserPos.load (std::memory_order_acquire);
        for (int i = 0; i < num; ++i)
            dest[i] = tap[(size_t) ((wp - num + i) & (analyserSize - 1))];
        return num;
    }

    void reset() override
    {
        for (auto& bd : bands)
        {
            bd.svf.reset();
            bd.cut.reset();
            bd.detector.reset();
            bd.env = 0.0f;
            bd.settled = false;
            bd.amount = -1.0f;
        }
        room.reset();
        harsh.reset();
        soloFilter.reset();
        soloCut.reset();
        fresh = true;
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples();
        const int nch = std::min (2, b.getNumChannels());
        const float relC = dsp::msToCoeff (80.0f, sr), attC = dsp::msToCoeff (5.0f, sr);

        const float fadeStep = 1.0f / (0.015f * (float) sr); // a band switched on or off fades over 15 ms
        for (int k = 0; k < numBands; ++k)
            startBlock (bands[(size_t) k], k);

        const bool feed = analyserWanted.load (std::memory_order_relaxed) && ! analyser.empty();
        int wp = analyserPos.load (std::memory_order_relaxed);

        // v0.6.0 stages. Each one costs nothing while it is off.
        const float roomTo = p (makeRoom) / 100.0f, tameTo = p (tame) / 100.0f;
        const int solo = juce::jlimit (0, numBands, pi (listen));
        keyWatch.update (roomTo > 0.0f, c.sidechain, n, sr);
        const int keyCh = c.sidechain != nullptr ? std::min (2, c.sidechain->getNumChannels()) : 0;
        updateMakeup();
        const float listenTo = solo > 0 ? 1.0f : 0.0f;
        if (fresh)
        {
            roomAmt.snap (roomTo); tameAmt.snap (tameTo); listenAmt.snap (listenTo);
            makeup.snap (makeupTo);
            fresh = false;
        }
        const bool rooming = roomAmt.active (roomTo), taming = tameAmt.active (tameTo), listening = listenAmt.active (listenTo);
        if (rooming && ! wasRooming)
            room.reset();
        if (taming && ! wasTaming)
            harsh.reset();
        wasRooming = rooming;
        wasTaming = taming;
        if (solo > 0)
            setupSolo (solo - 1);
        if (lastSolo.changes (! listening ? 0 : soloIsCut ? 1 : 2))
        {
            soloFilter.reset();
            soloCut.reset();
        }
        const bool levelling = ! juce::exactlyEqual (makeupTo, 1.0f) || ! juce::exactlyEqual (makeup.now, 1.0f);

        for (int i = 0; i < n; ++i)
        {
            float l = b.getReadPointer (0)[i];
            float r = nch > 1 ? b.getReadPointer (1)[i] : l;

            if (feed)
                analyserIn[(size_t) wp] = 0.5f * (l + r);

            if (--untilUpdate <= 0)
            {
                untilUpdate = updateEvery;
                for (int k = 0; k < numBands; ++k)
                    glide (bands[(size_t) k], k);
            }

            for (int k = 0; k < numBands; ++k)
            {
                auto& bd = bands[(size_t) k];
                if (! bd.active)
                    continue;
                bd.amount = juce::jlimit (0.0f, 1.0f, bd.amount + (bd.wanted ? fadeStep : -fadeStep));

                if (bd.dynamic)
                {
                    const float det = std::abs (bd.detector.process (0.5f * (l + r), 0));
                    bd.env = det + (det > bd.env ? attC : relC) * (bd.env - det);
                    if ((i & 15) == 0)
                    {
                        const float amt = juce::jlimit (0.0f, 1.0f, (dsp::gainToDb (bd.env) - bp (k, dynThr)) / 12.0f);
                        configure (bd, bd.now, amt * bp (k, dynRange));
                    }
                }

                auto run = [&] (float x, int ch)
                {
                    const float y = bd.isCut ? bd.cut.process (x, ch) : bd.svf.process (x, ch);
                    return bd.amount >= 1.0f ? y : x + bd.amount * (y - x); // fading in or out after a switch
                };
                switch (bd.route)
                {
                    case stereo: l = run (l, 0); r = run (r, 1); break;
                    case left:   l = run (l, 0); break;
                    case right:  r = run (r, 1); break;
                    case mid:
                    case side:
                    {
                        float m = 0.5f * (l + r), s = 0.5f * (l - r);
                        if (bd.route == mid) m = run (m, 0); else s = run (s, 0);
                        l = m + s;
                        r = m - s;
                        break;
                    }
                    default: break;
                }
            }

            if (taming)
                tameStep (l, r, tameAmt.next (tameTo));
            if (rooming)
            {
                float key = 0.0f;
                for (int ch = 0; ch < keyCh; ++ch)
                    key += c.sidechain->getReadPointer (ch)[i] / (float) keyCh;
                roomStep (l, r, key, roomAmt.next (roomTo));
            }
            if (levelling)
            {
                const float g = makeup.next (makeupTo);
                l *= g;
                r *= g;
            }
            if (listening)
                listenStep (l, r, listenAmt.next (listenTo));

            b.getWritePointer (0)[i] = l;
            if (nch > 1)
                b.getWritePointer (1)[i] = r;
            if (feed)
            {
                analyser[(size_t) wp] = 0.5f * (l + r);
                wp = (wp + 1) & (analyserSize - 1);
            }
        }
        if (feed)
            analyserPos.store (wp, std::memory_order_release);
        roomShown.store (rooming);
        tameShown.store (taming);
    }

    void rest (const ProcessContext& c) noexcept override
    {
        const int n = c.main.getNumSamples();
        untilUpdate = dsp::countedDown (untilUpdate, n, updateEvery);
        if (wasRooming)
            room.rest (n);
        if (wasTaming)
            harsh.rest (n);
    }

    bool usesSidechain() const override { return true; }
    bool isWarning() const override { return keyWatch.isMissing(); }
    juce::String getStatusText() const override
    {
        if (keyWatch.isMissing())
            return "Make Room has no key: route a sidechain in";
        const int solo = pi (listen);
        if (solo > 0)
            return "Listening to band " + juce::String (solo);
        juce::String t;
        if (roomShown.load())
            t << "Room -" << juce::String (room.deepestDb(), 1) << " dB";
        if (tameShown.load())
            t << (t.isEmpty() ? "Tame -" : ", tame -") << juce::String (harsh.deepestDb(), 1) << " dB";
        return t;
    }

    bool hasResponseCurve() const override { return true; }

    /** The knobs' curve, plus what Make Room and Tame are doing at this moment. */
    float getResponseDb (float f) const override
    {
        float db = staticResponseDb (f);
        if (roomShown.load())
            db += room.responseDb (f);
        if (tameShown.load())
            db += harsh.responseDb (f);
        return db;
    }

    float staticResponseDb (float f) const
    {
        float mag = 1.0f;
        for (int k = 0; k < numBands; ++k)
        {
            if (! isActive (k))
                continue;
            Band tmp;
            configure (tmp, target (k), 0.0f, curveRate);
            mag *= tmp.isCut ? tmp.cut.magnitude (curveRate, f) : tmp.svf.magnitude (curveRate, f);
        }
        return dsp::gainToDb (mag);
    }

private:
    /** Tame: a band that stands out from its neighbours is pulled back towards them. */
    void tameStep (float& l, float& r, float amount) noexcept
    {
        harsh.listen (0, 0.5f * (l + r));
        if (harsh.due())
        {
            constexpr int size = decltype (harsh)::size;
            std::array<float, (size_t) size> db;
            for (int k = 0; k < size; ++k)
                db[(size_t) k] = harsh.levelDb (0, k);
            for (int k = 0; k < size; ++k)
            {
                float around = 0.0f;
                int count = 0;
                for (int d : { -4, -3, 3, 4 }) // the closest bands hear the same peak, so skip them
                    if (k + d >= 0 && k + d < size && harsh.isUsable (k + d))
                    {
                        around += db[(size_t) (k + d)];
                        ++count;
                    }
                const float excess = count > 0 && db[(size_t) k] > -65.0f ? db[(size_t) k] - around / (float) count - 3.0f : 0.0f;
                harsh.set (k, amount * juce::jlimit (0.0f, 14.0f, 0.9f * excess));
            }
        }
        l = harsh.process (l, 0);
        r = harsh.process (r, 1);
    }

    /** Make Room: dips where the key is strong and this track would cover it. */
    void roomStep (float& l, float& r, float key, float amount) noexcept
    {
        room.listen (0, 0.5f * (l + r));
        room.listen (1, key);
        if (room.due())
        {
            constexpr int size = decltype (room)::size;
            float loudest = -120.0f;
            for (int k = 0; k < size; ++k)
                loudest = std::max (loudest, room.levelDb (1, k));
            for (int k = 0; k < size; ++k)
            {
                const float keyDb = room.levelDb (1, k), mainDb = room.levelDb (0, k);
                const float matters = juce::jlimit (0.0f, 1.0f, (keyDb - loudest + 14.0f) / 10.0f); // where the key lives
                const float covered = juce::jlimit (0.0f, 1.0f, (mainDb - keyDb + 18.0f) / 14.0f);  // and is being masked
                const float present = juce::jlimit (0.0f, 1.0f, (keyDb + 60.0f) / 15.0f);
                room.set (k, amount * 12.0f * matters * covered * present);
            }
        }
        l = room.process (l, 0);
        r = room.process (r, 1);
    }

    /** Auto Gain follows the curve, not the music: the average change over the octaves a mix
        lives in, so it never pumps. Worked out only when a knob has moved. */
    void updateMakeup() noexcept
    {
        if (! pb (autoGain))
        {
            makeupTo = 1.0f;
            makeupKey = 0.0;
            return;
        }
        double sum = 1.0;
        for (int k = 0; k < numBands * perBand; ++k)
            sum = sum * 1.000173 + (double) p (k) * (1.0 + 0.0137 * k);
        if (juce::exactlyEqual (sum, makeupKey))
            return;
        makeupKey = sum;
        std::array<Band, numBands> curves;
        for (int k = 0; k < numBands; ++k)
            if (isActive (k))
                configure (curves[(size_t) k], target (k), 0.0f);
        float power = 0.0f, weight = 0.0f;
        for (float f = 45.0f; f < 16000.0f; f *= 1.4142f)
        {
            // How much this octave counts: a typical mix's balance, heard through the ear's own curve.
            const float f2 = f * f, lows = f2 / (f2 + 55.0f * 55.0f);
            const float w = lows * lows * (1.0f + 1.5f * f2 / (f2 + 1600.0f * 1600.0f)) / (1.0f + f2 / (3500.0f * 3500.0f));
            float change = 1.0f;
            for (int k = 0; k < numBands; ++k)
            {
                if (! isActive (k))
                    continue;
                const auto& tmp = curves[(size_t) k];
                const float m = tmp.isCut ? tmp.cut.magnitude (sr, f) : tmp.svf.magnitude (sr, f);
                const int where = bpi (k, routing);
                const float share = where == stereo ? 1.0f : where == mid ? 0.8f : where == side ? 0.2f : 0.5f;
                change *= 1.0f + share * (m * m - 1.0f);
            }
            power += w * change;
            weight += w;
        }
        makeupTo = juce::jlimit (0.125f, 8.0f, 1.0f / std::sqrt (std::max (1.0e-4f, power / weight)));
    }

    void setupSolo (int k) noexcept
    {
        const auto s = target (k);
        soloRoute = s.route;
        soloIsCut = isCutType (s.type);
        // A cut lets you hear what it removes; a shelf, its end; anything else, its own range.
        if (soloIsCut)
            soloCut.setup (s.type == highCut, sr, s.freq, 4);
        else if (s.type == lowShelf || s.type == highShelf)
            soloFilter.setup (s.type == lowShelf ? dsp::Svf::Type::lowPass : dsp::Svf::Type::highPass, sr, s.freq, 0.707f);
        else
            soloFilter.setup (dsp::Svf::Type::bandPass, sr, s.freq, std::max (0.5f, s.q));
    }

    void listenStep (float& l, float& r, float amount) noexcept
    {
        float x[2] { l, r };
        const float m = 0.5f * (l + r), s = 0.5f * (l - r);
        if (soloRoute == mid)        { x[0] = m; x[1] = m; }
        else if (soloRoute == side)  { x[0] = s; x[1] = -s; }
        else if (soloRoute == left)  x[1] = 0.0f;
        else if (soloRoute == right) x[0] = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            x[ch] = soloIsCut ? soloCut.process (x[ch], ch) : soloFilter.process (x[ch], ch);
        l += amount * (x[0] - l);
        r += amount * (x[1] - r);
    }

    /** What a band is set to. The audio thread glides `now` towards the knobs. */
    struct Settings
    {
        int type = bell, slope = 1, route = stereo;
        float freq = 1000.0f, gain = 0.0f, q = 0.71f;
    };

    struct Band
    {
        dsp::Svf svf, detector;
        dsp::CutFilter cut;
        bool active = false, dynamic = false, isCut = false;
        int route = stereo;
        float env = 0.0f;
        Settings now;
        bool settled = false;  // `now` has arrived at the knobs
        bool wanted = false;   // the band should be heard
        float amount = -1.0f;  // 0..1 while a band fades in or out; below 0 after a reset
    };

    static constexpr int updateEvery = 8;  // samples between coefficient updates while a knob moves

    float bp (int band, int param) const noexcept { return p (band * perBand + param); }
    int bpi (int band, int param) const noexcept { return juce::roundToInt (bp (band, param)); }

    static bool isCutType (int t) noexcept { return t == lowCut || t == highCut; }
    bool isCut (int k) const noexcept { return isCutType (bpi (k, type)); }
    /** Whether a filter's first or second channel is in use: Mid and Side need only the first. */
    static bool works (int route, int ch) noexcept { return ch == 0 ? route != right : route == stereo || route == right; }

    bool isActive (int k) const noexcept
    {
        if (bp (k, on) < 0.5f)
            return false;
        const int t = bpi (k, type);
        const float f = bp (k, freq);
        if (t == lowCut && f <= 20.5f) return false;      // fully left = off
        if (t == highCut && f >= 21900.0f) return false;  // fully right = off
        if ((t == bell || t == lowShelf || t == highShelf) && std::abs (bp (k, gain)) < 0.01f && std::abs (bp (k, dynRange)) < 0.05f)
            return false;                                  // flat band costs nothing
        return true;
    }

    Settings target (int k) const noexcept
    {
        return { bpi (k, type), bpi (k, slope), bpi (k, routing), bp (k, freq), bp (k, gain), bp (k, q) };
    }

    void startBlock (Band& bd, int k) noexcept
    {
        bd.wanted = isActive (k);
        const auto to = target (k);
        if (bd.amount <= 0.0f) // silent so far: start where the knobs are
        {
            bd.now = to;
            if (bd.amount < 0.0f)
                bd.amount = bd.wanted ? 1.0f : 0.0f; // first block after a reset: no fade
            else if (bd.wanted)
            {
                bd.svf.reset();
                bd.cut.reset();
            }
        }
        // Lists switch at once. A filter that stood still until now starts empty (D102).
        const bool cutNow = isCutType (to.type);
        for (int ch = 0; ch < 2; ++ch)
            if (works (to.route, ch) && ! (works (bd.now.route, ch) && cutNow == isCutType (bd.now.type)))
            {
                bd.svf.reset (ch);
                bd.cut.reset (ch);
            }
        bd.now.type = to.type;
        bd.now.slope = to.slope;
        bd.now.route = to.route;
        bd.active = bd.wanted || bd.amount > 0.0f;
        bd.dynamic = std::abs (bp (k, dynRange)) > 0.05f && bd.active && ! isCut (k);
        bd.settled = juce::exactlyEqual (bd.now.freq, to.freq) && juce::exactlyEqual (bd.now.gain, to.gain) && juce::exactlyEqual (bd.now.q, to.q);
        if (bd.active)
            apply (bd);
    }

    void apply (Band& bd) noexcept
    {
        if (! bd.dynamic) // dynamic bands set their own filter every 16 samples
            configure (bd, bd.now, 0.0f);
        else
        {
            bd.detector.setup (dsp::Svf::Type::bandPass, sr, bd.now.freq, std::max (0.5f, bd.now.q));
            bd.route = bd.now.route;
            bd.isCut = false;
        }
    }

    /** Every 8 samples: move the filter a little closer to the knobs, so automation and
        quick drags sweep smoothly instead of stepping once per block. */
    void glide (Band& bd, int k) noexcept
    {
        if (! bd.active || bd.settled)
            return;
        const auto to = target (k);
        const float c = 1.0f - std::exp (-(float) updateEvery / (0.008f * (float) sr)); // 8 ms
        bd.now.freq *= std::pow (to.freq / bd.now.freq, c);
        bd.now.gain += c * (to.gain - bd.now.gain);
        bd.now.q *= std::pow (to.q / bd.now.q, c);
        if (std::abs (to.freq / bd.now.freq - 1.0f) < 0.0005f && std::abs (to.gain - bd.now.gain) < 0.005f && std::abs (to.q / bd.now.q - 1.0f) < 0.002f)
        {
            bd.now.freq = to.freq;
            bd.now.gain = to.gain;
            bd.now.q = to.q;
            bd.settled = true;
        }
        apply (bd);
    }

    void configure (Band& bd, const Settings& s, float extraGainDb, double rate = 0.0) const noexcept
    {
        const double fs = rate > 0.0 ? rate : sr;
        const int t = s.type;
        const float f = s.freq, g = s.gain + extraGainDb, qq = s.q;
        bd.route = s.route;
        bd.isCut = isCutType (t);
        switch (t)
        {
            case bell:      bd.svf.setup (dsp::Svf::Type::bell, fs, f, qq, g); break;
            case lowShelf:  bd.svf.setup (dsp::Svf::Type::lowShelf, fs, f, qq, g); break;
            case highShelf: bd.svf.setup (dsp::Svf::Type::highShelf, fs, f, qq, g); break;
            case notch:     bd.svf.setup (dsp::Svf::Type::notch, fs, f, qq); break;
            case bandPass:  bd.svf.setup (dsp::Svf::Type::bandPass, fs, f, qq); break;
            case lowCut:    bd.cut.setup (true, fs, f, (s.slope + 1) * 2); break;
            case highCut:   bd.cut.setup (false, fs, f, (s.slope + 1) * 2); break;
            default: break;
        }
    }

    double sr = 44100.0;
    static constexpr double curveRate = 48000.0;

    // Spectrum feed: written by the audio thread only while the editor shows the curve.
    static constexpr int analyserSize = 8192;
    std::vector<float> analyser, analyserIn; // after and before the EQ
    std::atomic<int> analyserPos { 0 };
    std::atomic<bool> analyserWanted { false };
    juce::SpinLock analyserLock;
    std::array<Band, numBands> bands;
    int untilUpdate = 0;

    // v0.6.0
    dsp::CutBank<7> room;    // 90 Hz to 9 kHz, about an octave apart
    dsp::CutBank<18> harsh;  // 1 to 11 kHz, five to an octave
    dsp::Glide roomAmt, tameAmt, listenAmt, makeup;
    dsp::KeyWatch keyWatch;
    float makeupTo = 1.0f;
    double makeupKey = 0.0;
    dsp::Svf soloFilter;
    dsp::CutFilter soloCut;
    dsp::Switch lastSolo;
    int soloRoute = stereo;
    bool soloIsCut = false, fresh = true, wasRooming = false, wasTaming = false;
    std::atomic<bool> roomShown { false }, tameShown { false };
};

} // namespace afax
