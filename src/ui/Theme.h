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

private:
    Palette palette {};
};

} // namespace afax
