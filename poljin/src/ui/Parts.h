#pragma once
#include <juce_events/juce_events.h>
#include <juce_core/juce_core.h>
#include "dynamics/InputStep.h"
#include "dynamics/Tuner.h"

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

/** What the window hears of the guitar. Window thread; it only reads and writes atomics, so the sound never waits for it. Whoever
    implements it outlives the window, and what it answers from stays in its place when the host changes the sample rate. */
class GuitarModel
{
public:
    virtual ~GuitarModel() = default;
    virtual Tuner::Reading tuner() const noexcept = 0;
    virtual InputStep& inputStep() noexcept = 0;
    /** Another number whenever sound has come in. */
    virtual std::uint32_t blocks() const noexcept = 0;
    /** Poljin is an app of its own, with no host around it. */
    virtual bool isApp() const noexcept { return false; }
};

} // namespace poljin::ui
