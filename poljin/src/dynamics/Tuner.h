#pragma once
#include "tone/Filters.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <vector>

namespace poljin {

/** Tells the pitch of a string, B0 to E6, about 20 times a second. The sound goes in on the audio thread, and any thread may read().

    First the time after which the sound repeats itself says about where the note is. Then the lowest strong partial is
    turned back to a standstill at that pitch, and how far it still turns between two moments is the exact answer. A stiff
    string's partials are a little too high, so the lowest one is the string's pitch, and what a hand tunes by.

    An answer takes half a million multiplications. It is worked out in small steps, one with each of the 300 samples after
    the moment it is about, so no block has to pay for all of it, and the size of the blocks changes nothing. */
class Tuner
{
public:
    struct Reading
    {
        int note = 0;          ///< MIDI, 69 is A4 at 440 Hz
        float cents = 0;       ///< -50 to 50
        float hz = 0;          ///< 0 as long as there is no note
        float confidence = 0;  ///< 0 to 1. Under 0.5 better show nothing
    };

    void prepare (double sampleRate);
    /** Forgets everything. Quick enough for the audio thread. */
    void reset() noexcept;
    void listen (const float* x, int n) noexcept;

    /** Any thread. */
    Reading read() const noexcept;

private:
    static constexpr int kSize = 8192, kWindow = 880, kLongest = 440, kShortest = 8; ///< at 11 to 12 kHz
    static constexpr double kLoud = 1.0e-7;                                          ///< -70 dBFS

    struct Pointer { double re = 0, im = 0; double size() const noexcept { return re * re + im * im; } };
    /** Turns the string back at `tone`, `behind` samples ago, with one clock for all moments. */
    struct Look { double tone = 0; int behind = 0, i = 0; double a = 1, b = 0, u = 1, v = 0; Pointer sum; };

    /** What has to be done next, or nothing. */
    enum class Step { Rest, Power, Copy, Alike, Period, Look };
    void step() noexcept;
    void power() noexcept;
    void copy() noexcept;
    void alike() noexcept;
    double period (float& sure) const noexcept;
    void look (double tone, int behind) noexcept;
    void turn() noexcept;
    void looked() noexcept;
    void tell (double hz) noexcept;
    void tellNothing() noexcept;
    /** The string is only as old as it was one answer before the moment that is worked on. */
    void young() noexcept { age_ = std::min (age_, each_); since_ = std::min (since_, each_ + hop_); }
    /** Before the moment that is worked on. */
    float at (int behind) const noexcept { return line_[static_cast<std::size_t> ((then_ - behind) & (kSize - 1))]; }

    std::vector<float> line_, flat_, like_;
    tkt::tone::Biquad cut_;
    std::array<tkt::tone::Biquad, 3> top_;
    double rate_ = 12000, last_ = 0, before_ = 0;
    int every_ = 4, skip_ = 0, at_ = 0, hop_ = 0, each_ = 600, since_ = 0, missed_ = 0;
    // The answer that is being worked out
    Step step_ = Step::Rest;
    int then_ = 0, age_ = 0, lag_ = 0;      ///< the moment, since_ at that moment, and how far alike() has come
    double own_ = 0, other_ = 0;
    int window_ = 0, far_ = 0, near_ = 0, looks_ = 0;
    float likely_ = 0;
    double hears_ = 0;                      ///< Hz, before it is exact
    std::size_t partial_ = 0;
    Look look_;
    std::array<Pointer, 3> newest_;
    double turnedNear_ = 0;
    std::atomic<float> hz_ { 0 }, sure_ { 0 };
};

} // namespace poljin
