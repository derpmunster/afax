// From Takatalvi's plugins/EngineKeeper.h at 38f3e2b, changed for Poljin.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <mutex>
#include <thread>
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

    /** While one is there, the engine doesn't see how the parameters change: for a board that is loaded, whose many knobs are set one after the
        other. The engine then gets all of it at once, by Engine::load(), before the last Hold ends. Any thread but the audio thread. */
    class Hold
    {
    public:
        explicit Hold (EngineKeeper& k) : keeper_ (k)
        {
            ++keeper_.held_;
            while (keeper_.passing_) std::this_thread::yield(); // a few microseconds: until it has read those that it has begun to read
        }
        ~Hold() { --keeper_.held_; }
        Hold (const Hold&) = delete;
        Hold& operator= (const Hold&) = delete;
    private:
        EngineKeeper& keeper_;
    };
    /** Audio thread: `f` gives the parameters to the engine. It never waits. */
    template <typename Function>
    void pass (Function&& f) noexcept
    {
        passing_ = true;
        if (held_ == 0)
        {
            engine_.arrive(); // whatever was loaded came before the Hold ended
            f();
        }
        passing_ = false;
    }

private:
    /** The engine cannot free what it has replaced itself. Soon after a change it is done with it; if nothing
        plays, the next change takes care of it. */
    void timerCallback() override
    {
        const std::unique_lock l (lock_, std::try_to_lock);
        if (! l) return; // somebody builds something, and the window must not wait for it
        engine_.collect();
        if (++visits_ == 3) stopTimer();
    }

    poljin::Engine& engine_;
    std::mutex lock_;
    std::atomic<int> held_ { 0 };
    std::atomic<bool> passing_ { false };
    int visits_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EngineKeeper)
};

/** Something that no parameter holds has changed, so the project has to be saved again. */
inline void tellHost (juce::AudioProcessor& p)
{
    p.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

} // namespace poljin
