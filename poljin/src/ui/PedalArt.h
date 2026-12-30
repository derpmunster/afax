// From Takatalvi's ui/PedalArt.h at 38f3e2b, changed for Poljin.
#pragma once
#include "Look.h"
#include "engine/Pedals.h"

namespace poljin::ui {

/** The picture on a pedal: what its Finnish name means, in white lines. The same one on the board and on the shelf. */
void drawPedalArt (juce::Graphics&, poljin::PedalType, juce::Rectangle<float> area, float brightness = 1.0f);

/** The paint of the case: one family of cold, dark colours, a little different for each type. */
juce::Colour caseColour (poljin::PedalType);

/** The cloth in front of the speakers. */
void drawAmpArt (juce::Graphics&, juce::Rectangle<float> area, bool bass);

} // namespace poljin::ui
