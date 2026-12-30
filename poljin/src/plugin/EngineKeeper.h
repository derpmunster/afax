// From Takatalvi's plugins/EngineKeeper.h at 38f3e2b, changed for Poljin.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <mutex>
#include "engine/Engine.h"

namespace poljin {

/** The engine, for everyone but the audio thread. What allocates or frees may not run twice at a time, and hosts
    call from any thread they like. */
class EngineKeeper final : private juce::Timer
{
public:
    explicit EngineKeeper (poljin::Engine& e) : engine_ (e) {}
    ~EngineKeeper() override { stopTimer(); }

    /** For the engine's setters. */
    template <typename Function>
    void change (Function&& f)
    {
        const std::scoped_lock l (lock_);
        f (engine_);
        visits_ = 0;
        startTimer (500);
    }
    void prepare (double sampleRate, int maxBlock)
    {
        const std::scoped_lock l (lock_);
        engine_.prepare (sampleRate, maxBlock);
    }

private:
    /** The engine cannot free what it has replaced itself. Soon after a change it is done with it; if nothing
        plays, the next change takes care of it. */
    void timerCallback() override
    {
        const std::scoped_lock l (lock_);
        engine_.collect();
        if (++visits_ == 3) stopTimer();
    }

    poljin::Engine& engine_;
    std::mutex lock_;
    int visits_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EngineKeeper)
};

/** Something that no parameter holds has changed, so the project has to be saved again. */
inline void tellHost (juce::AudioProcessor& p)
{
    p.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

} // namespace poljin
