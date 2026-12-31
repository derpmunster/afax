// From Takatalvi's ui/PedalArt.h at 38f3e2b, changed for Poljin.
#pragma once
#include "Look.h"
#include "engine/Pedals.h"
#include <functional>

namespace poljin::ui {

/** The print on a pedal: what its Finnish name means, in one color. `ground` is what lies behind it, for pictures in which something
    stands in front of something else. Some follow a knob of the pedal; without `value` they show its default. */
void drawPrint (juce::Graphics&, poljin::PedalType, juce::Rectangle<float> area, juce::Colour ink, juce::Colour ground,
                const std::function<float (std::string_view knob)>& value);
/** The knobs that change the print, by their IDs in the table of pedals. */
std::vector<std::string_view> printKnobs (poljin::PedalType);

} // namespace poljin::ui
