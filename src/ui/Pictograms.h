#pragma once

#include "Theme.h"

namespace afax
{

/** The effect's sign: one flat shape in `ink` with one part in `accent`. All sixteen share a
    48-unit grid, a 3-unit line and the same amount of detail, and read at 32 pixels. */
void drawPictogram (juce::Graphics&, juce::Rectangle<float> area, EffectId, juce::Colour ink, juce::Colour accent, juce::Colour ground);

} // namespace afax
