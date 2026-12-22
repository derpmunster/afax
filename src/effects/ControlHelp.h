#pragma once

#include <juce_core/juce_core.h>

namespace afax
{

/** One plain-words sentence for every control, by parameter ID. The editor shows it as the
    tooltip and the manual prints it, so the two can never disagree. Empty when unknown
    (a test makes sure that no control is). */
juce::String controlHelp (const juce::String& paramId);

} // namespace afax
