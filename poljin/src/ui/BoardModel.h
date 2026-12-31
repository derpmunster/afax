// From Takatalvi's ui/BoardModel.h at 38f3e2b, changed for Poljin.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/Pedals.h"
#include "engine/Quick.h"

namespace poljin {

/** What the window knows of the pedalboards. PluginProcessor implements it; a sketch or a test may too.
    Window thread only. Sends a change message whenever an order changes, whoever changed it. */
class BoardModel : public juce::ChangeBroadcaster
{
public:
    ~BoardModel() override = default;

    virtual BoardOrder order() const = 0;

    /** What the five quick knobs move on this board. A change of it is told as a change of the order is. */
    virtual poljin::QuickMap quick() const { return {}; }

    /** One step of undo. Orders that break a rule (a pedal twice, more than 12) are refused with false. */
    virtual bool setOrder (const BoardOrder&) = 0;

    virtual bool canUndo() const = 0;
    virtual bool canRedo() const = 0;
    virtual void undo() = 0;
    virtual void redo() = 0;

    /** Knobs, switches and on/off: `ped_<type>_<copy>_<knob>`, `..._mode`, `..._on`. */
    virtual juce::AudioProcessorValueTreeState& parameters() = 0;

    /** What the quick knobs move on this board. */
    virtual poljin::QuickMap quick() const { return {}; }
};

} // namespace poljin
