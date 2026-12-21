#pragma once

#include "effects/EffectRegistry.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace afax::hockey
{

/** Jersey number shown for an effect (#01 to #14). */
int jerseyNumber (EffectId id);
juce::String jerseyLabel (EffectId id);

/** Hanging arena scoreboard (jumbotron) with LED-style text. */
void drawJumbotron (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale,
                    const juce::String& bigText, const juce::String& smallText);

/** Two crossed sticks with a puck, used beside the ÄfÄX wordmark. */
void drawCrossedSticks (juce::Graphics&, juce::Rectangle<float> area, juce::Colour stick, juce::Colour tape);

/** Goal lamp: lit when the effect is active, dark when bypassed. */
void drawGoalLamp (juce::Graphics&, juce::Rectangle<float> area, bool lit, float scale);

/** Footer band behind the global controls, with team stripes along its top edge. */
void drawFooterBand (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Plain control surface in the effect's colours, so the controls stay the focus. */
void drawControlSurface (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Small LED scoreboard readout (label on top, digits below). */
void drawLedReadout (juce::Graphics&, juce::Rectangle<float> area, const juce::String& label,
                     const juce::String& value, float scale);

/** Jersey-style shoulder stripes across a band. */
void drawJerseyStripes (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

} // namespace afax::hockey
