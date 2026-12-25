#pragma once

#include "effects/Effect.h"
#include <atomic>

namespace afax
{

/** Owns every effect and makes sure only the selected one holds memory.

    Threads:
    - prepareToPlay()/releaseAll(): audio stopped. Usually the message thread, but an
      AU host may call them from any thread, so they take the same lock as service()
      and withPreparedActive().
    - service(): message thread timer, or the audio thread when rendering offline.
      Prepares the wanted effect and releases unused ones.
    - process(): audio thread. Switches (with a crossfade) only to an effect that
      service() has fully prepared.

    The audio thread "claims" an effect before using it and the service "unprepares"
    an effect before releasing it; both use sequentially consistent atomics, so at
    least one side always sees the other (Dekker-style handshake). */
class EffectHost
{
public:
    explicit EffectHost (std::vector<std::unique_ptr<Effect>> effectsIn);

    Effect& get (int index) noexcept { return *effects[(size_t) index]; }
    const Effect& get (int index) const noexcept { return *effects[(size_t) index]; }
    auto& all() noexcept { return effects; }

    void prepareToPlay (const juce::dsp::ProcessSpec& spec, int selected);
    void releaseAll();

    /** Audio thread: silence what the active effect still remembers (tails, filters). */
    void resetActive() noexcept;

    /** Prepare `target` if needed and release every effect that is not in use. */
    void service (int target);

    /** Run the active effect, starting a crossfade to `target` once it is ready.
        `scratch` must have at least as many channels/samples as `context.main`. */
    void process (const ProcessContext& context, int target, bool nonRealtime, juce::AudioBuffer<float>& scratch) noexcept;

    /** Audio thread: the active effect may rest, and what it does meanwhile (see Effect::canRest). */
    bool canRest (int target) const noexcept;
    void rest (const ProcessContext& context) noexcept { effects[(size_t) activeIndex.load()]->rest (context); }

    /** Message thread: run `fn (effect)` on the active effect if it is prepared, holding the
        lock that prepareToPlay()/releaseAll() take, so a host preparing or releasing on
        another thread can never free the effect's memory while `fn` uses it. */
    template <typename Fn>
    void withPreparedActive (Fn&& fn)
    {
        const juce::SpinLock::ScopedLockType lock (serviceLock);
        const int active = activeIndex.load();
        if (specValid && isPrepared (active))
            fn (*effects[(size_t) active]);
    }

    int getActiveIndex() const noexcept { return activeIndex.load(); }
    bool isPrepared (int index) const noexcept { return (prepared.load() & bit (index)) != 0; }
    int getNumPrepared() const noexcept;

    static constexpr double fadeSeconds = 0.03;

private:
    static std::uint32_t bit (int i) noexcept { return std::uint32_t (1) << (unsigned) i; }

    std::vector<std::unique_ptr<Effect>> effects;
    juce::dsp::ProcessSpec spec {};
    bool specValid = false;
    juce::SpinLock serviceLock;

    std::atomic<std::uint32_t> prepared { 0 }; // written by service, read by audio
    std::atomic<std::uint32_t> claimed { 0 };  // written by audio, read by service
    std::atomic<int> activeIndex { 0 };

    // Audio-thread state.
    int fadingFrom = -1;
    int fadeTotal = 1;
    int fadeDone = 0;
};

} // namespace afax
