#pragma once

#include "PluginProcessor.h"
#include "effects/Dissari.h"
#include "ui/Theme.h"

namespace afax
{

/** Räyhääjä's strip for the user's own cabinet recording: load, remove, and its name. */
class CabinetStrip final : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    CabinetStrip (AfaxProcessor&, Dissari&);
    ~CabinetStrip() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    static constexpr int height = 30;

private:
    void timerCallback() override;
    void use (const juce::File&);
    void setUsed (bool);

    AfaxProcessor& processor;
    Dissari& effect;
    juce::TextButton loadButton { "Load cabinet" }, clearButton { "Clear" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String shown;
    juce::Rectangle<int> textArea;
};

} // namespace afax
