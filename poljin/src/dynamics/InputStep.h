// The method is that of ÄfÄX's src/SetLevel.h: windows of 100 ms, and pauses don't count.
#pragma once
#include <array>
#include <atomic>

namespace poljin {

/** Sets the input. Somebody strums hard for about five seconds, and this finds the input_gain that brings the guitar to where the
    drives expect it: near -18 dBFS rms while it plays, peaks about -6.

    The window: start(), then state() and progress() as often as it likes, and at Done it sets the parameter to gainDb(). Nothing
    else may set that parameter, no preset either: it belongs to the guitar and not to the sound. */
class InputStep
{
public:
    enum class State { Idle, Listening, Done, Nothing }; ///< Nothing: twelve seconds and no guitar
    static constexpr double kLevelDb = -18, kPeakDb = -3, kMostDb = 24;

    /** Any thread but the audio thread. */
    void start() noexcept { order_.store (Start, std::memory_order_release); state_.store (State::Listening, std::memory_order_release); }
    void cancel() noexcept { order_.store (Stop, std::memory_order_release); state_.store (State::Idle, std::memory_order_release); }
    State state() const noexcept { return state_.load (std::memory_order_acquire); }
    float progress() const noexcept { return progress_.load (std::memory_order_relaxed); }
    /** Valid when state() is Done. */
    float gainDb() const noexcept { return gain_.load (std::memory_order_relaxed); }

    void prepare (double sampleRate) noexcept;
    /** The audio thread: what comes in, before the input gain. Costs next to nothing while nobody has asked. */
    void listen (const float* l, const float* r, int n) noexcept;

private:
    static constexpr int kWindows = 50, kEnough = 15; ///< 5 s, or 1.5 s if the hand has stopped since
    void finish() noexcept;

    enum Order { None, Start, Stop };
    std::atomic<int> order_ { None };
    std::atomic<State> state_ { State::Idle };
    std::atomic<float> progress_ { 0 }, gain_ { 0 };
    // The audio thread's own
    std::array<double, kWindows> power_ {}, peak_ {};
    double sumL_ = 0, sumR_ = 0, high_ = 0;
    int length_ = 4800, at_ = 0, filled_ = 0, quiet_ = 0;
    bool on_ = false;
};

} // namespace poljin
