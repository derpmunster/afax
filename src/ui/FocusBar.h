#pragma once

#include "PluginProcessor.h"
#include "ui/KnobSlider.h"
#include "ui/ParamPanel.h"

namespace afax
{

/** The row of Focus controls above the effect's own: frequency range, channels, hits or
    sustain, and Listen. Shown while Focus is on. */
class FocusBar final : public juce::Component
{
public:
    explicit FocusBar (AfaxProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int height = 42;

private:
    using State = juce::AudioProcessorValueTreeState;
    struct Knob
    {
        KnobSlider slider;
        std::unique_ptr<State::SliderAttachment> attachment;
        juce::Rectangle<int> caption;
    };
    struct Menu
    {
        juce::ComboBox box;
        std::unique_ptr<State::ComboBoxAttachment> attachment;
        juce::Rectangle<int> caption;
    };

    juce::Rectangle<int> titleArea;
    Knob low, high;
    Menu part, when;
    ParamButton listen { "Listen" };
    std::unique_ptr<State::ButtonAttachment> listenAttachment;
};

} // namespace afax
