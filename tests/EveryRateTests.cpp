// After v1.0.0: effects sound at 88.2 kHz and up as they do at 48 kHz, where their presets were made (D83), and
// projects, versions, presets and stacks from v1.0.0 keep what they had.
#include "TestRig.h"
#include <array>
#include <random>

using namespace afax;
using namespace afax::test;

namespace
{
    using Sound = Effect::Sound;
    using Settings = std::vector<std::pair<const char*, float>>;

    Effect& effectOf (AfaxProcessor& p, EffectId id) { return p.getEffectHost().get ((int) id); }

    /** The same two seconds at 48, 96 or 192 kHz: noise up to 20 kHz that comes in bursts, a little different on each side. */
    juce::AudioBuffer<float> bursts (double sr)
    {
        constexpr int tones = 160;
        const int n = (int) (2.0 * sr);
        auto b = silence (n);
        std::mt19937 random (7);
        std::uniform_real_distribution<double> any (0.0, 1.0);
        for (int k = 0; k < tones; ++k)
        {
            const double hz = 40.0 * std::pow (500.0, (k + any (random)) / tones);
            const auto turn = std::polar (1.0, juce::MathConstants<double>::twoPi * hz / sr);
            for (int ch = 0; ch < 2; ++ch)
            {
                auto at = std::polar (0.03, juce::MathConstants<double>::twoPi * any (random));
                for (int i = 0; i < n; ++i, at *= turn)
                    b.addSample (ch, i, (float) at.real());
            }
        }
        for (int i = 0; i < n; ++i)
        {
            const float loud = 0.1f + 0.9f * (float) std::exp (-8.0 * std::fmod (i / sr, 0.25));
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, loud * b.getSample (ch, i));
        }
        return b;
    }

    constexpr int numBands = 22; // third-octaves from 125 Hz to 16 kHz
    double middleOf (int band) { return 125.0 * std::pow (2.0, band / 3.0); }

    std::array<double, numBands> bandsOf (const juce::AudioBuffer<float>& b, double sr)
    {
        const int order = 16 + juce::roundToInt (std::log2 (sr / 48000.0)), size = 1 << order; // as long in seconds at every rate
        juce::dsp::FFT fft (order);
        std::array<double, numBands> power {};
        for (int ch = 0; ch < 2; ++ch)
        {
            std::vector<float> d ((size_t) size * 2, 0.0f);
            const int start = b.getNumSamples() - size;
            for (int i = 0; i < size; ++i)
                d[(size_t) i] = b.getSample (ch, start + i) * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / size));
            fft.performFrequencyOnlyForwardTransform (d.data());
            for (int k = 1; k < size / 2; ++k)
                if (const int band = juce::roundToInt (3.0 * std::log2 (k * sr / size / 125.0)); band >= 0 && band < numBands)
                    power[(size_t) band] += (double) d[(size_t) k] * d[(size_t) k];
        }
        for (auto& p : power)
            p = 10.0 * std::log10 (p * (48000.0 / sr) * (48000.0 / sr) + 1.0e-30);
        return power;
    }

    std::array<double, numBands> heard (EffectId id, const Settings& settings, double sr, Sound sound)
    {
        Rig r (id, sr);
        effectOf (r.p, id).setSound (sound);
        for (const auto& [name, value] : settings)
            r.set (r.p.getState().getParameter (name) != nullptr ? juce::String (name) : key (id) + "." + name, value);
        return bandsOf (r.run (bursts (sr)), sr);
    }

    /** The third-octave up to `highest` that differs most from 48 kHz, in dB with its sign; `where` says which. */
    double worst (EffectId id, const Settings& settings, double sr, Sound sound, double highest, double& where)
    {
        const auto at48 = heard (id, settings, 48000.0, sound), here = heard (id, settings, sr, sound);
        const double loudest = *std::max_element (at48.begin(), at48.end());
        double most = 0.0;
        for (int b = 0; b < numBands; ++b)
            if (middleOf (b) < 1.1 * highest && at48[(size_t) b] > loudest - 40.0) // quieter ones are not heard next to it
                if (const double d = here[(size_t) b] - at48[(size_t) b]; std::abs (d) > std::abs (most))
                {
                    most = d;
                    where = middleOf (b);
                }
        return most;
    }

    /** At 96 and 192 kHz as at 48 kHz, within `limit` dB in every third-octave. It wasn't in v1.0.0, and projects from then keep it. */
    void checkEveryRate (EffectId id, const Settings& settings, double limit, double highest = 16000.0)
    {
        for (double sr : { 96000.0, 192000.0 })
        {
            double nowAt = 0.0, thenAt = 0.0;
            const double now = worst (id, settings, sr, Sound::latest, highest, nowAt), then = worst (id, settings, sr, Sound::v1, highest, thenAt);
            INFO (key (id) << " at " << sr << " Hz: " << now << " dB at " << nowAt << " Hz; in v1.0.0 " << then << " dB at " << thenAt << " Hz");
            CHECK (std::abs (now) < limit);
            CHECK (std::abs (then) > 2.0 * limit);
        }
    }
    /** How loud a steady tone comes out, every 20 ms of six seconds. */
    std::vector<double> levels (EffectId id, const Settings& settings, double sr, Sound sound)
    {
        Rig r (id, sr);
        effectOf (r.p, id).setSound (sound);
        for (const auto& [name, value] : settings)
            r.set (key (id) + "." + name, value);
        auto in = silence ((int) (6.0 * sr));
        for (int i = 0; i < in.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                in.setSample (ch, i, 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 500.0 * i / sr));
        const auto out = r.run (in);
        const int length = (int) (0.02 * sr);
        std::vector<double> db;
        for (int at = 0; at + length <= out.getNumSamples(); at += length)
            db.push_back (juce::Decibels::gainToDecibels ((double) out.getRMSLevel (0, at, length), -40.0));
        return db;
    }

    /** What an effect does by chance, such as dropouts, it does at 96 kHz when it does it at 48 kHz. */
    void checkMoments (EffectId id, const Settings& settings)
    {
        auto apart = [&] (Sound sound)
        {
            const auto a = levels (id, settings, 48000.0, sound), b = levels (id, settings, 96000.0, sound);
            double most = 0.0;
            for (size_t k = 0; k < std::min (a.size(), b.size()); ++k)
                most = std::max (most, std::abs (a[k] - b[k]));
            return most;
        };
        const double now = apart (Sound::latest), then = apart (Sound::v1);
        INFO (key (id) << ": " << now << " dB apart at most, in v1.0.0 " << then << " dB");
        CHECK (now < 1.0);
        CHECK (then > 6.0);
    }
} // namespace

TEST_CASE ("Piu-Pau has its notches in the same places at every sample rate", "[rates][feisseri]")
{
    for (const float sharp : { 0.0f, 100.0f })
        checkEveryRate (EffectId::feisseri, { { "stages", 4 }, { "centre", 4000 }, { "depth", 20 }, { "rate", 0.02f }, { "feedback", 60 }, { "style", 1 }, { "sharp", sharp } }, 0.3);
    checkEveryRate (EffectId::feisseri, { { "centre", 4000 }, { "depth", 0 }, { "feedback", 60 }, { "style", 3 } }, 0.3);
}

TEST_CASE ("Vapattaja rings at the same pitch at every sample rate", "[rates][flainsari]")
{
    for (const Settings& comb : { Settings { { "manual", 1.0f }, { "depth", 0 }, { "feedback", 90 } },
                                  Settings { { "manual", 0.4f }, { "depth", 0 }, { "feedback", -90 }, { "style", 5 } },
                                  Settings { { "manual", 0.5f }, { "depth", 0 }, { "feedback", 90 }, { "style", 4 }, { "rotor", 2 } } })
        checkEveryRate (EffectId::flainsari, comb, 0.3);
}

TEST_CASE ("Suodatin bites as hard and rings as bright at every sample rate", "[rates][suodatin]")
{
    // The scream of Grit as a band-pass and as a low-pass, a comb, and a spiral of shifted copies.
    checkEveryRate (EffectId::suodatin, { { "type", 17 }, { "cutoff", 1600 }, { "resonance", 25 }, { "drive", 40 }, { "autogain", 0 } }, 0.3);
    checkEveryRate (EffectId::suodatin, { { "type", 6 }, { "cutoff", 2500 }, { "resonance", 80 }, { "drive", 60 }, { "autogain", 0 } }, 0.3);
    checkEveryRate (EffectId::suodatin, { { "type", 14 }, { "cutoff", 700 }, { "resonance", 90 }, { "autogain", 0 } }, 0.3);
    checkEveryRate (EffectId::suodatin, { { "type", 19 }, { "cutoff", 1000 }, { "resonance", 90 }, { "autogain", 0 } }, 0.3);
}

TEST_CASE ("Murskaaja crushes the same way at every sample rate", "[rates][bittikrassari]")
{
    checkEveryRate (EffectId::bittikrassari, { { "model", 1 }, { "bits", 9 }, { "rate", 30000 }, { "mix", 50 } }, 1.2); // a sampler next to the dry sound
    checkMoments (EffectId::bittikrassari, { { "model", 3 }, { "glitch", 100 }, { "bits", 10 }, { "rate", 9000 } });
}

TEST_CASE ("Suodatin's filters keep the treble that they let through", "[rates][suodatin]")
{
    // The high-pass at 200 Hz: a flat line in its picture from 3 kHz up.
    auto levelAt = [] (double hz, double sr, Sound sound)
    {
        Rig r (EffectId::suodatin, sr);
        effectOf (r.p, EffectId::suodatin).setSound (sound);
        for (const auto& [name, value] : Settings { { "type", 11 }, { "cutoff", 200 }, { "resonance", 0 }, { "drive", 0 }, { "autogain", 0 } })
            r.set (juce::String ("suodatin.") + name, value);
        auto in = silence ((int) sr);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < in.getNumSamples(); ++i)
                in.setSample (ch, i, 0.05f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
        return rmsDb (r.run (in), (int) (0.5 * sr));
    };
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const double usual = levelAt (3000.0, sr, Sound::latest);
        INFO ("at " << sr << " Hz: " << levelAt (10000.0, sr, Sound::latest) - usual << " dB at 10 kHz, " << levelAt (16000.0, sr, Sound::latest) - usual << " dB at 16 kHz");
        CHECK (std::abs (levelAt (10000.0, sr, Sound::latest) - usual) < 0.1);
        CHECK (std::abs (levelAt (16000.0, sr, Sound::latest) - usual) < 0.2);
    }
    CHECK (levelAt (16000.0, 48000.0, Sound::v1) < levelAt (3000.0, 48000.0, Sound::v1) - 3.0); // as it was
}

TEST_CASE ("Loyly hisses as loud at every sample rate", "[rates][loyly]")
{
    auto hiss = [] (double sr, Sound sound) // what Grain adds
    {
        Rig with (EffectId::loyly, sr), without (EffectId::loyly, sr);
        for (auto* r : { &with, &without })
        {
            effectOf (r->p, EffectId::loyly).setSound (sound);
            for (const auto& [name, value] : Settings { { "warmth", 0 }, { "autogain", 0 }, { "graintone", 8000 }, { "grain", r == &with ? 100.0f : 0.0f } })
                r->set (juce::String ("loyly.") + name, value);
        }
        const auto in = bursts (sr);
        auto a = with.run (in);
        const auto b = without.run (in);
        for (int ch = 0; ch < 2; ++ch)
            a.addFrom (ch, 0, b, ch, 0, a.getNumSamples(), -1.0f);
        return bandsOf (a, sr);
    };
    for (double sr : { 96000.0, 192000.0 })
    {
        const auto usual = hiss (48000.0, Sound::latest), now = hiss (sr, Sound::latest), then = hiss (sr, Sound::v1);
        for (int band = 9; band < 19; ++band) // from 1 to 8 kHz, where a third of an octave holds enough of it to measure
        {
            INFO (middleOf (band) << " Hz at " << sr << ": " << now[(size_t) band] - usual[(size_t) band] << " dB, in v1.0.0 " << then[(size_t) band] - usual[(size_t) band] << " dB");
            CHECK (std::abs (now[(size_t) band] - usual[(size_t) band]) < 1.0);
            CHECK (then[(size_t) band] < usual[(size_t) band] - 1.5);
        }
    }
}

TEST_CASE ("Loyly's worn machine fails at the same moments at every sample rate", "[rates][loyly]")
{
    checkMoments (EffectId::loyly, { { "worn", 90 }, { "grain", 0 }, { "warmth", 0 }, { "autogain", 0 } });
}

TEST_CASE ("Shhh! works as hard with every buffer size and sample rate", "[rates][diiassari]")
{
    // Vowels, and an S that is now low and now high, so that Auto-Track is always on its way.
    auto speech = [] (double sr)
    {
        auto b = silence ((int) (3.0 * sr));
        std::mt19937 random (3);
        std::uniform_real_distribution<double> any (0.0, juce::MathConstants<double>::twoPi);
        std::vector<std::pair<double, double>> hiss[2]; // the same at every rate
        for (int k = 0; k < 60; ++k)
        {
            hiss[0].emplace_back (3600.0 + 15.0 * k, any (random));
            hiss[1].emplace_back (7200.0 + 35.0 * k, any (random));
        }
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr, at = std::fmod (t, 0.3);
            double x = 0.0;
            if (at < 0.2)
                for (int h = 1; h < 12; ++h)
                    x += 0.15 / h * std::sin (juce::MathConstants<double>::twoPi * 150.0 * h * t);
            else
                for (const auto& [hz, phase] : hiss[(int) (t / 0.3) % 2])
                    x += 0.012 * std::sin (juce::MathConstants<double>::twoPi * hz * t + phase);
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, (float) x);
        }
        return b;
    };
    auto hissDb = [&] (double sr, int size, Sound sound)
    {
        AfaxProcessor p;
        juce::ScopedJuceInitialiser_GUI init;
        p.setPlayConfigDetails (2, 2, sr, size);
        p.prepareToPlay (sr, size);
        auto set = [&p] (const juce::String& id, float v)
        {
            auto* prm = p.getState().getParameter (id);
            REQUIRE (prm != nullptr);
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            p.serviceEffects();
        };
        set (ParamIDs::effect, (float) EffectId::diiassari);
        set (ParamIDs::gainMatch, 0.0f);
        set ("diiassari.freq", 5500.0f);
        set ("diiassari.threshold", -20.0f);
        set ("diiassari.range", 24.0f);
        effectOf (p, EffectId::diiassari).setSound (sound);
        p.prepareToPlay (sr, size);
        auto b = speech (sr);
        juce::MidiBuffer midi;
        for (int at = 0; at < b.getNumSamples(); at += size)
        {
            juce::AudioBuffer<float> part (b.getArrayOfWritePointers(), 2, at, std::min (size, b.getNumSamples() - at));
            p.processBlock (part, midi);
        }
        const auto bands = bandsOf (b, sr);
        return bands[(size_t) juce::roundToInt (3.0 * std::log2 (8000.0 / 125.0))];
    };
    const double usual = hissDb (48000.0, 256, Sound::latest);
    CHECK (juce::exactlyEqual (usual, hissDb (48000.0, 256, Sound::v1))); // the presets were made like this
    double most = 0.0, then = 0.0;
    for (int size : { 32, 100, 1024 })
    {
        most = std::max (most, std::abs (hissDb (48000.0, size, Sound::latest) - usual));
        then = std::max (then, std::abs (hissDb (48000.0, size, Sound::v1) - usual));
    }
    INFO ("other buffer sizes: " << most << " dB, in v1.0.0 " << then << " dB");
    CHECK (most < 0.01);
    CHECK (then > 0.5);
    for (double sr : { 96000.0, 192000.0 })
        CHECK (std::abs (hissDb (sr, 256, Sound::latest) - usual) < 0.5);

    // Cymbals and everything else at once: which band is loudest hangs on what each of them lets through at the top.
    checkEveryRate (EffectId::diiassari, { { "freq", 9000 }, { "threshold", -30 }, { "range", 24 } }, 0.2);
}

TEST_CASE ("At 44.1 and 48 kHz the sound of v1.0.0 and the latest one are the same", "[rates]")
{
    for (double sr : { 44100.0, 48000.0 })
        for (const auto& [id, settings] : std::vector<std::pair<EffectId, Settings>> { { EffectId::feisseri, { { "feedback", 80 }, { "style", 0 } } },
                                                                                       { EffectId::flainsari, { { "feedback", 80 }, { "manual", 1 } } },
                                                                                       { EffectId::bittikrassari, { { "bits", 5 }, { "rate", 9000 }, { "noise", 30 }, { "jitter", 30 }, { "wobble", 30 } } },
                                                                                       { EffectId::loyly, { { "grain", 60 }, { "worn", 60 }, { "wobble", 40 } } } })
        {
            Rig now (id, sr), then (id, sr);
            effectOf (then.p, id).setSound (Sound::v1);
            REQUIRE (effectOf (then.p, id).isFromV1());
            for (auto* r : { &now, &then })
                for (const auto& [name, value] : settings)
                    r->set (key (id) + "." + name, value);
            const auto in = bursts (sr), a = now.run (in), b = then.run (in);
            bool same = true;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < a.getNumSamples(); ++i)
                    same = same && juce::exactlyEqual (a.getSample (ch, i), b.getSample (ch, i));
            INFO (key (id) << " at " << sr << " Hz");
            CHECK (same);
        }
}

//==============================================================================
namespace
{
    std::unique_ptr<juce::XmlElement> stateOf (AfaxProcessor& p)
    {
        juce::MemoryBlock data;
        p.getStateInformation (data);
        auto xml = juce::AudioProcessor::getXmlFromBinary (data.getData(), (int) data.getSize());
        REQUIRE (xml != nullptr);
        return xml;
    }

    void giveState (AfaxProcessor& p, const juce::XmlElement& xml)
    {
        juce::MemoryBlock data;
        juce::AudioProcessor::copyXmlToBinary (xml, data);
        p.setStateInformation (data.getData(), (int) data.getSize());
    }

    /** v1.0.0 didn't write whose sound of its own time an effect has: takes that out of a project, a stack or a preset. */
    void asFromV1 (juce::XmlElement& xml)
    {
        xml.removeAttribute ("v1Sound");
        for (auto* e = xml.getFirstChildElement(); e != nullptr;)
        {
            auto* next = e->getNextElement();
            if (e->getStringAttribute ("id") == "v1_sound")
                xml.removeChildElement (e, true);
            else
                asFromV1 (*e);
            e = next;
        }
    }

    void loadFactoryPreset (Rig& r, EffectId id)
    {
        for (const auto& e : r.p.getPresets().getEntries (id))
            if (e.kind == PresetManager::Entry::Kind::factory)
            {
                REQUIRE (r.p.getPresets().load (e));
                r.p.serviceEffects();
                return;
            }
        FAIL ("no factory preset");
    }
} // namespace

TEST_CASE ("Projects from v1.0.0 keep their sound until a preset is loaded", "[rates][processor]")
{
    constexpr auto id = EffectId::feisseri;
    Rig first (id);
    CHECK (effectOf (first.p, id).getSound() == Sound::latest); // a new instance has the latest sound
    first.p.getLines().select (1);
    first.p.getLines().select (0);
    auto xml = stateOf (first.p);
    REQUIRE (xml->hasAttribute ("oldSound")); // v1.0.0 wrote this one, empty
    REQUIRE (xml->hasAttribute ("v1Sound"));
    asFromV1 (*xml);

    Rig r (EffectId::iikuu);
    giveState (r.p, *xml);
    auto& e = effectOf (r.p, id);
    CHECK (e.getSound() == Sound::v1);
    CHECK (effectOf (r.p, EffectId::moltibandi).getSound() == Sound::latest); // nothing changed there since
    CHECK (effectOf (r.p, EffectId::takakontti).getSound() == Sound::latest);

    // Saved again by this version, it stays as it is. So does a project of this version.
    Rig copy (EffectId::iikuu);
    giveState (copy.p, *stateOf (r.p));
    CHECK (effectOf (copy.p, id).getSound() == Sound::v1);
    giveState (copy.p, *stateOf (first.p));
    CHECK (effectOf (copy.p, id).getSound() == Sound::latest);

    // One from before v1.0.0 has neither list. An effect that didn't change in v1.0.0 sounded then as it did in v1.0.0.
    auto older = std::make_unique<juce::XmlElement> (*xml);
    older->removeAttribute ("oldSound");
    giveState (copy.p, *older);
    CHECK (effectOf (copy.p, id).getSound() == Sound::v1);
    CHECK (effectOf (copy.p, EffectId::diilei).getSound() == Sound::beforeV1);

    // A factory preset brings the latest sound for its own effect; undo takes it back.
    loadFactoryPreset (r, id);
    CHECK (e.getSound() == Sound::latest);
    CHECK (r.p.getUndo().undo());
    CHECK (e.getSound() == Sound::v1);
    CHECK (r.p.getUndo().redo());
    CHECK (e.getSound() == Sound::latest);

    // Version 2 was stored by v1.0.0.
    r.p.getLines().select (1);
    CHECK (e.getSound() == Sound::v1);
    r.p.getLines().select (0);
    CHECK (e.getSound() == Sound::latest);
}

TEST_CASE ("Presets and stacks saved by v1.0.0 keep their sound", "[rates][presets][stack]")
{
    constexpr auto id = EffectId::feisseri;
    Rig r (id);
    auto& e = effectOf (r.p, id);
    auto& presets = r.p.getPresets();
    const juce::String name = "Every rate test preset";
    const auto file = presets.getUserFolder (id).getChildFile (name + ".afaxpreset");
    auto loadIt = [&]
    {
        for (const auto& entry : presets.getEntries (id))
            if (entry.name == name)
                return presets.load (entry);
        return false;
    };
    for (auto sound : { Sound::v1, Sound::latest })
    {
        e.setSound (sound);
        REQUIRE (presets.saveUser (id, name, PresetPurpose::none, {}));
        e.setSound (sound == Sound::v1 ? Sound::latest : Sound::v1);
        REQUIRE (loadIt());
        CHECK (e.getSound() == sound);
    }
    auto xml = juce::XmlDocument::parse (file);
    REQUIRE (xml != nullptr);
    xml->setAttribute ("sound", 2); // what v1.0.0 wrote
    REQUIRE (xml->writeTo (file));
    REQUIRE (loadIt());
    CHECK (e.getSound() == Sound::v1);
    CHECK (file.deleteFile());

    // An added effect in a project, with its own place for this.
    e.setSound (Sound::latest);
    auto& stack = r.p.getStack();
    REQUIRE (stack.add (id));
    auto soundOfAdded = [] (Rig& rig) { return effectOf (*rig.p.getStack().getLayout().back(), EffectId::feisseri).getSound(); };
    CHECK (soundOfAdded (r) == Sound::latest);
    auto project = stateOf (r.p);
    Rig other (EffectId::iikuu);
    giveState (other.p, *project);
    REQUIRE (other.p.getStack().getLayout().size() == 2);
    CHECK (soundOfAdded (other) == Sound::latest);
    asFromV1 (*project);
    giveState (other.p, *project);
    REQUIRE (other.p.getStack().getLayout().size() == 2);
    CHECK (soundOfAdded (other) == Sound::v1);
    CHECK (effectOf (other.p, id).getSound() == Sound::v1);
}
