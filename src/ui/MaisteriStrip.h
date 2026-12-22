#pragma once

#include "PluginProcessor.h"
#include "effects/Masteri.h"
#include "ui/Theme.h"

namespace afax
{

/** Maisteri's strip under the EQ curve: reference track loader, the Assistant's
    suggestions, and the full loudness meter with the playback note. */
class MaisteriStrip final : public juce::Component, private juce::Timer
{
public:
    MaisteriStrip (AfaxProcessor&, Masteri&);
    ~MaisteriStrip() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    /** One refresh now (tools and tests). */
    void pollNow() { timerCallback(); }

    /** Opens the Assistant's list (also used by the screenshot tool). */
    void showSuggestions();

private:
    void timerCallback() override;

    AfaxProcessor& processor;
    Masteri& maisteri;
    juce::TextButton loadButton { "Load reference" }, clearButton { "Clear" }, suggestButton { "Assistant" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> meterArea, refArea;
    juce::String refText, noteLine;
    juce::StringArray figures;
    bool warning = false;
    int shownRevision = -1;
};

} // namespace afax
