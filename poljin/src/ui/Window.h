#pragma once
#include "Parts.h"
#include "PedalsView.h"

namespace poljin::ui {

/** The plain window of phase 1: a bar with the amp, the cabinet and the two levels, and the board below it. It is laid
    out once, for its smallest shape, and everything grows with it. The look that Eetu picks comes later. */
class Window final : public juce::AudioProcessorEditor
{
public:
    Window (juce::AudioProcessor&, BoardModel&, CabinetModel&);
    ~Window() override;

    PedalsView& pedals() noexcept { return pedals_; }
    void paint (juce::Graphics& g) override { g.fillAll (colours::night); }
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override { return pedals_.keyPressed (key); }

    static constexpr int barHeight = 48, width = PedalsView::minWidth, height = PedalsView::minHeight + barHeight;

private:
    /** A menu of the places that are built. */
    class Picker;
    struct Bar final : juce::Component { void paint (juce::Graphics&) override; };

    LookAndFeel look_;
    juce::Component stage_; ///< holds everything, in the units it was drawn in
    Bar bar_;
    PedalsView pedals_;
    std::vector<std::unique_ptr<juce::Component>> controls_; ///< in the bar, left to right

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Window)
};

} // namespace poljin::ui
