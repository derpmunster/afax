// v0.6.0: the Start Here presets and the controls that keep presets at one level.
#include "TestRig.h"
#include "PresetTags.h"
#include <catch2/catch_approx.hpp>

using namespace afax;
using namespace afax::test;
using Catch::Approx;

namespace
{
    constexpr double sr = 48000.0;

    std::vector<PresetManager::Entry> factoryEntries (AfaxProcessor& p, EffectId id)
    {
        std::vector<PresetManager::Entry> list;
        for (auto& e : p.getPresets().getEntries (id))
            if (e.kind == PresetManager::Entry::Kind::factory)
                list.push_back (e);
        return list;
    }
} // namespace

TEST_CASE ("Every sound effect opens with 9 to 12 Start Here presets for all three jobs", "[v060][presets]")
{
    AfaxProcessor p;
    for (int k = 0; k < numEffects; ++k)
    {
        const auto id = (EffectId) k;
        INFO (getEffectInfo (id).key);
        const auto list = factoryEntries (p, id);
        int start = 0, jobs[5] {};
        while (start < (int) list.size() && list[(size_t) start].source == "Start Here")
            ++jobs[(int) list[(size_t) start++].purpose];
        for (size_t i = (size_t) start; i < list.size(); ++i)
            CHECK (list[i].source != "Start Here");
        if (id == EffectId::masteri || id == EffectId::limitteri)
            continue; // loudness targets and genres instead
        if (id == EffectId::takakontti)
        {
            CHECK (start == 6); // Eetu wants 16 presets there at most
            CHECK (list.size() <= 16);
        }
        else
        {
            CHECK (start >= 9);
            CHECK (start <= 12);
        }
        CHECK (jobs[(int) PresetPurpose::transform] >= 2);
        CHECK (jobs[(int) PresetPurpose::character] >= 2);
        CHECK (jobs[(int) PresetPurpose::fit] >= 2);
    }
}

TEST_CASE ("Searching for ethereal finds a full set in Kaivo and Kaikuu", "[v060][presets]")
{
    AfaxProcessor p;
    PresetFilter f;
    f.search = "ethereal";
    for (auto id : { EffectId::riiverbi, EffectId::diilei })
        CHECK (f.apply (factoryEntries (p, id)).size() >= 12);
}

TEST_CASE ("Flanger and phaser Auto Gain keeps the level through a deep sweep", "[v060][presets]")
{
    const auto in = noise (sr, 10.0, 0.2f, 31);
    const int warm = 48000 * 4;
    for (auto [id, key] : { std::pair { EffectId::flainsari, juce::String ("flainsari") }, std::pair { EffectId::feisseri, juce::String ("feisseri") } })
    {
        INFO (key);
        Rig r (id);
        r.set (key + ".depth", 100.0f);
        r.set (key + ".feedback", 85.0f);
        CHECK (r.get (key + ".autogain") > 0.5f);
        CHECK (rmsDb (r.run (in), warm) - rmsDb (in, warm) == Approx (0.0).margin (1.0));
    }
}

TEST_CASE ("Flanger and phaser Auto Gain starts without a loud first moment", "[v060][presets]")
{
    const juce::ScopedJuceInitialiser_GUI init; // keeps JUCE up while the rigs come and go: lister's timer posts to its message queue
    AfaxProcessor lister;
    const auto in = noise (sr, 2.0, 0.5f, 33);
    for (auto id : { EffectId::flainsari, EffectId::feisseri })
        for (const auto& e : factoryEntries (lister, id))
        {
            INFO (e.name);
            Rig r (id);
            r.p.getPresets().load (e);
            r.p.serviceEffects();
            r.p.reset();
            const auto out = r.run (in);
            const float start = out.getMagnitude (0, 4800), later = out.getMagnitude (48000, 48000);
            CHECK (start < later * 1.8f);
        }
}

TEST_CASE ("Projects saved before v0.6.0 open with flanger and phaser Auto Gain off", "[v060][presets]")
{
    AfaxProcessor p;
    auto tree = p.getState().copyState();
    for (auto* id : { "flainsari.autogain", "feisseri.autogain" })
        tree.removeChild (tree.getChildWithProperty ("id", id), nullptr);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);

    AfaxProcessor q;
    q.setStateInformation (old.getData(), (int) old.getSize());
    for (auto* id : { "flainsari.autogain", "feisseri.autogain" })
        CHECK (q.getState().getRawParameterValue (id)->load() < 0.5f);
}

TEST_CASE ("Level on the fattener, distortion and bitcrusher moves only the level", "[v060][presets]")
{
    const auto in = noise (sr, 3.0, 0.1f, 32);
    for (auto [id, key] : { std::pair { EffectId::dissari, juce::String ("dissari") }, std::pair { EffectId::bittikrassari, juce::String ("bittikrassari") },
                            std::pair { EffectId::nakkimuki, juce::String ("nakkimuki") } })
    {
        INFO (key);
        Rig a (id), b (id);
        b.set (key + ".level", -9.0f);
        CHECK (rmsDb (b.run (in), 48000) - rmsDb (a.run (in), 48000) == Approx (-9.0).margin (0.3));
    }
}

TEST_CASE ("Set Level leaves room above the peaks of short, sharp sounds", "[v060][setlevel]")
{
    // A tick every quarter second: far below -18 dBFS RMS, with peaks at -12 dBFS.
    auto in = silence (48000 * 16);
    for (int i = 0; i < in.getNumSamples(); ++i)
    {
        const int t = i % 12000;
        for (int ch = 0; ch < 2; ++ch)
            in.setSample (ch, i, 0.2512f * std::exp (-(float) t / 200.0f) * ((t / 4) % 2 == 0 ? 1.0f : -1.0f));
    }
    Rig r (EffectId::bittikrassari);
    r.p.getSetLevel().start();
    r.run (in);
    r.p.serviceEffects();
    CHECK_FALSE (r.p.getSetLevel().isRunning());
    CHECK (r.get (ParamIDs::trim) == Approx (9.0).margin (0.3)); // up to -3 dBFS and no further
}
