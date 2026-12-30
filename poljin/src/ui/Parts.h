#pragma once
#include <juce_events/juce_events.h>
#include <juce_core/juce_core.h>

namespace poljin::ui {

/** The user's own recording of a cabinet. Window thread. Sends a change message when there is another one. */
class CabinetModel : public juce::ChangeBroadcaster
{
public:
    ~CabinetModel() override = default;
    virtual juce::String load (const juce::File&) = 0; ///< what is wrong with it, or nothing
    virtual void clear() = 0;
    virtual bool exists() const = 0;
    virtual juce::String name() const = 0;
};

} // namespace poljin::ui
