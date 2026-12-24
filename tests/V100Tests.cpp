// v1.0.0: the audit's findings, fixed for new sounds and left alone in old projects, and
// Väpättäjä's rotary speaker and stompbox.
#include "TestRig.h"
#include "PluginEditor.h"
#include "effects/Flainsari.h"
#include <catch2/catch_approx.hpp>
#include <complex>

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
        for (const char* list : { "oldSound", "v1Sound" })
        {
            REQUIRE (xml->hasAttribute (list));
            xml->removeAttribute (list);
        }
        for (auto* line : xml->getChildByName ("EXTRAS")->getChildByName ("LINES")->getChildIterator())
            for (auto* v = line->getFirstChildElement(); v != nullptr;)
            {
                auto* next = v->getNextElement();
                if (const auto id = v->getStringAttribute ("id"); id == "old_sound" || id == "v1_sound")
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
            effectOf (r, EffectId::diilei).setSound (old ? Effect::Sound::beforeV1 : Effect::Sound::latest);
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
                effectOf (r, id).setSound (old ? Effect::Sound::beforeV1 : Effect::Sound::latest);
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
    CHECK_FALSE (effectOf (oldOne, EffectId::moltibandi).isFromBeforeV1()); // a new instance has the new sound
    oldOne.p.getLines().select (1);
    oldOne.p.getLines().select (0);
    const auto before = asSavedBefore (oldOne.p);

    Rig r (EffectId::moltibandi);
    auto& e = effectOf (r, EffectId::moltibandi);
    r.p.setStateInformation (before.getData(), (int) before.getSize());
    for (auto id : { EffectId::moltibandi, EffectId::dissari, EffectId::diilei, EffectId::loyly })
        CHECK (effectOf (r, id).isFromBeforeV1());
    CHECK_FALSE (effectOf (r, EffectId::iikuu).isFromBeforeV1()); // nothing changed there

    // Saved again by this version, it stays old.
    juce::MemoryBlock again;
    r.p.getStateInformation (again);
    Rig copy (EffectId::iikuu);
    copy.p.setStateInformation (again.getData(), (int) again.getSize());
    CHECK (effectOf (copy, EffectId::moltibandi).isFromBeforeV1());

    // A factory preset brings the new sound for its own effect; undo takes it back.
    load (r, "Drums", EffectId::moltibandi);
    CHECK_FALSE (e.isFromBeforeV1());
    CHECK (effectOf (r, EffectId::diilei).isFromBeforeV1());
    CHECK (r.p.getUndo().undo());
    CHECK (e.isFromBeforeV1());
    CHECK (r.p.getUndo().redo());
    CHECK_FALSE (e.isFromBeforeV1());

    // Version 2 was stored by the old project.
    r.p.getLines().select (1);
    CHECK (e.isFromBeforeV1());
    r.p.getLines().select (0);
    CHECK_FALSE (e.isFromBeforeV1());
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
        e.setSound (old ? Effect::Sound::beforeV1 : Effect::Sound::latest);
        REQUIRE (presets.saveUser (EffectId::diilei, "V100 test preset", PresetPurpose::none, {}));
        e.setSound (old ? Effect::Sound::latest : Effect::Sound::beforeV1);
        load (r, "V100 test preset", EffectId::diilei);
        CHECK (e.isFromBeforeV1() == old);
    }
    // One from v0.8.0 says nothing about it.
    auto xml = juce::XmlDocument::parse (file);
    REQUIRE (xml != nullptr);
    xml->removeAttribute ("sound");
    REQUIRE (xml->writeTo (file));
    e.setSound (Effect::Sound::latest);
    load (r, "V100 test preset", EffectId::diilei);
    CHECK (e.isFromBeforeV1());
    CHECK (file.deleteFile());
}

//==============================================================================
namespace
{
    const Flainsari& flanger (Rig& r) { return static_cast<const Flainsari&> (effectOf (r, EffectId::flainsari)); }

    struct Swing { double turns = 0.0, db = 0.0, cents = 0.0; }; // times a second, loudest to quietest, to each side

    /** How a steady note swings in loudness and pitch on one side. */
    Swing swingOf (const juce::AudioBuffer<float>& b, double hz, double from, int ch = 0)
    {
        // The note turned down to 0 Hz and smoothed leaves its level and phase, a thousand times a second.
        constexpr int hop = 48;
        std::vector<std::complex<double>> z;
        std::array<std::complex<double>, 5> low {};
        const double k = 1.0 - std::exp (-juce::MathConstants<double>::twoPi * 0.25 * hz / sr);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            auto v = (double) b.getSample (ch, i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / sr);
            for (auto& l : low)
                v = l += k * (v - l);
            if (i % hop == 0 && i >= (int) (from * sr))
                z.push_back (v);
        }
        std::vector<double> db, cents;
        for (size_t i = 1; i < z.size(); ++i)
        {
            db.push_back (20.0 * std::log10 (std::abs (z[i]) + 1.0e-9));
            cents.push_back (1200.0 * std::log2 (1.0 + std::arg (z[i] / z[i - 1]) * sr / hop / (juce::MathConstants<double>::twoPi * hz)));
        }
        Swing s;
        const auto [quiet, loud] = std::minmax_element (db.begin(), db.end());
        const auto [flat, sharp] = std::minmax_element (cents.begin(), cents.end());
        s.db = *loud - *quiet;
        s.cents = 0.5 * (*sharp - *flat);
        const double middle = 0.5 * (*loud + *quiet), margin = 0.1 * s.db;
        int rises = 0;
        double first = 0.0, last = 0.0;
        for (size_t i = 0, below = 0; i < db.size(); ++i) // from clearly quiet to clearly loud
        {
            if (db[i] < middle - margin)
                below = 1;
            else if (below == 1 && db[i] > middle + margin)
            {
                below = 0;
                (rises == 0 ? first : last) = (double) i * hop / sr;
                ++rises;
            }
        }
        s.turns = rises > 1 ? (rises - 1) / (last - first) : 0.0;
        return s;
    }
} // namespace

TEST_CASE ("The rotary speaker bends and pulses every note once per turn", "[v100][flanger][rotary]")
{
    Rig r (EffectId::flainsari);
    const juce::String k ("flainsari.");
    r.set (k + "style", (float) Flainsari::rotary);
    r.set (k + "feedback", 0.0f);
    r.set (k + "autogain", 0.0f);
    for (int speed : { (int) Flainsari::slow, (int) Flainsari::fast })
    {
        const double horn = speed == Flainsari::slow ? 0.8 : 6.7;
        r.set (k + "rotor", (float) speed);
        r.run (silence (12 * 48000)); // the drum needs its time
        for (double hz : { 150.0, 2500.0, 5000.0 })
        {
            INFO (hz << " Hz, rotor " << speed);
            const auto s = swingOf (r.run (tone (speed == Flainsari::slow ? 8.0 : 3.0, hz, 0.1f)), hz, 0.2);
            const double turns = hz < 800.0 ? 0.85 * horn : horn; // the drum is geared lower
            CHECK (s.turns == Approx (turns).epsilon (0.03));     // once, not two or three times as a comb would
            CHECK (s.db > 3.0);
            CHECK (s.db < 12.0);
            // The rotor's size: the way to the microphone changes by 0.56 ms to each side in the horn, 0.35 ms in the drum.
            const double wobble = 1731.0 * juce::MathConstants<double>::twoPi * turns * (hz < 800.0 ? 0.00035 : 0.00056);
            CHECK (s.cents == Approx (wobble).epsilon (0.12));
        }
    }
}

TEST_CASE ("The rotors take a moment to speed up, and the brake parks them facing you", "[v100][flanger][rotary]")
{
    Rig r (EffectId::flainsari);
    const juce::String k ("flainsari.");
    r.set (k + "style", (float) Flainsari::rotary);
    r.set (k + "autogain", 0.0f);
    r.set (k + "feedback", 0.0f);
    r.set (k + "stereo", 0.0f);
    r.set (k + "age", 0.0f);
    r.run (silence (48000));
    CHECK (flanger (r).turnsNow() == Approx (0.8f).margin (0.01));

    const auto in = tone (1.0, 1000.0, 0.25f);
    r.set (k + "rotor", (float) Flainsari::fast);
    r.run (silence (4800));
    CHECK (flanger (r).turnsNow() < 3.0f);
    r.run (silence (2 * 48000));
    CHECK (flanger (r).turnsNow() == Approx (6.7f).margin (0.1));

    r.set (k + "rotor", (float) Flainsari::brake);
    r.run (silence (48000 / 2));
    CHECK (flanger (r).turnsNow() > 1.0f); // still rolling
    r.run (silence (20 * 48000));
    CHECK (flanger (r).turnsNow() == 0.0f);
    CHECK (flanger (r).responseNow (150.0f) == Approx (0.0f).margin (0.1));
    CHECK (flanger (r).responseNow (3000.0f) > -0.6f); // the brightest place to stand
    CHECK (swingOf (r.run (in), 1000.0, 0.3).db < 0.1);

    r.set (k + "rotor", (float) Flainsari::asRate);
    r.set (k + "rate", 3.0f);
    r.run (silence (4 * 48000));
    CHECK (flanger (r).turnsNow() == Approx (3.0f).margin (0.05));
    r.set (k + "sync", 1.0f);
    r.set (k + "note", 6.0f); // eighths at 120 bpm
    r.run (silence (4 * 48000));
    CHECK (flanger (r).turnsNow() == Approx (4.0f).margin (0.05));
}

TEST_CASE ("Throwing the rotor's switch makes no click", "[v100][flanger][rotary][smoothing]")
{
    Rig r (EffectId::flainsari);
    const juce::String k ("flainsari.");
    r.set (k + "style", (float) Flainsari::rotary);
    const auto in = tone (0.25, 200.0, 0.25f);
    juce::AudioBuffer<float> both (2, 2 * in.getNumSamples()); // before and after the switch
    for (int speed : { 0, 1, 2, 0, 3, 1, 0, 2, 1 })
    {
        INFO ("rotor " << speed);
        for (int half = 0; half < 2; ++half)
        {
            if (half == 1)
                r.set (k + "rotor", (float) speed);
            const auto out = r.run (in);
            for (int ch = 0; ch < 2; ++ch)
                both.copyFrom (ch, half * in.getNumSamples(), out, ch, 0, in.getNumSamples());
        }
        CHECK (loudestClickDb (both, 2400) < -62.0);
    }
}

TEST_CASE ("The stompbox sweeps over four octaves, and the older styles as before", "[v100][flanger]")
{
    Rig r (EffectId::flainsari);
    const juce::String k ("flainsari.");
    r.set (k + "rate", 0.5f);
    r.set (k + "depth", 100.0f);
    r.set (k + "manual", 2.0f);
    for (int style : { (int) Flainsari::jet, (int) Flainsari::tape, (int) Flainsari::studio70s, (int) Flainsari::stompbox })
    {
        INFO ("style " << style);
        r.set (k + "style", (float) style);
        r.run (silence (4800));
        float shortest = 100.0f, longest = 0.0f;
        for (int i = 0; i < 3 * 48000; i += 480)
        {
            r.run (silence (480));
            shortest = std::min (shortest, flanger (r).delayNow());
            longest = std::max (longest, flanger (r).delayNow());
        }
        const double octaves = std::log2 (longest / shortest);
        CHECK (octaves == Approx (style == Flainsari::stompbox ? 4.5 : 0.96).margin (0.1));
    }
}

TEST_CASE ("Automation of the flanger's Style from before v1.0.0 plays the same styles", "[v100][flanger][choices]")
{
    AfaxProcessor p;
    auto* style = dynamic_cast<juce::AudioParameterChoice*> (p.getState().getParameter ("flainsari.style"));
    REQUIRE (style != nullptr);
    REQUIRE (style->choices.size() == 6);
    for (int i = 0; i < 4; ++i)
    {
        style->setValueNotifyingHost ((float) i / 3.0f); // where a list of four keeps them
        CHECK (style->getIndex() == i);
    }
    for (int i = 0; i < 6; ++i)
    {
        style->setValueNotifyingHost (style->convertTo0to1 ((float) i));
        CHECK (style->getIndex() == i);
    }
}

TEST_CASE ("One click on the preset name opens the list once", "[v100][browser]")
{
    juce::ScopedJuceInitialiser_GUI init;
    EditorView::PresetNameBox box;
    box.setSize (200, 32);
    int calls = 0;
    box.onOpen = [&] { ++calls; };
    auto event = [&] (int mods)
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { 190.0f, 16.0f }, juce::ModifierKeys (mods),
                                 juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                                 juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                                 &box, &box, now, { 190.0f, 16.0f }, now, 1, true);
    };
    // However long the button is held and however much the hand shakes. Each further call would close the list again.
    box.mouseDown (event (juce::ModifierKeys::leftButtonModifier));
    CHECK (calls == 1);
    box.mouseDrag (event (juce::ModifierKeys::leftButtonModifier));
    box.mouseUp (event (juce::ModifierKeys::leftButtonModifier));
    CHECK (calls == 1);
    box.mouseDown (event (juce::ModifierKeys::rightButtonModifier));
    box.mouseUp (event (juce::ModifierKeys::rightButtonModifier));
    CHECK (calls == 1);
}

TEST_CASE ("Loyly crackles softly, and stays below quiet music", "[v100][loyly]")
{
    // What a low tone gets on top of it above 6 kHz, next to how loud the tone is. Grain Tone keeps the hiss out of the way.
    auto clicks = [] (float level, float grain, float crackle, bool old, double aboveHz = 6000.0)
    {
        Rig r (EffectId::loyly);
        r.set ("loyly.character", 4.0f);
        r.set ("loyly.warmth", 0.0f);
        r.set ("loyly.graintone", 1000.0f);
        r.set ("loyly.grain", grain);
        r.set ("loyly.crackle", crackle);
        r.p.getEffectHost().get ((int) EffectId::loyly).setSound (old ? Effect::Sound::beforeV1 : Effect::Sound::latest);
        // The helper listens above an eighth of the rate it is told.
        return loudestClickDb (r.run (tone (6.0, 100.0, level)), 48000, 48000.0 * 6000.0 / aboveHz) - juce::Decibels::gainToDecibels ((double) level);
    };
    for (const float level : { 0.5f, 0.01f })
        for (const auto& [grain, crackle] : std::vector<std::pair<float, float>> { { 15.0f, 0.0f }, { 25.0f, 15.0f }, { 50.0f, 40.0f }, { 100.0f, 100.0f } })
        {
            const double before = clicks (level, grain, crackle, true), now = clicks (level, grain, crackle, false);
            INFO ("level " << level << ", Grain " << grain << ", Crackle " << crackle << ": " << before << " dB before, " << now << " dB now");
            CHECK (now < -20.0);
            CHECK (now < before - 12.0);
            if (grain < 30.0f)
                CHECK (now < -45.0);
        }
    CHECK (clicks (0.5f, 50.0f, 40.0f, false, 1500.0) > clicks (0.5f, 50.0f, 0.0f, false, 1500.0) + 6.0); // it still crackles
}

TEST_CASE ("Murskaaja stays within full scale with Mu-law, much Noise and few Bits", "[v100][bittikrassari]")
{
    // Mu-law steps are far apart at the top. A step above full scale used to come out up to 60 dB louder than full scale.
    const auto in = noise (sr, 0.5, 1.0f, 5);
    for (const bool broken : { false, true })
        for (const float bits : { 1.0f, 1.4f, 2.0f, 3.0f, 6.0f })
        {
            Rig r (EffectId::bittikrassari);
            r.set ("bittikrassari.model", broken ? 3.0f : 0.0f);
            r.set ("bittikrassari.quantizer", 1.0f);
            r.set ("bittikrassari.bits", bits);
            r.set ("bittikrassari.noise", 100.0f);
            const auto out = r.run (in);
            INFO ((broken ? "Broken Digital, " : "Mu-law, ") << bits << " bits");
            CHECK (out.getMagnitude (0, out.getNumSamples()) <= 1.0001f);
            CHECK (out.getMagnitude (0, out.getNumSamples()) > 0.1f);
        }
}
