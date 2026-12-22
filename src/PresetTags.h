#pragma once

#include "Presets.h"

namespace afax
{

/** Looks up what a factory preset is for. The tags sit beside the frozen names: most follow
    from the effect, the category and the wording, and the exceptions are listed by name. */
PresetPurpose factoryPurpose (EffectId, const juce::String& fullName);

/** What the preset browser shows: every condition must match, an empty filter shows all. */
struct PresetFilter
{
    juce::String search;                          // words in the name, category or purpose, in any order
    PresetPurpose purpose = PresetPurpose::none;  // none = any
    juce::String source;                          // a category, or empty for any
    bool favouritesOnly = false;

    bool isActive() const { return search.trim().isNotEmpty() || purpose != PresetPurpose::none || source.isNotEmpty() || favouritesOnly; }
    bool matches (const PresetManager::Entry&) const;

    /** Positions in `entries` that match, in the same order. */
    std::vector<int> apply (const std::vector<PresetManager::Entry>& entries) const;
};

/** Favourite presets, shared by every instance and project: a text file next to the user presets. */
class PresetFavourites
{
public:
    explicit PresetFavourites (juce::File fileToUse) : file (std::move (fileToUse)) { reload(); }

    void reload();
    bool contains (EffectId, const PresetManager::Entry&) const;

    /** Saves at once. False when the file could not be written. */
    bool toggle (EffectId, const PresetManager::Entry&);

private:
    static juce::String keyFor (EffectId, const PresetManager::Entry&);
    juce::File file;
    juce::StringArray keys;
};

} // namespace afax
