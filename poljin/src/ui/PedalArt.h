// From Takatalvi's ui/PedalArt.h at 38f3e2b, changed for Poljin.
#pragma once
#include "Look.h"
#include "engine/Pedals.h"

namespace poljin::ui {

/** The picture on a pedal: what its Finnish name means, in lines of one colour. `ground` is what lies behind it, for
    pictures in which something stands in front of something else. */
void drawPedalArt (juce::Graphics&, poljin::PedalType, juce::Rectangle<float> area, juce::Colour ink, juce::Colour ground);

/** The paint of the case: one family of cold, dark colours, a little different for each type. */
juce::Colour caseColour (poljin::PedalType);

} // namespace poljin::ui
