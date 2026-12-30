#pragma once
#include "tone/Filters.h"
#include <atomic>
#include <vector>

namespace poljin {

/** Tells the pitch of a string, B0 to E6, about 20 times a second. The sound goes in on the audio thread, and any thread may read().

    First the time after which the sound repeats itself says about where the note is. Then the lowest strong partial is
    turned back to a standstill at that pitch, and how far it still turns between two moments is the exact answer. A stiff
    string's partials are a little too high, so the lowest one is the string's pitch, and what a hand tunes by. */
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

    void find() noexcept;
    double period (float& sure) noexcept;
    double exact (double hz) const noexcept;
    float at (int behind) const noexcept { return line_[static_cast<std::size_t> ((at_ - behind) & (kSize - 1))]; }

    std::vector<float> line_, flat_, like_;
    tkt::tone::Biquad cut_;
    std::array<tkt::tone::Biquad, 3> top_;
    double rate_ = 12000, last_ = 0, before_ = 0;
    int every_ = 4, skip_ = 0, at_ = 0, hop_ = 0, each_ = 600, since_ = 0, missed_ = 0;
    std::atomic<float> hz_ { 0 }, sure_ { 0 };
};

} // namespace poljin
