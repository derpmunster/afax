// v1.0.0: the audit's findings, fixed for new sounds and left alone in old projects.
#include "TestRig.h"
#include <catch2/catch_approx.hpp>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double sr = 48000.0;

    Effect& effectOf (Rig& r, EffectId id) { return r.p.getEffectHost().get ((int) id); }

    double level (const juce::AudioBuffer<float>& b, double from, double to)
    {
        juce::AudioBuffer<float> part (2, (int) ((to - from) * sr));
        for (int ch = 0; ch < 2; ++ch)
            part.copyFrom (ch, 0, b, ch, (int) (from * sr), part.getNumSamples());
        return rmsDb (part, 0);
    }

    juce::AudioBuffer<float> tone (double seconds, double hz, float amp)
    {
        auto b = silence ((int) (seconds * sr));
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
        return b;
    }

    /** What a project saved by v0.8.0 looks like: it doesn't know about old and new sounds. */
    juce::MemoryBlock asSavedBefore (AfaxProcessor& p)
    {
        juce::MemoryBlock now, before;
        p.getStateInformation (now);
        auto xml = juce::AudioProcessor::getXmlFromBinary (now.getData(), (int) now.getSize());
        REQUIRE (xml != nullptr);
        REQUIRE (xml->hasAttribute ("oldSound"));
        xml->removeAttribute ("oldSound");
        for (auto* line : xml->getChildByName ("EXTRAS")->getChildByName ("LINES")->getChildIterator())
            for (auto* v = line->getFirstChildElement(); v != nullptr;)
            {
                auto* next = v->getNextElement();
                if (v->getStringAttribute ("id") == "old_sound")
                    line->removeChildElement (v, true);
                v = next;
            }
        juce::AudioProcessor::copyXmlToBinary (*xml, before);
        return before;
    }

    void load (Rig& r, const juce::String& start, EffectId id)
    {
        for (const auto& e : r.p.getPresets().getEntries (id))
            if (e.name.startsWith (start))
            {
                REQUIRE (r.p.getPresets().load (e));
                r.p.serviceEffects();
                return;
            }
        FAIL ("no preset " << start);
    }
} // namespace

TEST_CASE ("Kaikuu keeps repeating with a resonant Echo Filter on", "[v100][diilei]")
{
    for (int type : { 1, 3 })
        for (bool old : { false, true })
        {
            Rig r (EffectId::diilei);
            effectOf (r, EffectId::diilei).setOldSound (old);
            for (const auto& [id, v] : std::vector<std::pair<const char*, float>> { { "sync", 0 }, { "time", 250 }, { "feedback", 107 }, { "mode", 0 }, { "drive", 0 },
                                                                                    { "tone", 20000 }, { "lowcut", 20 }, { "killdry", 1 }, { "level", 100 },
                                                                                    { "filter", (float) type }, { "filterfreq", 1000 }, { "filterreso", 80 } })
                r.set ("diilei." + juce::String (id), v);
            auto in = silence (48000 * 8);
            // A soft-edged tone that the filter lets through, well away from its resonance.
            const double hz = type == 1 ? 250.0 : 4000.0;
            for (int i = 0; i < 9600; ++i)
                for (int ch = 0; ch < 2; ++ch)
                    in.setSample (ch, i, 0.1f * (float) (std::sin (juce::MathConstants<double>::twoPi * hz * i / sr)
                                                         * (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / 9600.0))));
            const auto out = r.run (in);
            INFO ("type " << type << (old ? ", old: " : ": ") << level (out, 1.0, 2.0) << " then " << level (out, 3.0, 4.0) << " and " << level (out, 7.0, 8.0));
            if (old)
                CHECK (level (out, 3.0, 4.0) < level (out, 1.0, 2.0) - 20.0);
            else
                CHECK (level (out, 7.0, 8.0) > level (out, 1.0, 2.0) - 3.0);
            CHECK (out.getMagnitude (0, out.getNumSamples()) < 1.0f);
        }
}

TEST_CASE ("Mix below 100 % keeps every frequency where an effect has crossovers", "[v100][moltibandi][dissari]")
{
    for (auto id : { EffectId::moltibandi, EffectId::dissari })
        for (bool old : { false, true })
        {
            double deepest = 0.0;
            for (double hz : { 60.0, 100.0, 150.0, 200.0, 300.0, 600.0, 1500.0, 3000.0, 5000.0 })
            {
                Rig r (id);
                effectOf (r, id).setOldSound (old);
                if (id == EffectId::moltibandi)
                    for (const char* p : { "moltibandi.lowamount", "moltibandi.midamount", "moltibandi.highamount", "moltibandi.autogain" })
                        r.set (p, 0.0f);
                else
                {
                    r.set ("dissari.drive", 0.0f);
                    r.set ("dissari.autogain", 0.0f);
                    r.set ("dissari.cleanlow", 150.0f);
                }
                r.set (ParamIDs::mix, 50.0f);
                const auto in = tone (1.0, hz, 0.02f);
                const auto out = r.run (in);
                deepest = std::min (deepest, rmsDb (out, 24000) - rmsDb (in, 24000));
            }
            INFO (key (id) << (old ? ", old: " : ": ") << deepest << " dB at the thinnest place");
            if (old)
                CHECK (deepest < -6.0);
            else
                CHECK (deepest > -0.7);
        }
}

TEST_CASE ("The dry signal stays as it came in Bypass and at Mix 0 %", "[v100][moltibandi]")
{
    Rig r (EffectId::moltibandi);
    const auto in = noise (sr, 0.5, 0.2f, 11);
    auto same = [&] (const juce::AudioBuffer<float>& out)
    {
        float worst = 0.0f;
        for (int i = 12000; i < in.getNumSamples(); ++i)
            worst = std::max (worst, std::abs (out.getSample (0, i) - in.getSample (0, i)));
        return worst;
    };
    r.set (ParamIDs::mix, 0.0f);
    r.run (silence (4800));
    CHECK (same (r.run (in)) < 1.0e-6f);
    r.set (ParamIDs::mix, 50.0f);
    r.run (silence (4800));
    CHECK (same (r.run (in)) > 0.01f);
    r.set (ParamIDs::bypass, 1.0f);
    r.run (silence (4800));
    CHECK (same (r.run (in)) < 1.0e-6f);
}

TEST_CASE ("Moving Mix, Bypass and the effect makes no click where the dry signal turns", "[v100][moltibandi][smoothing]")
{
    Rig r (EffectId::moltibandi);
    r.set (ParamIDs::mix, 50.0f);
    const auto in = tone (0.3, 200.0, 0.3f);
    const float slope = 0.3f * (float) (juce::MathConstants<double>::twoPi * 200.0 / sr);
    auto steepest = [&in, &r]
    {
        const auto out = r.run (in);
        float worst = 0.0f;
        for (int i = 1; i < out.getNumSamples(); ++i)
            worst = std::max (worst, std::abs (out.getSample (0, i) - out.getSample (0, i - 1)));
        return worst;
    };
    juce::ignoreUnused (steepest());
    // The test tone holds a whole number of waves, so it runs on without a step from one to the next.
    for (const auto& [id, v] : std::vector<std::pair<const char*, float>> { { ParamIDs::mix, 0 }, { ParamIDs::mix, 60 }, { ParamIDs::bypass, 1 }, { ParamIDs::bypass, 0 },
                                                                            { ParamIDs::effect, (float) EffectId::iikuu }, { ParamIDs::effect, (float) EffectId::moltibandi } })
    {
        r.set (id, v);
        INFO (id << " to " << v);
        CHECK (steepest() < 1.8f * slope);
    }
}

TEST_CASE ("Output does nothing while Bypass is on", "[v100][processor]")
{
    Rig r (EffectId::iikuu);
    r.set (ParamIDs::outGain, 12.0f);
    const auto in = tone (0.5, 440.0, 0.1f);
    CHECK (rmsDb (r.run (in), 12000) == Approx (rmsDb (in, 12000) + 12.0).margin (0.1));
    r.set (ParamIDs::bypass, 1.0f);
    CHECK (rmsDb (r.run (in), 12000) == Approx (rmsDb (in, 12000)).margin (0.01));
}

TEST_CASE ("Projects from before v1.0.0 keep their sound until a preset is loaded", "[v100][processor]")
{
    auto& oldOne = *std::make_unique<Rig> (EffectId::moltibandi).release();
    const std::unique_ptr<Rig> owner (&oldOne);
    CHECK_FALSE (effectOf (oldOne, EffectId::moltibandi).isOldSound()); // a new instance has the new sound
    oldOne.p.getLines().select (1);
    oldOne.p.getLines().select (0);
    const auto before = asSavedBefore (oldOne.p);

    Rig r (EffectId::moltibandi);
    auto& e = effectOf (r, EffectId::moltibandi);
    r.p.setStateInformation (before.getData(), (int) before.getSize());
    for (auto id : { EffectId::moltibandi, EffectId::dissari, EffectId::diilei })
        CHECK (effectOf (r, id).isOldSound());
    CHECK_FALSE (effectOf (r, EffectId::iikuu).isOldSound()); // nothing changed there

    // Saved again by this version, it stays old.
    juce::MemoryBlock again;
    r.p.getStateInformation (again);
    Rig copy (EffectId::iikuu);
    copy.p.setStateInformation (again.getData(), (int) again.getSize());
    CHECK (effectOf (copy, EffectId::moltibandi).isOldSound());

    // A factory preset brings the new sound for its own effect; undo takes it back.
    load (r, "Drums", EffectId::moltibandi);
    CHECK_FALSE (e.isOldSound());
    CHECK (effectOf (r, EffectId::diilei).isOldSound());
    CHECK (r.p.getUndo().undo());
    CHECK (e.isOldSound());
    CHECK (r.p.getUndo().redo());
    CHECK_FALSE (e.isOldSound());

    // Version 2 was stored by the old project.
    r.p.getLines().select (1);
    CHECK (e.isOldSound());
    r.p.getLines().select (0);
    CHECK_FALSE (e.isOldSound());
}

TEST_CASE ("Users' presets keep the sound they were saved with", "[v100][presets]")
{
    Rig r (EffectId::diilei);
    auto& e = effectOf (r, EffectId::diilei);
    auto& presets = r.p.getPresets();
    const auto folder = presets.getUserFolder (EffectId::diilei);
    const auto file = folder.getChildFile ("V100 test preset.afaxpreset");
    for (bool old : { false, true })
    {
        e.setOldSound (old);
        REQUIRE (presets.saveUser (EffectId::diilei, "V100 test preset", PresetPurpose::none, {}));
        e.setOldSound (! old);
        load (r, "V100 test preset", EffectId::diilei);
        CHECK (e.isOldSound() == old);
    }
    // One from v0.8.0 says nothing about it.
    auto xml = juce::XmlDocument::parse (file);
    REQUIRE (xml != nullptr);
    xml->removeAttribute ("sound");
    REQUIRE (xml->writeTo (file));
    e.setOldSound (false);
    load (r, "V100 test preset", EffectId::diilei);
    CHECK (e.isOldSound());
    CHECK (file.deleteFile());
}
