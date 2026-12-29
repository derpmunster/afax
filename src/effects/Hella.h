#pragma once

#include "EffectBase.h"
#include "dsp/Space.h"
#include "dsp/VintageEq.h"

namespace afax
{

/** Hella: two old equalizers with a few big knobs, on a kitchen stove.

    Low, Mid and High each have a ring to stand on, a short list of frequencies that suit most sounds. Low Cut goes beside
    Low and doesn't cancel it (see dsp/VintageEq.h). Drive is what the sound goes through afterwards: tubes, which add even
    overtones, or a console's transformer, where the lows give in first. */
class Hella final : public EffectBase
{
public:
    Hella() : EffectBase (EffectId::hella) {}

    enum P { low, lowCut, mid, high, drive, lowAt, highPass, midAt, highAt, model, level, width, highCut, highCutAt, numParams };
    enum Model { tube, console };

    static constexpr float lowRings[] { 20.0f, 30.0f, 35.0f, 60.0f, 100.0f, 110.0f, 220.0f };
    static constexpr float midRings[] { 200.0f, 360.0f, 500.0f, 700.0f, 1000.0f, 1600.0f, 2400.0f, 3200.0f, 4800.0f, 7200.0f };
    static constexpr float highRings[] { 3000.0f, 4000.0f, 5000.0f, 8000.0f, 10000.0f, 12000.0f, 16000.0f };
    static constexpr float highCutRings[] { 5000.0f, 10000.0f, 20000.0f };
    static constexpr float highPasses[] { 0.0f, 50.0f, 80.0f, 160.0f, 300.0f };

    void addParameters (juce::AudioProcessorParameterGroup& g) override
    {
        setVersionHint (8); // after v1.3.0
        // In Simple the rings stand under their knobs.
        setGroup ("Lows");
        addFloat (g, "low", "Low", -16.0f, 16.0f, 0.0f, Unit::dB, true);
        addFloat (g, "lowcut", "Low Cut", 0.0f, 16.0f, 0.0f, Unit::dB, true);
        setGroup ("Mids and highs");
        addFloat (g, "mid", "Mid", -16.0f, 16.0f, 0.0f, Unit::dB, true);
        addFloat (g, "high", "High", -16.0f, 16.0f, 0.0f, Unit::dB, true);
        setGroup ("Output");
        addFloat (g, "drive", "Drive", 0.0f, 100.0f, 15.0f, Unit::percent, true);
        setGroup ("Lows");
        addChoice (g, "lowat", "Low At", names (lowRings), 3, true);
        addChoice (g, "highpass", "High-Pass", { "Off", "50 Hz", "80 Hz", "160 Hz", "300 Hz" }, 0, true);
        setGroup ("Mids and highs");
        addChoice (g, "midat", "Mid At", names (midRings), 3, true);
        addChoice (g, "highat", "High At", names (highRings), 4, true);
        setGroup ("Output");
        addChoice (g, "model", "Model", { "Tube", "Console" }, tube, true);
        addFloat (g, "level", "Level", -24.0f, 12.0f, 0.0f, Unit::dB, false);
        setGroup ("Mids and highs");
        addFloat (g, "width", "Width", 0.0f, 100.0f, 50.0f, Unit::percent, false);
        setGroup ("Top end");
        addFloat (g, "highcut", "High Cut", 0.0f, 16.0f, 0.0f, Unit::dB, false);
        addChoice (g, "highcutat", "High Cut At", names (highCutRings), 1, false);
    }

    void prepare (const juce::dsp::ProcessSpec& spec) override
    {
        sr = spec.sampleRate;
        rate.store ((float) sr);
        for (auto* knobs : { &starts, &glides })
            for (auto& glide : *knobs)
                glide.prepare (sr / piece, 12.0f);
        for (auto* glide : { &passMix, &passHz, &heat, &lean, &heavy, &blend })
            glide->prepare (sr / piece, 20.0f);
        fadeStep = 1.0f / (0.06f * (float) sr);
        dcG = dsp::OnePole::coefficient (sr, 8.0f);
        reset();
    }

    void reset() override
    {
        for (auto& f : filters)
            f.reset();
        for (auto* s : { &pass1, &pass2, &passOne, &heavyIn, &heavyOut, &dc })
            *s = 0.0f;
        curve.reset();
        outLevel.reset();
        fade = 1.0f;
        fresh = true;
        boiled = false;
        boil.store (0.0f);
    }

    void process (const ProcessContext& c) override
    {
        auto& b = c.main;
        const int n = b.getNumSamples(), nch = std::min (2, b.getNumChannels());
        if (n == 0 || nch == 0)
            return;
        const dsp::LeftRight sound (b, nch);

        const auto to = targets();
        const int type = pi (model);
        const float passTo = ring (highPasses, highPass), t = p (drive) / 100.0f;
        // How hot, how lopsided and how much more the lows get.
        const float heatTo = 6.0f * t * std::sqrt (t), leanTo = type == tube ? 0.45f * std::sqrt (t) : 0.02f, heavyTo = type == tube ? 0.0f : 1.6f * t, blendTo = std::min (1.0f, 20.0f * t);
        if (fresh)
        {
            fresh = false;
            shown = type;
            for (size_t k = 0; k < to.size(); ++k)
            {
                starts[k].snap (to[k]);
                glides[k].snap (to[k]);
            }
            passMix.snap (passTo > 0.0f ? 1.0f : 0.0f);
            passHz.snap (std::log (std::max (50.0f, passTo)));
            heat.snap (heatTo);
            lean.snap (leanTo);
            heavy.snap (heavyTo);
            blend.snap (blendTo);
            count = 0;
            moving = true;
        }
        if (type != shown) // the other model starts beside this one, and takes over once it has settled in
        {
            shown = type;
            std::swap (filters[0], filters[1]);
            filters[0].reset();
            fade = 0.0f;
            moving = true;
        }

        float hottest = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            if (count == 0)
            {
                count = piece;
                bool stillMoving = false;
                for (size_t k = 0; k < to.size(); ++k)
                    {
                    const float was = glides[k].now;
                    stillMoving = std::abs (glides[k].next (starts[k].next (to[k])) - was) > 0.0f || stillMoving;
                }
                if (stillMoving || moving)
                {
                    auto s = settings();
                    s.tube = shown == tube;
                    filters[0].set (dsp::VintageEq::Design (s, sr));
                    if (fade < 1.0f)
                    {
                        s.tube = ! s.tube;
                        filters[1].set (dsp::VintageEq::Design (s, sr));
                    }
                }
                moving = fade < 1.0f;
                tunePass (passTo);
                tuneDrive (heatTo, leanTo, heavyTo, blendTo);
            }
            --count;

            const dsp::Four x = sound[i];
            dsp::Four y = filters[0].process (x);
            if (fade < 1.0f)
            {
                const float in = juce::jlimit (0.0f, 1.0f, 2.0f * fade - 1.0f); // the first half is for settling
                y = in * y + (1.0f - in) * filters[1].process (x);
                fade = std::min (1.0f, fade + fadeStep);
            }

            if (passMix.now > 0.0f)
            {
                const dsp::Four one = y - dsp::OnePole::lowPass (y, passOne, passG);
                const dsp::Four v3 = one - pass2, v1 = a1 * pass1 + a2 * v3, v2 = pass2 + a2 * pass1 + a3 * v3;
                pass1 = 2.0f * v1 - pass1;
                pass2 = 2.0f * v2 - pass2;
                y += passMix.now * (one - v1 - v2 - y);
            }

            if (blend.now > 0.0f)
            {
                const dsp::Four driven = heat.now * (y + heavy.now * dsp::OnePole::lowPass (y, heavyIn, heavyG));
                hottest = std::max (hottest, dsp::louder (driven));
                dsp::Four z = (curve.process (driven + lean.now) - still) * makeUp;
                z -= heavyBack * dsp::OnePole::lowPass (z, heavyOut, heavyBackG);
                z -= dsp::OnePole::lowPass (z, dc, dcG);
                y += blend.now * (z - y);
            }
            sound.set (i, y);
        }
        outLevel.apply (b, n, nch, p (level));

        // For the window: how far into the bend the loudest wave went. Falls like a meter.
        const float down = std::exp (-(float) n / (0.25f * (float) sr));
        boil.store (std::max (1.0f - 1.0f / (1.0f + hottest), down * boil.load()));
    }

    double getTailSeconds() const override { return 0.3; }
    bool canRest() const noexcept override
    {
        return fade >= 1.0f && filters[0].loudest() + dsp::largest (dsp::max (dsp::abs (dc), dsp::max (dsp::abs (pass1), dsp::abs (pass2)))) < 1.0e-6f;
    }
    void rest (const ProcessContext& c) noexcept override { boil.store (std::exp (-(float) c.main.getNumSamples() / (0.25f * (float) sr)) * boil.load()); }

    //==============================================================================
    enum class Part { all, lowAlone, lowCutAlone };
    /** The curve that the knobs draw, without Drive and Level, or that of one knob alone. Message thread. */
    std::vector<float> getCurve (Part part, float lowest, float highest, int points) const
    {
        auto s = settingsNow();
        if (part == Part::lowAlone)
            s = { s.tube, s.low, s.lowAt };
        else if (part == Part::lowCutAlone)
            s = { s.tube, 0.0f, s.lowAt, s.lowCut };
        const double r = rate.load();
        const dsp::VintageEq::Design design (s, r);
        const float passHere = part == Part::all ? ring (highPasses, highPass) : 0.0f;
        std::vector<float> db ((size_t) points);
        for (int k = 0; k < points; ++k)
        {
            const float hz = lowest * std::pow (highest / lowest, (float) k / (float) (points - 1));
            db[(size_t) k] = design.responseDb (hz, r) + (passHere > 0.0f ? passDb (hz / passHere) : 0.0f);
        }
        return db;
    }
    float responseAt (float hz) const { return getCurve (Part::all, hz, 2.0f * hz, 2).front(); }

    /** How hard Drive works on the loudest waves right now, 0 to 1. Any thread. */
    float getBoil() const noexcept { return boil.load(); }

    /** The highest and the lowest point of the curve; nothing when it is flat. */
    juce::String getStatusText() const override
    {
        constexpr int points = 90;
        const auto db = getCurve (Part::all, 30.0f, 18000.0f, points);
        const auto up = std::max_element (db.begin(), db.end()), down = std::min_element (db.begin(), db.end());
        auto place = [&] (auto it)
        {
            const float hz = 30.0f * std::pow (600.0f, (float) (it - db.begin()) / (float) (points - 1));
            const float step = hz < 100.0f ? 5.0f : hz < 1000.0f ? 10.0f : 100.0f;
            return (*it > 0.0f ? "+" : "") + fixed (*it, 1) + " dB at " + format (step * std::round (hz / step), Unit::Hz).replace (".0 Hz", " Hz");
        };
        juce::StringArray parts;
        if (*up >= 0.1f)
            parts.add (place (up));
        if (*down <= -0.1f)
            parts.add (place (down));
        return parts.joinIntoString (", ");
    }

private:
    static constexpr int piece = 4; // samples between two looks at the knobs
    enum Gliding { gLow, gLowAt, gLowCut, gMid, gMidAt, gHigh, gHighAt, gWidth, gHighCut, gHighCutAt, numGliding };
    using Targets = std::array<float, numGliding>;

    template <size_t size>
    static juce::StringArray names (const float (&hz)[size])
    {
        juce::StringArray list;
        for (float f : hz)
            list.add (f < 1000.0f ? juce::String ((int) f) + " Hz" : juce::String (f / 1000.0f, std::fmod (f, 1000.0f) > 0.0f ? 1 : 0) + " kHz");
        return list;
    }
    template <size_t size>
    float ring (const float (&hz)[size], P param) const noexcept { return hz[(size_t) juce::jlimit (0, (int) size - 1, pi (param))]; }

    /** Where the knobs are; frequencies as logarithms, so that a pan slides from ring to ring evenly. */
    Targets targets() const noexcept
    {
        return { p (low), std::log (ring (lowRings, lowAt)), p (lowCut), p (mid), std::log (ring (midRings, midAt)), p (high), std::log (ring (highRings, highAt)),
                 p (width), p (highCut), std::log (ring (highCutRings, highCutAt)) };
    }
    static dsp::VintageEq::Settings settingsOf (const Targets& t) noexcept
    {
        return { true, t[gLow], std::exp (t[gLowAt]), t[gLowCut], t[gMid], std::exp (t[gMidAt]), t[gHigh], std::exp (t[gHighAt]), t[gWidth], t[gHighCut], std::exp (t[gHighCutAt]) };
    }
    dsp::VintageEq::Settings settings() const noexcept
    {
        Targets now;
        for (size_t k = 0; k < now.size(); ++k)
            now[k] = glides[k].now;
        return settingsOf (now);
    }
    dsp::VintageEq::Settings settingsNow() const noexcept
    {
        auto s = settingsOf (targets());
        s.tube = pi (model) == tube;
        return s;
    }

    /** 18 dB an octave, as on the console. */
    void tunePass (float passTo) noexcept
    {
        if (passTo <= 0.0f && passMix.now <= 0.0f)
            return;
        if (passMix.now <= 0.0f) // it starts from nothing
        {
            passHz.snap (std::log (passTo));
            pass1 = pass2 = passOne = 0.0f;
        }
        passMix.next (passTo > 0.0f ? 1.0f : 0.0f);
        const float hz = std::exp (passTo > 0.0f ? passHz.next (std::log (passTo)) : passHz.now);
        const float g = std::tan (dsp::pi * hz / (float) sr);
        a1 = 1.0f / (1.0f + g * (g + 1.0f)); // Q is 1: with the single pole, a third-order Butterworth
        a2 = g * a1;
        a3 = g * a2;
        passG = g / (1.0f + g);
    }
    static float passDb (float x) noexcept { return -10.0f * std::log10 (1.0f + std::pow (x, -6.0f)); }

    void tuneDrive (float heatTo, float leanTo, float heavyTo, float blendTo) noexcept
    {
        if (blendTo <= 0.0f && blend.now <= 0.0f)
        {
            curve.reset();
            heavyIn = heavyOut = dc = 0.0f;
            heat.snap (0.0f);
            boiled = false;
            return;
        }
        const float before = heat.now + lean.now + heavy.now;
        heat.next (heatTo);
        lean.next (leanTo);
        heavy.next (heavyTo);
        blend.next (blendTo);
        if (boiled && juce::exactlyEqual (before, heat.now + lean.now + heavy.now))
            return;
        boiled = true;
        const float s = std::tanh (lean.now), h = std::max (1.0e-3f, heat.now);
        heat.now = h;
        still = s;
        makeUp = std::pow (1.0f + h, 0.3f) / (h * (1.0f - s * s)); // part of what a loud sound loses comes back
        curve.leanTo (lean.now);
        // More lows go in, and just as much less comes out: only the overtones they make are left.
        const float g = std::tan (dsp::pi * 120.0f / (float) sr), wide = g * (1.0f + heavy.now);
        heavyG = g / (1.0f + g);
        heavyBackG = wide / (1.0f + wide);
        heavyBack = heavy.now / (1.0f + heavy.now);
    }

    double sr = 48000.0;
    std::atomic<float> rate { 48000.0f };
    std::array<dsp::VintageEq::Filters, 2> filters; // the model in use, and the one before it while they change places
    std::array<dsp::Glide, numGliding> starts, glides; // one behind the other, so that a jump also begins softly
    dsp::Glide passMix, passHz, heat, lean, heavy, blend;
    bool fresh = true, moving = true, boiled = false;
    int shown = tube, count = 0;
    float fade = 1.0f, fadeStep = 0.0f;

    dsp::Four a1, a2, a3, passG, pass1, pass2, passOne;
    dsp::Adaa<dsp::shapers::Tanh> curve;
    dsp::Four heavyG, heavyBackG, dcG, heavyIn, heavyOut, dc;
    float still = 0.0f, makeUp = 1.0f, heavyBack = 0.0f;

    dsp::OutLevel outLevel;
    std::atomic<float> boil { 0.0f };
};

} // namespace afax
