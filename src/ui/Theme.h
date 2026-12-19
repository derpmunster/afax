#pragma once

#include "effects/EffectRegistry.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace afax
{

/** Look-and-feel that re-skins itself for the selected effect. */
class Theme final : public juce::LookAndFeel_V4
{
public:
    Theme();

    void setEffect (EffectId id);
    const Palette& getPalette() const noexcept { return palette; }

    static juce::Colour colour (std::uint32_t argb) { return juce::Colour (argb); }

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    // Combo boxes look like LED scoreboard panels.
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    // Buttons are pills; toggles carry a faceoff dot that lights red when on.
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isMouseOverButton, bool isButtonDown) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool isMouseOverButton, bool isButtonDown) override;

    static constexpr std::uint32_t ledAmber = 0xffffb020;
    static constexpr std::uint32_t faceoffRed = 0xffe0283a;

private:
    Palette palette {};
};

} // namespace afax
