// v0.5.0 (pro audit fixes): honest levels, sidechain keys, Quality switches, clean tails.
#include "MaisteriSignal.h"
#include "PluginProcessor.h"
#include "Presets.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <map>
#include <set>

using namespace afax;

namespace
{
    constexpr int block = 256;

    juce::AudioBuffer<float> silence (int samples)
    {
        juce::AudioBuffer<float> b (2, samples);
        b.clear(); // juce::AudioBuffer does not zero new memory
        return b;
    }

    struct Rig
    {
        juce::ScopedJuceInitialiser_GUI init;
        AfaxProcessor p;
        juce::MidiBuffer midi;
        double sr;
        bool withKey;

        explicit Rig (EffectId id, double rate = 48000.0, bool key = false) : sr (rate), withKey (key)
        {
            if (withKey)
            {
                auto layout = p.getBusesLayout();
                layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
                REQUIRE (p.setBusesLayout (layout));
            }
            else
            {
                p.setPlayConfigDetails (2, 2, sr, block);
            }
            p.prepareToPlay (sr, block);
            set (ParamIDs::effect, (float) id);
            set (ParamIDs::gainMatch, 0.0f);
            run (silence ((int) (0.1 * sr)));
            REQUIRE (p.getActiveEffect() == id);
        }

        void set (const juce::String& id, float plain)
        {
            auto* prm = p.getState().getParameter (id);
            INFO ("parameter " << id);
            REQUIRE (prm != nullptr);
            prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
            p.serviceEffects();
        }

        float get (const juce::String& id)
        {
            auto* prm = p.getState().getParameter (id);
            return prm->convertFrom0to1 (prm->getValue());
        }

        /** Runs `in` (and `key` on the sidechain, when given) and returns the output. */
        juce::AudioBuffer<float> run (const juce::AudioBuffer<float>& in, const juce::AudioBuffer<float>* key = nullptr)
        {
            juce::AudioBuffer<float> out (2, in.getNumSamples());
            out.clear();
            juce::AudioBuffer<float> buf (withKey ? 4 : 2, block);
            for (int pos = 0; pos < in.getNumSamples(); pos += block)
            {
                const int len = std::min (block, in.getNumSamples() - pos);
                juce::AudioBuffer<float> chunk (buf.getArrayOfWritePointers(), buf.getNumChannels(), len);
                chunk.clear();
                for (int ch = 0; ch < 2; ++ch)
                    chunk.copyFrom (ch, 0, in, std::min (ch, in.getNumChannels() - 1), pos, len);
                if (withKey && key != nullptr)
                    for (int ch = 0; ch < 2; ++ch)
                        chunk.copyFrom (2 + ch, 0, *key, std::min (ch, key->getNumChannels() - 1), pos, len);
                p.processBlock (chunk, midi);
                for (int ch = 0; ch < 2; ++ch)
                    out.copyFrom (ch, pos, chunk, ch, 0, len);
                if ((pos / block) % 8 == 0)
                    p.serviceEffects();
            }
            return out;
        }
    };

    double rmsDb (const juce::AudioBuffer<float>& b, int start)
    {
        double s = 0.0;
        const int len = b.getNumSamples() - start;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = start; i < b.getNumSamples(); ++i)
                s += (double) b.getSample (ch, i) * b.getSample (ch, i);
        return 10.0 * std::log10 (s / (b.getNumChannels() * (double) len) + 1.0e-30);
    }

    juce::AudioBuffer<float> noise (double sr, double seconds, float amp, int seed)
    {
        juce::Random rng (seed);
        juce::AudioBuffer<float> b (2, (int) (sr * seconds));
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, amp * (rng.nextFloat() * 2.0f - 1.0f));
        return b;
    }

    /** Energy that is not a harmonic of `f`, relative to the harmonics (dB): aliasing. */
    double aliasDb (const juce::AudioBuffer<float>& out, double sr, double f)
    {
        constexpr int order = 14, size = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<float> d ((size_t) size * 2, 0.0f);
        const int start = out.getNumSamples() - size;
        for (int i = 0; i < size; ++i)
        {
            const double x = juce::MathConstants<double>::twoPi * i / (size - 1);
            const double w = 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2 * x) - 0.01168 * std::cos (3 * x);
            d[(size_t) i] = (float) (out.getSample (0, start + i) * w);
        }
        fft.performFrequencyOnlyForwardTransform (d.data());
        const double binHz = sr / size;
        double harm = 0.0, other = 0.0;
        for (int k = 4; k < size / 2; ++k)
        {
            const double hz = k * binHz, pw = (double) d[(size_t) k] * d[(size_t) k];
            bool isHarmonic = false;
            for (int h = 1; h * f < sr / 2; ++h)
                isHarmonic = isHarmonic || std::abs (hz - h * f) < 6 * binHz;
            (isHarmonic ? harm : other) += pw;
        }
        return 10.0 * std::log10 (other / (harm + 1.0e-30) + 1.0e-30);
    }

    juce::String key (EffectId id)
    {
        const auto k = getEffectInfo (id).key;
        return juce::String (k.data(), k.size());
    }
} // namespace

TEST_CASE ("Nakkimuki and MultiKompro keep the level with Auto Gain, on every preset", "[dsp][v050]")
{
    const auto sig = test::makeMasterTestSignal (48000.0, 5.0);
    const double inDb = rmsDb (sig, 48000 * 2);
    for (auto id : { EffectId::nakkimuki, EffectId::moltibandi })
    {
        Rig r (id);
        INFO (key (id) << " default");
        CHECK (rmsDb (r.run (sig), 48000 * 2) - inDb == Catch::Approx (0.0).margin (1.0));

        for (auto& e : r.p.getPresets().getEntries (id))
        {
            if (e.kind != PresetManager::Entry::Kind::factory)
                continue;
            r.p.getPresets().load (e);
            r.p.serviceEffects();
            r.p.reset();
            if (r.get (key (id) + ".autogain") < 0.5f)
                continue;
            // Heavy presets pump, and Auto Gain follows the song rather than each hit, so a
            // little level difference remains (before v0.5.0: up to 12 dB on MultiKompro).
            INFO (key (id) << " preset " << e.name);
            CHECK (rmsDb (r.run (sig), 48000 * 2) - inDb == Catch::Approx (0.0).margin (2.5));
        }
    }
}

TEST_CASE ("Projects from before v0.5.0 keep Auto Gain off on MultiKompro and Suodatin", "[processor][v050]")
{
    juce::ScopedJuceInitialiser_GUI init;
    for (const char* id : { "moltibandi.autogain", "suodatin.autogain" })
    {
        INFO (id);
        AfaxProcessor fresh;
        auto* prm = fresh.getState().getParameter (id);
        REQUIRE (prm != nullptr);
        CHECK (prm->getValue() > 0.5f); // new instances: on

        // A v0.4.0 project has no PARAM for it.
        juce::MemoryBlock saved;
        fresh.getStateInformation (saved);
        auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
        REQUIRE (xml != nullptr);
        auto tree = juce::ValueTree::fromXml (*xml);
        tree.removeChild (tree.getChildWithProperty ("id", id), nullptr);
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);

        AfaxProcessor loaded;
        loaded.setStateInformation (old.getData(), (int) old.getSize());
        CHECK (loaded.getState().getParameter (id)->getValue() < 0.5f);

        // A v0.5.0 project keeps whatever it saved.
        AfaxProcessor reloaded;
        reloaded.setStateInformation (saved.getData(), (int) saved.getSize());
        CHECK (reloaded.getState().getParameter (id)->getValue() > 0.5f);
    }
}

TEST_CASE ("Kaikuu, Kaivo, MultiKompro and Shhh! listen to the sidechain key when External", "[dsp][sidechain][v050]")
{
    struct Case { EffectId id; std::vector<std::pair<const char*, float>> settings; };
    const std::vector<Case> cases {
        { EffectId::diilei, { { "duck", 100.0f }, { "killdry", 1.0f } } },
        { EffectId::riiverbi, { { "duck", 100.0f }, { "killdry", 1.0f } } },
        { EffectId::moltibandi, { { "lowamount", 100.0f }, { "midamount", 100.0f }, { "highamount", 100.0f },
                                  { "lowthr", -40.0f }, { "midthr", -40.0f }, { "highthr", -40.0f }, { "autogain", 0.0f } } },
        { EffectId::diiassari, { { "mode", 1.0f }, { "detection", 1.0f }, { "threshold", -40.0f }, { "range", 24.0f }, { "tracking", 0.0f } } },
    };
    const auto music = noise (48000.0, 3.0, 0.05f, 3); // quiet: never triggers by itself
    const auto loudKey = noise (48000.0, 3.0, 0.7f, 9);
    juce::AudioBuffer<float> silentKey (2, music.getNumSamples());
    silentKey.clear(); // juce::AudioBuffer does not zero new memory

    for (const auto& c : cases)
    {
        INFO (key (c.id));
        auto level = [&] (float source, const juce::AudioBuffer<float>& keySig)
        {
            Rig r (c.id, 48000.0, true);
            for (auto [k, v] : c.settings)
                r.set (key (c.id) + "." + k, v);
            r.set (key (c.id) + ".scsource", source);
            return rmsDb (r.run (music, &keySig), 48000);
        };
        const double open = level (1.0f, silentKey);
        const double keyed = level (1.0f, loudKey);
        CHECK (keyed < open - 3.0); // the key pushes it down
        CHECK (level (0.0f, loudKey) == Catch::Approx (level (0.0f, silentKey)).margin (0.1)); // Internal ignores the key
    }
}

TEST_CASE ("Quality High cuts aliasing in Nakkimuki and Loyly, and reports its latency", "[dsp][v050]")
{
    constexpr double sr = 44100.0;
    auto tone = silence ((int) sr * 2);
    for (int i = 0; i < tone.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            tone.setSample (ch, i, 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 7000.0 * i / sr));

    for (auto id : { EffectId::nakkimuki, EffectId::loyly })
    {
        INFO (key (id));
        Rig eco (id, sr), high (id, sr);
        if (id == EffectId::loyly)
            for (auto* r : { &eco, &high })
                r->set ("loyly.grain", 0.0f); // the hiss is not aliasing
        high.set (key (id) + ".quality", 1.0f);
        const double ecoDb = aliasDb (eco.run (tone), sr, 7000.0);
        const double highDb = aliasDb (high.run (tone), sr, 7000.0);
        INFO ("Eco " << ecoDb << " dB, High " << highDb << " dB");
        CHECK (highDb < ecoDb - 10.0);
        CHECK (high.p.getLatencySamples() > eco.p.getLatencySamples());
    }
}

TEST_CASE ("Suodatin goes fully silent after the music stops", "[dsp][suodatin][v050]")
{
    Rig r (EffectId::suodatin);
    r.run (test::makeMasterTestSignal (48000.0, 2.0));
    const auto tail = r.run (silence (48000 * 3));
    float peak = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = (int) (48000 * 1.5); i < tail.getNumSamples(); ++i)
            peak = std::max (peak, std::abs (tail.getSample (ch, i)));
    CHECK (juce::Decibels::gainToDecibels (peak, -300.0f) < -120.0f);
}

TEST_CASE ("Every factory preset is named after a category from the frozen list", "[presets][v050]")
{
    std::map<std::string, std::set<std::string>> seen;
    for (const auto& fp : getFactoryPresets())
    {
        const auto name = juce::String::fromUTF8 (fp.name);
        INFO (key (fp.effect) << ": " << name);
        CHECK (name.contains (": "));
        CHECK (presetCategories().contains (name.upToFirstOccurrenceOf (": ", false, false)));
        CHECK (seen[key (fp.effect).toStdString()].insert (name.toStdString()).second); // no duplicate names
    }
}

TEST_CASE ("External sidechain with no key connected does not react to the input", "[dsp][sidechain][v050]")
{
    const auto music = noise (48000.0, 3.0, 0.3f, 5); // loud enough to trigger every detector
    for (const auto& [id, settings] : std::vector<std::pair<EffectId, std::vector<std::pair<const char*, float>>>> {
             { EffectId::diilei, { { "duck", 100.0f }, { "killdry", 1.0f } } },
             { EffectId::riiverbi, { { "duck", 100.0f }, { "killdry", 1.0f } } },
             { EffectId::moltibandi, { { "lowamount", 100.0f }, { "midamount", 100.0f }, { "highamount", 100.0f }, { "autogain", 0.0f } } },
             { EffectId::diiassari, { { "mode", 1.0f }, { "detection", 1.0f }, { "threshold", -40.0f }, { "range", 24.0f } } } })
    {
        INFO (key (id));
        auto level = [&] (float source, float amount)
        {
            Rig r (id); // no sidechain bus at all
            for (auto [k, v] : settings)
                r.set (key (id) + "." + k, v);
            if (amount < 0.5f) // the same effect with its detector's action turned off
                for (auto [k, v] : settings)
                    if (juce::String (k) == "duck" || juce::String (k).endsWith ("amount") || juce::String (k) == "range")
                        r.set (key (id) + "." + k, 0.0f);
            r.set (key (id) + ".scsource", source);
            return rmsDb (r.run (music), 48000);
        };
        CHECK (level (1.0f, 1.0f) == Catch::Approx (level (1.0f, 0.0f)).margin (0.3)); // External, no key: untouched
        CHECK (level (0.0f, 1.0f) < level (0.0f, 0.0f) - 1.0);                         // Internal still reacts
    }
}
