#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Small per-effect logo icons drawn beside the ÄfÄX wordmark. */
namespace afax::icons
{

/** A classic Finnish nakkimuki: a paper cup full of little hot dogs with ketchup and mustard. */
void drawNakkimuki (juce::Graphics&, juce::Rectangle<float> area);

/** A spin-on car oil filter seen from the side: orange can, ridged grip band, white label,
    black rubber gasket and the steel base plate with its threaded hole. */
void drawOilFilter (juce::Graphics&, juce::Rectangle<float> area);

} // namespace afax::icons
