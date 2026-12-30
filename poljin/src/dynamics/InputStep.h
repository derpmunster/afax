// The method is that of ÄfÄX's src/SetLevel.h: windows of 100 ms, and pauses don't count.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>

namespace poljin {

/** Sets the input. Somebody strums hard for about five seconds, and this finds the input_gain that brings the guitar to where the
    drives expect it: near -18 dBFS rms while it plays, peaks about -6.

    Only what a hand does counts as a guitar: strokes, or one stroke that dies away. Hum and hiss stand still, however loud they
    are, and once they are known they are taken for silence. A guitar over them is measured as usual.

    The window: start(), then state() and progress() as often as it likes, and at Done it sets the parameter to gainDb(). Nothing
    else may set that parameter, no preset either: it belongs to the guitar and not to the sound. */
class InputStep
{
public:
    enum class State { Idle, Listening, Done, Nothing }; ///< Nothing: twelve seconds and no guitar
    static constexpr double kLevelDb = -18, kPeakDb = -3, kMostDb = 24;

    /** Any thread but the audio thread. Every call begins a run of its own, and what an older one still finds out is not believed. */
    void start() noexcept { next (State::Listening); }
    void cancel() noexcept { next (State::Idle); }
    State state() const noexcept { return stateOf (now_.load (std::memory_order_acquire)); }
    /** 0 to 1. Stays 0 until something is struck. */
    float progress() const noexcept
    {
        const auto p = progress_.load (std::memory_order_relaxed);
        return p / kRun == now_.load (std::memory_order_relaxed) / kRun ? static_cast<float> (p % kRun) / kWindows : 0.0f;
    }
    /** Valid when state() is Done. */
    float gainDb() const noexcept { return gain_.load (std::memory_order_relaxed); }

    void prepare (double sampleRate) noexcept;
    /** The audio thread: what comes in, before the input gain. Costs next to nothing while nobody has asked. */
    void listen (const float* l, const float* r, int n) noexcept;

private:
    static constexpr int kWindows = 50, kEnough = 15; ///< 5 s, or 1.5 s if the hand has stopped since
    static constexpr int kParts = 4;                  ///< of a window. Each is longer than a wave of the mains, so hum has the same peak in all
    static constexpr std::uint32_t kRun = 256;        ///< the number of the run is over this, and what is told of it under it

    static State stateOf (std::uint32_t now) noexcept { return static_cast<State> (now % kRun); }
    void next (State s) noexcept
    {
        auto was = now_.load (std::memory_order_relaxed);
        while (! now_.compare_exchange_weak (was, (was / kRun + 1) * kRun + static_cast<std::uint32_t> (s), std::memory_order_acq_rel)) {}
    }
    void clear() noexcept;
    /** One window has gone by. */
    void take() noexcept;
    bool played() const noexcept;
    void finish() noexcept;
    /** Unless somebody has called it off, or started again. */
    void answer (State) noexcept;

    std::atomic<std::uint32_t> now_ { 0 }, progress_ { 0 };
    std::atomic<float> gain_ { 0 };
    // The audio thread's own
    std::array<double, kWindows> power_ {}, peak_ {};
    std::array<double, 2> before_ {};                 ///< the peaks of the last two parts
    double sumL_ = 0, sumR_ = 0, high_ = 0, part_ = 0, hum_ = 0;
    int length_ = 4800, at_ = 0, filled_ = 0, quiet_ = 0, strokes_ = 0, idle_ = 0;
    std::uint32_t seen_ = 0;                          ///< the run that is listened to
    bool on_ = false;
};

} // namespace poljin
