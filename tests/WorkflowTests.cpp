// Undo/redo, presets, line changes, Level Match and the EQ analyser feed.
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cmath>
#include <set>

using namespace afax;

namespace
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct JuceInit
    {
        juce::ScopedJuceInitialiser_GUI init;
    };

    juce::RangedAudioParameter& param (AfaxProcessor& p, const juce::String& id)
    {
        auto* prm = p.getState().getParameter (id);
        INFO ("parameter " << id);
        REQUIRE (prm != nullptr);
        return *prm;
    }

    float plain (AfaxProcessor& p, const juce::String& id)
    {
        auto& prm = param (p, id);
        return prm.convertFrom0to1 (prm.getValue());
    }

    // An edit as the editor makes it: one complete gesture.
    void edit (AfaxProcessor& p, const juce::String& id, float plainValue)
    {
        auto& prm = param (p, id);
        UndoHistory::setAsGesture (prm, prm.convertTo0to1 (plainValue));
        p.serviceEffects();
    }

    void configure (AfaxProcessor& p)
    {
        p.setPlayConfigDetails (2, 2, sr, block);
        p.prepareToPlay (sr, block);
    }

    juce::String keyOf (EffectId id)
    {
        const auto k = getEffectInfo (id).key;
        return juce::String (k.data(), k.size());
    }

    struct TempPresetFolder
    {
        juce::File dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getNonexistentChildFile ("afax-presets-test", "", false);
        ~TempPresetFolder() { dir.deleteRecursively(); }
    };
} // namespace

TEST_CASE ("Undo and redo step through edits made with gestures", "[workflow][undo]")
{
    JuceInit j;
    AfaxProcessor p;
    auto& undo = p.getUndo();
    CHECK_FALSE (undo.canUndo());

    edit (p, ParamIDs::mix, 40.0f);
    edit (p, ParamIDs::mix, 70.0f);
    CHECK (plain (p, ParamIDs::mix) == Catch::Approx (70.0f).margin (0.1));

    REQUIRE (undo.undo());
    CHECK (plain (p, ParamIDs::mix) == Catch::Approx (40.0f).margin (0.1));
    REQUIRE (undo.undo());
    CHECK (plain (p, ParamIDs::mix) == Catch::Approx (100.0f).margin (0.1));
    CHECK_FALSE (undo.canUndo());

    REQUIRE (undo.redo());
    CHECK (plain (p, ParamIDs::mix) == Catch::Approx (40.0f).margin (0.1));
}

TEST_CASE ("Host automation (no gesture) does not fill the undo history", "[workflow][undo]")
{
    JuceInit j;
    AfaxProcessor p;
    auto& prm = param (p, ParamIDs::mix);
    for (int i = 0; i < 20; ++i)
        prm.setValueNotifyingHost ((float) i / 20.0f);
    CHECK_FALSE (p.getUndo().canUndo());
}

TEST_CASE ("Every factory preset names real parameters with in-range values", "[workflow][presets]")
{
    JuceInit j;
    AfaxProcessor p;
    std::map<EffectId, int> perEffect;
    for (const auto& preset : getFactoryPresets())
    {
        INFO ("preset " << preset.name);
        ++perEffect[preset.effect];
        for (const auto& [name, value] : preset.values)
        {
            const juce::String n (name);
            const bool shared = n == ParamIDs::mix || n.startsWith ("motion"); // Motion is outside the effects
            const juce::String id = shared ? n : keyOf (preset.effect) + "." + n;
            INFO ("parameter " << id);
            auto* prm = p.getState().getParameter (id);
            REQUIRE (prm != nullptr);
            const auto& range = prm->getNormalisableRange();
            CHECK (value >= range.start);
            CHECK (value <= range.end);
        }
    }
    for (const auto& info : getAllEffects())
        CHECK (perEffect[info.id] >= 4);
}

TEST_CASE ("The big preset lists are distinct and change the sound safely", "[workflow][presets]")
{
    const auto [effect, expected] = GENERATE (std::pair { EffectId::iikuu, 71 }, std::pair { EffectId::moltibandi, 52 },
                                                std::pair { EffectId::masteri, 55 }, std::pair { EffectId::presoori, 81 },
                                                std::pair { EffectId::diilei, 75 }, std::pair { EffectId::riiverbi, 98 },
                                                std::pair { EffectId::flainsari, 83 }, std::pair { EffectId::chorus, 79 },
                                                std::pair { EffectId::feisseri, 61 }, std::pair { EffectId::dissari, 53 },
                                                std::pair { EffectId::bittikrassari, 44 }, std::pair { EffectId::nakkimuki, 35 },
                                                std::pair { EffectId::limitteri, 16 }, std::pair { EffectId::diiassari, 16 },
                                                std::pair { EffectId::loyly, 42 }, std::pair { EffectId::suodatin, 54 },
                                                std::pair { EffectId::peikko, 82 }, std::pair { EffectId::takakontti, 16 },
                                                std::pair { EffectId::viritys, 48 }, std::pair { EffectId::tuiske, 35 }, std::pair { EffectId::portsari, 44 }, std::pair { EffectId::hanuri, 47 }, std::pair { EffectId::majakka, 45 }, std::pair { EffectId::hella, 48 });
    JuceInit j;
    AfaxProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    juce::StringArray names;
    std::set<std::vector<float>> settings;
    for (const auto& entry : p.getPresets().getEntries (effect))
    {
        if (entry.kind != PresetManager::Entry::Kind::factory)
            continue;
        INFO ("preset " << entry.name);
        CHECK_FALSE (names.contains (entry.name));
        names.add (entry.name);
        REQUIRE (p.getPresets().load (entry));
        std::vector<float> values;
        for (auto* prm : p.getParameters())
            values.push_back (prm->getValue());
        CHECK (settings.insert (values).second); // no two presets are the same
        p.prepareToPlay (48000.0, 512);
        const bool oneShot = effect == EffectId::flainsari && plain (p, "flainsari.sweep") > 2.5f;

        // Wide noise at a typical mix level, so dynamic and mid/side bands work too.
        juce::Random rng (7);
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        double in = 0.0, out = 0.0, diff = 0.0;
        float peak = 0.0f;
        for (int b = 0; b < 100; ++b)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 512; ++i)
                    buf.setSample (ch, i, 0.5f * (rng.nextFloat() - 0.5f));
            const juce::AudioBuffer<float> dry (buf);
            if (oneShot && b == 1) // waits for its Start switch
                p.getState().getParameter ("flainsari.start")->setValueNotifyingHost (1.0f);
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 512; ++i)
                {
                    const double x = dry.getSample (ch, i), y = buf.getSample (ch, i);
                    in += x * x;
                    out += y * y;
                    peak = std::max (peak, (float) std::abs (y));
                    diff += (y - x) * (y - x);
                }
        }
        CHECK (std::isfinite (out));
        if (! entry.name.contains ("(needs key input)")) // those wait for a key on the sidechain input
            CHECK (diff > in * 1.0e-4);                                  // it does something
        if (effect == EffectId::masteri) // mastering is meant to be loud, but must stay under its ceiling
            CHECK (juce::Decibels::gainToDecibels (peak) <= plain (p, "masteri.ceiling") + 0.1f);
        else if (effect == EffectId::limitteri) // so is Kuri-Kalle, the mastering limiter
            CHECK (juce::Decibels::gainToDecibels (peak) <= plain (p, "limitteri.ceiling") + 0.1f);
        else
            CHECK (juce::Decibels::gainToDecibels (std::sqrt (out / in)) < 6.0); // and is never a volume jump
    }
    CHECK (names.size() >= expected);
}

TEST_CASE ("Loading a preset sets its values, resets the rest, and is one undo step", "[workflow][presets]")
{
    JuceInit j;
    AfaxProcessor p;
    auto& presets = p.getPresets();

    edit (p, "presoori.knee", 20.0f); // a leftover tweak the preset must reset
    const auto entries = presets.getEntries (EffectId::presoori);
    const auto it = std::find_if (entries.begin(), entries.end(), [] (const auto& e) { return e.name == "Drums: Parallel Smash"; });
    REQUIRE (it != entries.end());
    REQUIRE (presets.load (*it));
    p.serviceEffects();

    CHECK (p.getSelectedEffect() == EffectId::presoori);
    CHECK (plain (p, "presoori.ratio") == Catch::Approx (12.0f).margin (0.01));
    CHECK (plain (p, "presoori.character") == Catch::Approx (2.0f));
    CHECK (plain (p, "presoori.knee") == Catch::Approx (6.0f).margin (0.01)); // default again
    CHECK (plain (p, ParamIDs::mix) == Catch::Approx (35.0f).margin (0.1));
    CHECK (presets.getCurrentName() == "Drums: Parallel Smash");

    REQUIRE (p.getUndo().undo());
    CHECK (p.getSelectedEffect() == EffectId::iikuu);
    CHECK (plain (p, "presoori.knee") == Catch::Approx (20.0f).margin (0.01));
    CHECK (plain (p, ParamIDs::mix) == Catch::Approx (100.0f).margin (0.1));
}

TEST_CASE ("User presets save to disk and load back", "[workflow][presets]")
{
    JuceInit j;
    TempPresetFolder tmp;
    {
        AfaxProcessor p;
        p.getPresets().setUserRoot (tmp.dir);
        edit (p, ParamIDs::effect, (float) EffectId::diilei);
        edit (p, "diilei.feedback", 77.0f);
        edit (p, ParamIDs::mix, 55.0f);
        REQUIRE (p.getPresets().saveUser (EffectId::diilei, "My Echo"));
    }

    AfaxProcessor q;
    q.getPresets().setUserRoot (tmp.dir);
    const auto entries = q.getPresets().getEntries (EffectId::diilei);
    const auto it = std::find_if (entries.begin(), entries.end(), [] (const auto& e) { return e.name == "My Echo"; });
    REQUIRE (it != entries.end());
    CHECK (it->kind == PresetManager::Entry::Kind::user);
    REQUIRE (q.getPresets().load (*it));
    CHECK (q.getSelectedEffect() == EffectId::diilei);
    CHECK (plain (q, "diilei.feedback") == Catch::Approx (77.0f).margin (0.1));
    CHECK (plain (q, ParamIDs::mix) == Catch::Approx (55.0f).margin (0.1));
}

TEST_CASE ("The window opens at the size somebody gave it", "[workflow][window]")
{
    JuceInit j;
    TempPresetFolder tmp;
    const auto settings = tmp.dir.getChildFile ("AfAX.settings");
    struct Window // opened and closed as a host does it
    {
        explicit Window (AfaxProcessor& owner) : p (owner), editor (p.createEditorAndMakeActive()) {}
        ~Window() { p.editorBeingDeleted (editor.get()); }
        int width() const { return editor->getWidth(); }
        void dragTo (int newWidth) const { editor->setSize (newWidth, newWidth * AfaxEditor::baseHeight / AfaxEditor::baseWidth); }
        AfaxProcessor& p;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
    };
    juce::MemoryBlock untouched, small;
    int normal = AfaxEditor::baseWidth;
    {
        AfaxProcessor p;
        p.getLastWindowSize().setFile (settings);
        p.getStateInformation (untouched);
        if (const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) // a test machine's can be too small
            normal = juce::roundToInt (AfaxEditor::baseWidth * AfaxEditor::openingScale (p, screen->userBounds));
        CHECK (Window (p).width() == normal);
        CHECK_FALSE (settings.exists()); // opening one leaves nothing behind

        Window (p).dragTo (720);
        CHECK (Window (p).width() == 720);
        p.getStateInformation (small);
        Window (p).dragTo (810);
        CHECK (Window (p).width() == 810);
        CHECK (p.getLastWindowSize().get() == Catch::Approx (0.9).margin (0.001));

        {
            const Window shown (p);
            p.setStateInformation (small.getData(), (int) small.getSize()); // another project, or a host's preset
            CHECK (shown.width() == 810);
        }
        CHECK (Window (p).width() == 810);
        for (int i = 0; i < 20; ++i)
        {
            const Window rounded (p); // by a host, on a screen at 125 %
            rounded.dragTo (rounded.width() + 1);
        }
        CHECK (Window (p).width() == 810);
    }

    AfaxProcessor q;
    q.getLastWindowSize().setFile (settings);
    CHECK (Window (q).width() == 810); // a new one is as large as the last one
    q.setStateInformation (small.getData(), (int) small.getSize());
    CHECK (Window (q).width() == 720); // a project as it was
    q.setStateInformation (untouched.getData(), (int) untouched.getSize());
    CHECK (Window (q).width() == 810);

    // It has to fit on the screen, and nonsense in the file does no harm.
    CHECK (AfaxEditor::openingScale (q, { 0, 0, 1280, 1024 }) == Catch::Approx (0.9).margin (0.001));
    q.getLastWindowSize().set (1.5);
    CHECK (AfaxEditor::openingScale (q, { 0, 0, 1920, 1200 }) == Catch::Approx (1.5));
    CHECK (AfaxEditor::openingScale (q, { 0, 0, 1280, 720 }) == Catch::Approx ((720.0 - 32.0) / AfaxEditor::baseHeight).margin (0.001));
    CHECK (AfaxEditor::openingScale (q, { 0, 0, 640, 480 }) == Catch::Approx (0.75));
    for (const char* nonsense : { "", "windowScale=9", "<?xml version=\"1.0\"?><PROPERTIES><VALUE name=\"windowScale\" val=\"nan\"/></PROPERTIES>" })
    {
        settings.replaceWithText (nonsense);
        CHECK (Window (q).width() == normal);
    }
}

TEST_CASE ("Line changes store and recall settings, and survive a save/load", "[workflow][lines]")
{
    JuceInit j;
    juce::MemoryBlock saved;
    {
        AfaxProcessor p;
        auto& lines = p.getLines();
        edit (p, ParamIDs::effect, (float) EffectId::presoori);
        edit (p, "presoori.threshold", -30.0f);

        lines.select (1); // starts as a copy of line 1
        CHECK (lines.getActive() == 1);
        CHECK (plain (p, "presoori.threshold") == Catch::Approx (-30.0f).margin (0.01));
        edit (p, "presoori.threshold", -10.0f);

        lines.select (0);
        CHECK (plain (p, "presoori.threshold") == Catch::Approx (-30.0f).margin (0.01));
        lines.select (1);
        CHECK (plain (p, "presoori.threshold") == Catch::Approx (-10.0f).margin (0.01));

        // Recalling a line is one undo step.
        REQUIRE (p.getUndo().undo());
        CHECK (plain (p, "presoori.threshold") == Catch::Approx (-30.0f).margin (0.01));
        REQUIRE (p.getUndo().redo());

        p.setUiAdvanced (true);
        p.getStateInformation (saved);
    }

    AfaxProcessor q;
    q.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (q.getUiAdvanced());
    CHECK (q.getLines().getActive() == 1);
    CHECK (q.getLines().isStored (0));
    q.getLines().select (0);
    CHECK (plain (q, "presoori.threshold") == Catch::Approx (-30.0f).margin (0.01));
}

TEST_CASE ("Level Match brings a louder effect back to the input level", "[workflow][levelmatch]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    edit (p, ParamIDs::effect, (float) EffectId::presoori);
    edit (p, "presoori.threshold", 0.0f);
    edit (p, "presoori.automakeup", 0.0f);
    edit (p, "presoori.makeup", 12.0f);

    auto run = [&p] (int blocks)
    {
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        double inSum = 0.0, outSum = 0.0;
        for (int k = 0; k < blocks; ++k)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    buf.setSample (ch, i, 0.1f * std::sin (2.0f * juce::MathConstants<float>::pi * 300.0f * (float) (k * block + i) / (float) sr));
            const double in = buf.getRMSLevel (0, 0, block);
            p.processBlock (buf, midi);
            if (k >= blocks / 2)
            {
                inSum += in;
                outSum += buf.getRMSLevel (0, 0, block);
            }
        }
        return juce::Decibels::gainToDecibels (outSum / inSum);
    };

    CHECK (run (400) == Catch::Approx (12.0).margin (1.0)); // louder without matching
    edit (p, ParamIDs::gainMatch, 1.0f);
    CHECK (run (2000) == Catch::Approx (0.0).margin (0.5));
    CHECK (p.getLevelMatchDb() == Catch::Approx (-12.0f).margin (1.0));
}

TEST_CASE ("Iikuu feeds the analyser only while asked, with its output", "[workflow][analyser]")
{
    JuceInit j;
    AfaxProcessor p;
    configure (p);
    auto& eq = p.getEffectHost().get ((int) EffectId::iikuu);
    REQUIRE (eq.hasAnalyser());

    std::vector<float> got (2048);
    double rate = 0.0;
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;

    for (int k = 0; k < 10; ++k)
    {
        buf.clear();
        buf.setSample (0, 5, 0.5f);
        p.processBlock (buf, midi);
    }
    REQUIRE (eq.readAnalyser (got.data(), (int) got.size(), rate) == 2048);
    CHECK (std::all_of (got.begin(), got.end(), [] (float v) { return std::abs (v) < 1.0e-12f; })); // not asked yet

    eq.setAnalyserActive (true);
    for (int k = 0; k < 10; ++k)
    {
        buf.clear();
        buf.setSample (0, 5, 0.5f);
        buf.setSample (1, 5, 0.5f);
        p.processBlock (buf, midi);
    }
    REQUIRE (eq.readAnalyser (got.data(), (int) got.size(), rate) == 2048);
    CHECK (rate == Catch::Approx (sr));
    CHECK (*std::max_element (got.begin(), got.end()) == Catch::Approx (0.5f));
    eq.setAnalyserActive (false);
}
