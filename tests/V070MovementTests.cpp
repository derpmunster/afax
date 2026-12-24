// v0.7.0: Amount and Motion, and the layer that moves controls without touching the parameters.
#include "Movement.h"
#include "TestRig.h"
#include "effects/EffectBase.h"
#include <catch2/catch_approx.hpp>
#include <iostream>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    /** A host that plays from `beats` on. */
    struct Song final : juce::AudioPlayHead
    {
        double beats = 0.0, bpm = 120.0;
        bool playing = true;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (bpm);
            info.setIsPlaying (playing);
            info.setPpqPosition (beats);
            return info;
        }
    };

    juce::AudioBuffer<float> tone (double seconds, double hz, float amp)
    {
        juce::AudioBuffer<float> b (2, (int) (48000.0 * seconds));
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / 48000.0));
        return b;
    }

    int controlOf (Effect& e, const juce::String& id)
    {
        for (int i = 0; i < e.getNumControls(); ++i)
            if (e.getControlId (i) == id)
                return i;
        FAIL ("no control " << id);
        return -1;
    }

    /** What the effect hears for a control right now. */
    float heard (Rig& r, EffectId id, const juce::String& param)
    {
        auto& e = r.p.getEffectHost().get ((int) id);
        float v = 0.0f;
        e.getMovedValue (controlOf (e, param), v);
        return v;
    }

    bool isMoved (Rig& r, EffectId id, const juce::String& param)
    {
        auto& e = r.p.getEffectHost().get ((int) id);
        float v = 0.0f;
        return e.getMovedValue (controlOf (e, param), v);
    }

    std::vector<float> allValues (Rig& r)
    {
        std::vector<float> v;
        for (auto* p : r.p.getParameters())
            v.push_back (p->getValue());
        return v;
    }
} // namespace

TEST_CASE ("Amount: 100 % is the setting itself, and the parameters are never written", "[v070][amount]")
{
    Rig r (EffectId::diilei);
    r.set ("diilei.level", 50.0f);
    r.set ("diilei.feedback", 60.0f);
    r.run (silence (4800));
    CHECK_FALSE (isMoved (r, EffectId::diilei, "diilei.level"));

    r.set (ParamIDs::amount, 0.0f);
    auto before = allValues (r);
    r.run (silence (9600));
    CHECK (heard (r, EffectId::diilei, "diilei.level") == Approx (10.0f).margin (0.01)); // a fifth of it
    CHECK (allValues (r) == before);

    r.set (ParamIDs::amount, 150.0f);
    before = allValues (r);
    r.run (silence (9600));
    CHECK (heard (r, EffectId::diilei, "diilei.level") == Approx (65.0f).margin (0.01));
    CHECK (heard (r, EffectId::diilei, "diilei.feedback") > 60.0f);
    CHECK (allValues (r) == before);

    r.set ("diilei.feedback", 90.0f);
    r.run (silence (9600));
    CHECK (heard (r, EffectId::diilei, "diilei.feedback") <= 92.01f); // never near runaway

    r.set (ParamIDs::amount, 100.0f);
    r.run (silence (9600));
    CHECK_FALSE (isMoved (r, EffectId::diilei, "diilei.level"));
    CHECK_FALSE (isMoved (r, EffectId::diilei, "diilei.feedback"));
}

TEST_CASE ("Amount follows the filter: cuts open away from the sound, others blend with the dry signal", "[v070][amount]")
{
    Rig r (EffectId::suodatin);
    const auto white = noise (48000.0, 1.0, 0.2f, 4);
    auto even = silence (48000); // as much in every octave, as music has: high-pass and notch take next to nothing from white noise
    for (int k = 0; k < 120; ++k)
        for (int i = 0; i < even.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                even.addSample (ch, i, 0.01f * (float) std::sin (k * k + juce::MathConstants<double>::twoPi * 40.0 * std::pow (400.0, k / 120.0) * i / 48000.0));
    auto takenDb = [&] (const juce::AudioBuffer<float>& in) { return rmsDb (in, 24000) - rmsDb (r.run (in), 24000); }; // how much of the sound the filter takes away
    r.set ("suodatin.autogain", 0.0f);
    for (int type : { 0, 3, 2, 10 }) // low-pass, high-pass, band-pass, notch
    {
        INFO ("type " << type);
        r.set ("suodatin.type", (float) type);
        r.set ("suodatin.cutoff", type == 3 ? 4000.0f : 700.0f);
        r.set (ParamIDs::amount, 100.0f);
        const auto& in = type == 3 || type == 10 ? even : white;
        const double full = takenDb (in);
        r.set (ParamIDs::amount, 0.0f);
        const double subtle = takenDb (in);
        CHECK (full > 0.3);
        CHECK (subtle < 0.55 * full);
        CHECK (subtle > 0.0);
    }
}

TEST_CASE ("Motion: the shape follows the song position, the same way every time", "[v070][motion]")
{
    Rig r (EffectId::suodatin);
    Song song;
    r.p.setPlayHead (&song);
    r.set ("suodatin.cutoff", 1000.0f);
    r.set (ParamIDs::motion, 1.0f);
    r.set (ParamIDs::motionDepth, 40.0f);
    r.set (ParamIDs::motionNote, 14.0f); // a bar
    auto* cutoff = r.p.getState().getParameter ("suodatin.cutoff");
    auto at = [&] (double beats)
    {
        juce::AudioBuffer<float> buf (2, block);
        for (int k = 40; --k >= 0;)
        {
            song.beats = beats - (k + 1) * block * song.bpm / 60.0 / 48000.0;
            buf.clear();
            r.p.processBlock (buf, r.midi);
        }
        return cutoff->convertTo0to1 (heard (r, EffectId::suodatin, "suodatin.cutoff")) - cutoff->getValue();
    };
    at (0.0); // Motion comes in over 30 ms
    CHECK (at (9.0) == Approx (0.2f).margin (0.01));   // a quarter of the way through the bar: the sine's top
    CHECK (at (11.0) == Approx (-0.2f).margin (0.01));
    CHECK (at (10.0) == Approx (0.0f).margin (0.02));
    CHECK (at (9.0) == Approx (0.2f).margin (0.01));
    r.set (ParamIDs::motionDepth, -40.0f);
    CHECK (at (9.0) == Approx (-0.2f).margin (0.01));
    r.set (ParamIDs::motionShape, (float) Movement::steps);
    const float once = at (17.0), other = at (21.0);
    CHECK (at (17.0) == Approx (once).margin (0.002));
    CHECK (std::abs (once - other) > 0.01f);

    // Standing still, it runs on.
    r.set (ParamIDs::motionShape, (float) Movement::sine);
    song.playing = false;
    float low = 1.0f, high = -1.0f;
    for (int k = 0; k < 20; ++k)
    {
        r.run (silence (4800));
        const float v = cutoff->convertTo0to1 (heard (r, EffectId::suodatin, "suodatin.cutoff")) - cutoff->getValue();
        low = juce::jmin (low, v);
        high = juce::jmax (high, v);
    }
    CHECK (low < -0.17f);
    CHECK (high > 0.17f);
    r.p.setPlayHead (nullptr);
}

TEST_CASE ("Motion moves the chosen control, or the effect's usual one, and lets go when it's turned off", "[v070][motion]")
{
    Rig r (EffectId::diilei);
    r.set (ParamIDs::motion, 1.0f);
    r.set (ParamIDs::motionDepth, 100.0f);
    r.set (ParamIDs::motionNote, 6.0f);
    r.run (silence (9600));
    CHECK (isMoved (r, EffectId::diilei, "diilei.level"));

    r.set (ParamIDs::motionTarget, (float) Movement::targetFor ("diilei.tone"));
    r.run (silence (9600));
    CHECK (isMoved (r, EffectId::diilei, "diilei.tone"));
    CHECK_FALSE (isMoved (r, EffectId::diilei, "diilei.level"));
    CHECK (r.p.getState().getParameter (ParamIDs::motionTarget)->getCurrentValueAsText() == juce::String ("Kaikuu Tone"));

    // The same choice on another effect falls back to that effect's own.
    r.set (ParamIDs::effect, (float) EffectId::suodatin);
    r.run (silence (9600));
    CHECK (isMoved (r, EffectId::suodatin, "suodatin.cutoff"));

    r.set (ParamIDs::motion, 0.0f);
    r.run (silence (9600));
    CHECK_FALSE (isMoved (r, EffectId::suodatin, "suodatin.cutoff"));

    // Lookahead sets the plugin's latency, so nothing may move it.
    r.set (ParamIDs::effect, (float) EffectId::presoori);
    r.set (ParamIDs::motionTarget, (float) Movement::targetFor ("presoori.lookahead"));
    r.set (ParamIDs::motion, 1.0f);
    r.run (silence (9600));
    CHECK_FALSE (isMoved (r, EffectId::presoori, "presoori.lookahead"));
    CHECK (isMoved (r, EffectId::presoori, "presoori.threshold"));
}

TEST_CASE ("Motion: Input Level and Sidechain push the control while there is sound, at any level", "[v070][motion]")
{
    Rig r (EffectId::suodatin, 48000.0, true);
    r.set ("suodatin.cutoff", 1000.0f);
    r.set (ParamIDs::motion, 1.0f);
    r.set (ParamIDs::motionDepth, 30.0f);
    auto* cutoff = r.p.getState().getParameter ("suodatin.cutoff");
    auto moved = [&] { return cutoff->convertTo0to1 (heard (r, EffectId::suodatin, "suodatin.cutoff")) - cutoff->getValue(); };
    const auto loud = tone (0.5, 100.0, 0.5f), quiet = tone (0.5, 100.0, 0.02f);

    r.set (ParamIDs::motionSource, (float) Movement::envelope);
    r.run (loud);
    CHECK (moved() == Approx (0.3f).margin (0.03));
    r.run (silence (96000));
    CHECK (moved() == Approx (0.0f).margin (0.01));
    r.run (silence (48000 * 20)); // forgets how loud it was
    r.run (quiet);
    CHECK (moved() == Approx (0.3f).margin (0.03));

    r.set (ParamIDs::motionSource, (float) Movement::sidechain);
    r.run (silence (96000));
    r.run (loud);
    CHECK (moved() == Approx (0.0f).margin (0.01));
    const auto quietTrack = silence (loud.getNumSamples());
    r.run (quietTrack, &loud);
    CHECK (moved() == Approx (0.3f).margin (0.03));
}

TEST_CASE ("Presets, Compare and undo treat Amount and Motion as part of the sound", "[v070][presets]")
{
    Rig r (EffectId::suodatin);
    auto& presets = r.p.getPresets();
    const auto folder = juce::File::createTempFile ("afaxpresets");
    presets.setUserRoot (folder);
    r.set (ParamIDs::amount, 60.0f);
    r.set (ParamIDs::motion, 1.0f);
    r.set (ParamIDs::motionDepth, -55.0f);
    r.set (ParamIDs::motionTarget, (float) Movement::targetFor ("suodatin.resonance"));
    REQUIRE (presets.saveUser (EffectId::suodatin, "Mine"));

    r.p.getLines().select (1);
    presets.load (presets.getEntries (EffectId::suodatin)[0]); // Default
    CHECK (r.get (ParamIDs::amount) == Approx (100.0f));
    CHECK (r.get (ParamIDs::motion) == 0.0f);
    r.p.getUndo().undo();
    CHECK (r.get (ParamIDs::amount) == Approx (60.0f));
    CHECK (r.get (ParamIDs::motion) == 1.0f);

    presets.load (presets.getEntries (EffectId::suodatin)[0]);
    r.p.getLines().select (0);
    CHECK (r.get (ParamIDs::amount) == Approx (60.0f));
    CHECK (r.get (ParamIDs::motionDepth) == Approx (-55.0f));
    r.p.getLines().select (1);
    CHECK (r.get (ParamIDs::amount) == Approx (100.0f));

    presets.load (presets.getEntries (EffectId::suodatin).back());
    CHECK (presets.getCurrentName() == "Mine");
    CHECK (r.get (ParamIDs::amount) == Approx (60.0f));
    CHECK (r.get (ParamIDs::motion) == 1.0f);
    CHECK (r.get (ParamIDs::motionTarget) == Approx ((float) Movement::targetFor ("suodatin.resonance")));
    folder.deleteRecursively();
}

TEST_CASE ("Every control Motion can move does so without clicks or zipper noise", "[v070][motion][smoothing]")
{
    // A clean low tone: what appears above 6 kHz while a control moves, but not while it stands
    // anywhere along the same way, comes from the movement itself.
    const auto in = tone (0.75, 200.0, 0.25f);
    const auto hp = juce::dsp::IIR::Coefficients<float>::makeHighPass (48000.0, 6000.0f);
    auto highDb = [&] (const juce::AudioBuffer<float>& b, int start)
    {
        juce::dsp::IIR::Filter<float> f[3];
        for (auto& x : f)
            x.coefficients = hp;
        double s = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            float v = b.getSample (0, i);
            for (auto& x : f)
                v = x.processSample (v);
            if (i >= start)
                s += (double) v * v;
        }
        return 10.0 * std::log10 (s / (b.getNumSamples() - start) + 1.0e-20);
    };
    const char* only = std::getenv ("AFAX_ZIPPER");
    for (const auto& info : getAllEffects())
    {
        const juce::String key (info.key.data(), info.key.size());
        if (only != nullptr && key != only)
            continue;
        Rig r (info.id);
        auto& e = r.p.getEffectHost().get ((int) info.id);
        r.set (ParamIDs::motionNote, 6.0f); // an eighth note at 120 bpm: four rounds a second
        r.set (ParamIDs::motionShape, (float) Movement::triangle);
        r.set (ParamIDs::motionDepth, 100.0f);
        for (int i = 0; i < e.getNumControls(); ++i)
        {
            if (! r.p.getMovement().canMove ((int) info.id, i))
                continue;
            const auto id = e.getControlId (i);
            auto* p = r.p.getState().getParameter (id);
            const float before = p->getValue();
            double still = -200.0;
            for (float v : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
            {
                p->setValueNotifyingHost (v);
                r.p.getEffectHost().get ((int) info.id).reset();
                still = std::max (still, highDb (r.run (in), 12000));
            }
            p->setValueNotifyingHost (0.5f);
            r.set (ParamIDs::motionTarget, (float) Movement::targetFor (id));
            r.set (ParamIDs::motion, 1.0f);
            r.p.getEffectHost().get ((int) info.id).reset();
            const double moving = highDb (r.run (in), 12000);
            r.set (ParamIDs::motion, 0.0f);
            p->setValueNotifyingHost (before);
            r.run (silence (4800));
            if (only != nullptr)
                std::cout << id << " still " << still << " moving " << moving << "\n";
            INFO (id);
            CHECK (moving <= std::max (still + 9.0, -60.0));
        }
    }
}
