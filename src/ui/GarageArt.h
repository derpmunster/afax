#pragma once

#include "effects/EffectRegistry.h"
#include <juce_gui_basics/juce_gui_basics.h>

/** Drawing for Suodatin's look: a car mechanic's garage. Steel, pegboard, hazard stripes
    and a dashboard. Everything is drawn in code from fixed seeds. */
namespace afax::garage
{

/** Painted pegboard wall with rows of holes. */
void drawWall (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Steel header with a yellow-and-black hazard stripe along its lower edge. */
void drawHeader (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Workbench top under the controls: dark brushed steel with rivets, plain enough to read on. */
void drawWorkbench (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Diamond-plate steel behind the global controls. */
void drawDiamondPlate (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Car dashboard display (Suodatin's scoreboard): a rev-counter dial whose needle follows
    the live cutoff (`needle` 0..1, or below 0 for none) and an amber readout. */
void drawDashboard (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale,
                    const juce::String& bigText, const juce::String& smallText, float needle);

/** Amber engine-shaped warning light: dark when bypassed, lit when on, glowing hard when
    the filter is pushed (high drive or resonance). */
void drawCheckEngine (juce::Graphics&, juce::Rectangle<float> area, bool on, bool warning, float scale);

} // namespace afax::garage
