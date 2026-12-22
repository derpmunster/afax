#pragma once

#include "PluginProcessor.h"
#include "ui/KnobSlider.h"
#include "ui/ParamPanel.h"

namespace afax
{

/** The row of Motion controls above the effect's own: which knob moves, what moves it and how
    far. Shown while Motion is on. */
class MotionBar final : public juce::Component
{
public:
    MotionBar (AfaxProcessor&, EffectId);

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Follows changes made elsewhere: presets, undo, automation. */
    void refresh();

    static constexpr int height = 42;

private:
    using State = juce::AudioProcessorValueTreeState;
    struct Menu
    {
        juce::ComboBox box;
        std::unique_ptr<State::ComboBoxAttachment> attachment;
        juce::Rectangle<int> caption;
    };
    struct Knob
    {
        KnobSlider slider;
        std::unique_ptr<State::SliderAttachment> attachment;
        juce::Rectangle<int> caption;
    };

    AfaxProcessor& processor;
    const EffectId effect;
    juce::Rectangle<int> titleArea;
    juce::ComboBox target; // its item IDs are control numbers plus one
    juce::Rectangle<int> targetCaption;
    Menu source, note, shape;
    Knob depth, speed;
    int shownSource = -1;
};

} // namespace afax
