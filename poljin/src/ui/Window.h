#pragma once
#include "Guitar.h"
#include "Parts.h"
#include "PedalsView.h"

namespace poljin::ui {

/** The plain window: a bar with undo, the tuner and the two levels, and the board below it. It is laid out once, for its smallest shape,
    and everything grows with it. The look that Eetu picks comes later, as a Style. */
class Window final : public juce::AudioProcessorEditor
{
public:
    Window (juce::AudioProcessor&, BoardModel&, CabinetModel&, GuitarModel&);
    ~Window() override;

    PedalsView& pedals() noexcept { return pedals_; }
    void paint (juce::Graphics& g) override { g.fillAll (colours::night); }
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    SwitchButton& tunerButton() noexcept { return tunerButton_; }
    TextButton& setInputButton() noexcept { return setInput_; }
    TunerPanel& tuner() noexcept { return tuner_; }
    InputPanel& inputPanel() noexcept { return inputPanel_; }

    static constexpr int barHeight = 48, width = PedalsView::minWidth, height = PedalsView::minHeight + barHeight;

private:
    void showTuner (bool);
    struct Bar final : juce::Component { void paint (juce::Graphics& g) override { style().bar (g, getLocalBounds().toFloat()); } };

    LookAndFeel look_;
    juce::Component stage_; ///< holds everything, in the units it was drawn in
    Bar bar_;
    PedalsView pedals_;
    LevelBar input_, output_;
    SwitchButton tunerButton_;
    TextButton setInput_ { "Set input" };
    TunerPanel tuner_;
    InputPanel inputPanel_;
    juce::ParameterAttachment onTuner_, onBypass_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Window)
};

} // namespace poljin::ui
