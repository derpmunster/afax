#pragma once

#include "PluginProcessor.h"
#include "PresetTags.h"
#include "ui/Theme.h"

namespace afax
{

/** The preset list that opens over the effect's controls: search, purpose, source and
    favourites. One click or the arrow keys load a preset, so you can browse while the track
    plays; Level Match runs meanwhile, so louder never sounds better. */
class PresetBrowser final : public juce::Component, private juce::ListBoxModel, private juce::KeyListener
{
public:
    /** Edits `filter` in place, so the editor's < and > follow what the list shows. */
    PresetBrowser (AfaxProcessor&, EffectId, PresetFilter& filter);
    ~PresetBrowser() override;

    std::function<void()> onClose;
    std::function<void()> onFavouritesChanged;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    /** Reads the presets again (after a save) and marks the loaded one. */
    void refresh();

    /** Highlights the loaded preset, without loading anything. */
    void showCurrent();

    int getNumShown() const { return (int) shown.size(); }

private:
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int lastRow) override;
    void returnKeyPressed (int) override { close(); }
    juce::String getNameForRow (int row) override;
    juce::String getTooltipForRow (int row) override;
    using juce::Component::keyPressed;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;

    void filterChanged();
    void close();

    static constexpr int starWidth = 30, purposeWidth = 90, sourceWidth = 120;

    AfaxProcessor& processor;
    EffectId effect;
    PresetFilter& filter;
    std::vector<PresetManager::Entry> entries;
    std::vector<int> shown;
    bool loadOnSelect = true;

    juce::TextEditor search;
    std::array<juce::TextButton, 5> purposes; // All, Transform, Character, Fit, Fix
    juce::ComboBox source;
    juce::StringArray sources;
    juce::TextButton favourites { "Favourites" }, done { "Done" };
    juce::ListBox list;
    juce::Rectangle<int> hintArea;
};

} // namespace afax
