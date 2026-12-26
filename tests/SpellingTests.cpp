// US English in everything people read, and presets that were renamed for it.
#include "PresetTags.h"
#include "StackPresets.h"
#include "TestRig.h"
#include "effects/ControlHelp.h"
#include <catch2/catch_test_macros.hpp>

using namespace afax;

namespace
{
juce::String fromView (std::string_view v) { return juce::String::fromUTF8 (v.data(), (int) v.size()); }

/** The first British spelling in the text, or nothing. */
juce::String britishWordIn (const juce::String& text)
{
    for (auto* w : { "colour", "favour", "flavour", "centre", "centring", "metre", "fibre", "theatre", "grey", "tyre", "parlour", "neighbour", "behaviour",
                     "humour", "vapour", "harbour", "honour", "armour", "analogue", "catalogue", "licence", "defence", "aluminium", "levell", "modell",
                     "labell", "travell", "signall", "cancell", "channell", "analyse", "normalis", "optimis", "synthesise", "equalis", "maximis", "recognis",
                     "emphasise", "organis", "minimis", "quantis", "stabilis", "harmonis", "randomis", "customis", "mould", "smoulder", "plough" })
        if (text.containsIgnoreCase (w))
            return w;
    return {};
}
} // namespace

TEST_CASE ("Everything people read is in US English", "[spelling]")
{
    juce::ScopedJuceInitialiser_GUI init;
    AfaxProcessor p;
    auto check = [] (const juce::String& text)
    {
        INFO (text);
        CHECK (britishWordIn (text) == juce::String());
    };

    REQUIRE (britishWordIn ("Favourites") == "favour");
    for (const auto& e : getAllEffects())
    {
        check (fromView (e.category));
        check (fromView (e.theme));
        for (const auto& spec : p.getEffectHost().get ((int) e.id).getUiParams())
            check (spec.group);
    }
    for (auto* param : p.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            check (ranged->getName (100));
            check (controlHelp (ranged->getParameterID()));
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
                check (choice->choices.joinIntoString (", "));
        }
    for (const auto& preset : getFactoryPresets())
        check (juce::String::fromUTF8 (preset.name));
    for (const auto& stack : getStackPresets())
        check (juce::String::fromUTF8 (stack.name));
}

TEST_CASE ("A renamed preset is still found by its old name", "[spelling]")
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto dir = juce::File::createTempFile ("afaxspelling");

    for (const auto& r : renamedPresets)
    {
        const auto before = juce::String::fromUTF8 (r.before), now = juce::String::fromUTF8 (r.now);
        INFO (before);
        const auto key = fromView (getEffectInfo (r.effect).key);

        AfaxProcessor p;
        p.getPresets().setUserRoot (dir);
        REQUIRE (p.getPresets().loadFactory (r.effect, before));
        CHECK (p.getPresets().getCurrentName() == now);

        // A project from 1.1: the same, with the old name in it.
        p.getPresets().setCurrentName (before);
        juce::MemoryBlock project;
        p.getStateInformation (project);
        AfaxProcessor later;
        later.setStateInformation (project.getData(), (int) project.getSize());
        CHECK (later.getPresets().getCurrentName() == now);

        // An added effect, a saved stack and an undo step keep the sound in the other format.
        AfaxProcessor copy;
        REQUIRE (copy.fromSound (p.toSound(), false));
        CHECK (copy.getPresets().getCurrentName() == now);

        // A star from 1.1, and a search for the old word.
        const auto stars = dir.getChildFile ("Favourites.txt");
        REQUIRE (dir.createDirectory().wasOk());
        REQUIRE (stars.replaceWithText (key + "|factory|" + before + "\n"));
        auto starred = [&]
        {
            PresetFilter f;
            f.favouritesOnly = true;
            f.search = before;
            const auto entries = p.getPresets().getEntries (r.effect);
            const auto found = f.apply (entries);
            return found.size() == 1 ? entries[(size_t) found[0]] : PresetManager::Entry();
        };
        const auto entry = starred();
        CHECK (entry.name == now);
        REQUIRE (p.getPresets().toggleFavourite (r.effect, entry)); // takes the star off
        CHECK (starred().name != now);
        CHECK_FALSE (stars.loadFileAsString().contains (key));
    }
    dir.deleteRecursively();
}
