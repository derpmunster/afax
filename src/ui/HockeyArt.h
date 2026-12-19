#pragma once

#include "effects/EffectRegistry.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace afax::hockey
{

/** Jersey number shown for an effect (#01 to #13). */
int jerseyNumber (EffectId id);
juce::String jerseyLabel (EffectId id);

/** Top-down rink: ice, boards, red/blue lines, faceoff circles, creases and nets. */
void drawRink (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Hanging arena scoreboard (jumbotron) with LED-style text. */
void drawJumbotron (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale,
                    const juce::String& bigText, const juce::String& smallText);

/** Two crossed sticks with a puck, used beside the ÄfÄX wordmark. */
void drawCrossedSticks (juce::Graphics&, juce::Rectangle<float> area, juce::Colour stick, juce::Colour tape);

/** Goal lamp: lit when the effect is active, dark when bypassed. */
void drawGoalLamp (juce::Graphics&, juce::Rectangle<float> area, bool lit, float scale);

/** Dasher boards strip with glass edge, team stripes and kick plate. */
void drawBoards (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Jersey-style shoulder stripes across a band. */
void drawJerseyStripes (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

} // namespace afax::hockey
