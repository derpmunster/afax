#include "PresetTags.h"

namespace afax
{

namespace
{
    using E = EffectId;
    using P = PresetPurpose;

    bool hasAny (const juce::String& text, std::initializer_list<const char*> words)
    {
        for (auto* w : words)
            if (text.containsIgnoreCase (juce::String::fromUTF8 (w)))
                return true;
        return false;
    }

    /** What most presets of an effect are for when nothing in the name says otherwise. */
    P usualPurpose (E id)
    {
        switch (id)
        {
            case E::diiassari:
                return P::fix;
            case E::iikuu:
            case E::moltibandi:
            case E::masteri:
            case E::presoori:
            case E::limitteri:
            case E::diilei:
            case E::riiverbi:
                return P::fit;
            case E::bittikrassari:
                return P::transform;
            default:
                return P::character;
        }
    }

    juce::String searchable (const juce::String& t)
    {
        // "Räyhä" is found by typing "rayha" too.
        return t.toLowerCase()
            .replaceCharacters (juce::String::fromUTF8 ("\xc3\xa4\xc3\x84\xc3\xb6\xc3\x96\xc3\xa5\xc3\x85"), "aaooaa");
    }
} // namespace

PresetPurpose factoryPurpose (EffectId id, const juce::String& fullName)
{
    struct Override { E effect; const char* name; P purpose; };
    static const Override overrides[] {
        { E::riiverbi, "Space: Warm Chamber", P::fit },
        { E::diilei, "Vocal: Clear Between the Lines", P::fit },
        { E::iikuu, "Vocal: Nasal Fix", P::fix },
    };
    for (const auto& o : overrides)
        if (o.effect == id && fullName == juce::String::fromUTF8 (o.name))
            return o.purpose;

    // Loudness is Maisteri's and Kuri-Kalle's only job.
    if (id == E::masteri || id == E::limitteri)
        return P::fit;

    const auto category = fullName.upToFirstOccurrenceOf (": ", false, false);
    if (category == "Fix")
        return P::fix;
    const bool toneTool = id == E::iikuu || id == E::moltibandi || id == E::presoori;
    if (toneTool && hasAny (fullName, { "Tame", "De-Ess", "Remove", "Mud", "Harsh", "Sibilance", "De-Fizz", "Less Boxy", "Fix",
                                        "Catch the", "Even Out", "Palm Mute Control" }))
        return P::fix;
    if (category == "FX" || category == "Rhythmic" || category == "Space"
        || hasAny (fullName, { "Robot", "Endless", "Frozen", "Glitch", "Riser", "Underwater", "Telephone", "Phone", "Radio", "Runaway",
                               "Vowel", "Talk", "Wobble", "Explosion", "Megaphone", "Walkie", "Ghost", "Self-Osc", "Drift", "Whoosh",
                               "Swoosh", "Wash", "Blur", "Melt", "Swell", "Haze", "Smear", "Reverse", "Shimmer", "Bloom", "Cascade",
                               "Octave", "Wavefolder", "Fold", "Stutter", "Warped", "Broken", "Vast", "Cloud", "Acid", "Comb" }))
        return P::transform;
    if (toneTool && hasAny (fullName, { "Vintage", "Lo-Fi", "Dusty", "Crunch", "Smash", "Crush", "Squash", "Growl", "Bite", "Driven",
                                        "Attitude", "Vari-Mu", "Pump", "Over the Top", "Sizzle", "Lift", "Silky" }))
        return P::character;
    if ((id == E::diilei || id == E::riiverbi)
        && hasAny (fullName, { "Tape", "Lo-Fi", "Dub", "Dark", "Grit", "80s", "90s", "Spring", "Surf", "Slap", "Vintage", "Dusty",
                               "Garage", "Warm", "BBD", "Gated", "Velvet" }))
        return P::character;
    if (category == "Send" || category == "Sidechain" || category == "Mix Bus" || category == "Master"
        || hasAny (fullName, { "Subtle", "Gentle", "Glue", "Thickener", "Parallel", "Clean " }))
        return P::fit;
    return usualPurpose (id);
}

//==============================================================================
bool PresetFilter::matches (const PresetManager::Entry& e) const
{
    if (purpose != PresetPurpose::none && e.purpose != purpose)
        return false;
    if (source.isNotEmpty() && e.source != source)
        return false;
    if (favouritesOnly && ! e.favourite)
        return false;

    const auto text = searchable (e.name + " " + e.nameBefore + " " + e.source + " " + purposeName (e.purpose));
    for (const auto& word : juce::StringArray::fromTokens (searchable (search), " ,:", ""))
        if (word.isNotEmpty() && ! text.contains (word))
            return false;
    return true;
}

std::vector<int> PresetFilter::apply (const std::vector<PresetManager::Entry>& entries) const
{
    std::vector<int> found;
    for (int i = 0; i < (int) entries.size(); ++i)
        if (matches (entries[(size_t) i]))
            found.push_back (i);
    return found;
}

//==============================================================================
juce::String PresetFavourites::keyFor (EffectId id, const PresetManager::Entry& e)
{
    const auto effect = getEffectInfo (id).key;
    return juce::String (effect.data(), effect.size()) + (e.kind == PresetManager::Entry::Kind::user ? "|user|" : "|factory|") + e.name;
}

void PresetFavourites::reload()
{
    keys.clear();
    if (file.existsAsFile())
        keys.addLines (file.loadFileAsString());
    keys.removeEmptyStrings();

    // A star given under a preset's old name stays with the preset.
    for (const auto& r : renamedPresets)
    {
        PresetManager::Entry before, now;
        before.kind = now.kind = PresetManager::Entry::Kind::factory;
        before.name = juce::String::fromUTF8 (r.before);
        now.name = juce::String::fromUTF8 (r.now);
        if (const int i = keys.indexOf (keyFor (r.effect, before)); i >= 0)
            keys.set (i, keyFor (r.effect, now));
    }
    keys.removeDuplicates (false);
}

bool PresetFavourites::contains (EffectId id, const PresetManager::Entry& e) const
{
    return keys.contains (keyFor (id, e));
}

bool PresetFavourites::toggle (EffectId id, const PresetManager::Entry& e)
{
    reload(); // another instance may have changed it
    const auto key = keyFor (id, e);
    if (keys.contains (key))
        keys.removeString (key);
    else
        keys.add (key);
    return file.getParentDirectory().createDirectory().wasOk()
           && file.replaceWithText (keys.joinIntoString ("\n") + "\n", false, false, "\n");
}

} // namespace afax
