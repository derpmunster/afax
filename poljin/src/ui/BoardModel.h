// From Takatalvi's ui/BoardModel.h at 38f3e2b, changed for Poljin.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/Pedals.h"
#include "engine/Quick.h"
#include <optional>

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
    /** Is that a map of the board's own, and not the usual one? */
    virtual bool hasOwnQuick() const { return false; }
    virtual bool setQuick (const std::optional<poljin::QuickMap>&) { return false; } ///< nothing: the usual one again

    /** Versions 1 to 4 of the whole board, from 0. Choosing an empty one makes a copy of the one that is heard. */
    virtual int version() const { return 0; }
    virtual bool hasVersion (int i) const { return i == 0; }
    virtual void chooseVersion (int) {}
    virtual void copyVersion (int /*from*/, int /*to*/) {}

    /** One step of undo. Orders that break a rule (a pedal twice, more than 12) are refused with false. */
    virtual bool setOrder (const BoardOrder&) = 0;

    /** Something that the user has to know, once: what is missing from a project or a board that was just opened. Empty if there is nothing.
        A change message comes with it. */
    struct News { juce::String title, words; };
    virtual News takeNews() { return {}; }

    virtual bool canUndo() const = 0;
    virtual bool canRedo() const = 0;
    virtual void undo() = 0;
    virtual void redo() = 0;

    /** Knobs, switches and on/off: `ped_<type>_<copy>_<knob>`, `..._mode`, `..._on`. */
    virtual juce::AudioProcessorValueTreeState& parameters() = 0;
};

} // namespace poljin
