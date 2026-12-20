#pragma once

#include "effects/EffectRegistry.h"
#include <juce_gui_basics/juce_gui_basics.h>

/** Drawing for Löyly's look: the inside of a wooden Finnish smoke sauna. Wood grain
    is generated from a fixed seed, so it looks the same on every repaint. */
namespace afax::sauna
{

/** Smoke-darkened wall: vertical boards across the whole area. */
void drawWall (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Top bench (laude) under the controls: wide horizontal boards with gaps, dark enough
    that the controls stay easy to read. */
void drawBenchTop (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Front of the bench behind the global controls, with a light aspen edge on top. */
void drawBenchFront (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Ceiling beam behind the header, with an aspen trim along its lower edge. */
void drawBeam (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale);

/** Wooden thermometer plaque with an amber readout (Löyly's scoreboard). */
void drawThermometer (juce::Graphics&, juce::Rectangle<float> area, const Palette&, float scale,
                      const juce::String& bigText, const juce::String& smallText);

/** Stove stones: glowing with a little steam when the effect is on, cold when bypassed. */
void drawStones (juce::Graphics&, juce::Rectangle<float> area, bool hot, float scale);

/** A wooden sauna ladle with steam, used beside the ÄfÄX wordmark. */
void drawLadle (juce::Graphics&, juce::Rectangle<float> area, juce::Colour wood, juce::Colour metal);

} // namespace afax::sauna
