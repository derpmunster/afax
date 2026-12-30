#include "InputStep.h"
#include <algorithm>
#include <cmath>

namespace poljin {

void InputStep::prepare (double rate) noexcept
{
    length_ = std::max (1, static_cast<int> (0.1 * rate));
    if (on_ && state() == State::Listening) start(); // from the beginning, at the new rate
    on_ = false;
}

void InputStep::listen (const float* l, const float* r, int n) noexcept
{
    if (order_.load (std::memory_order_relaxed) != None)
    {
        on_ = order_.exchange (None, std::memory_order_acquire) == Start;
        sumL_ = sumR_ = high_ = 0;
        at_ = filled_ = quiet_ = 0;
        progress_.store (0, std::memory_order_relaxed);
    }
    if (! on_) return;
    for (int i = 0; i < n; ++i)
    {
        const double a = std::isfinite (l[i]) ? std::clamp (static_cast<double> (l[i]), -16.0, 16.0) : 0.0, b = std::isfinite (r[i]) ? std::clamp (static_cast<double> (r[i]), -16.0, 16.0) : 0.0;
        sumL_ += a * a;
        sumR_ += b * b;
        high_ = std::max ({ high_, std::abs (a), std::abs (b) });
        if (++at_ < length_) continue;
        const double power = std::max (sumL_, sumR_) / length_; // a guitar on one side only is as loud as on both
        if (power > 1.0e-6) // over -60 dBFS
        {
            power_[static_cast<std::size_t> (filled_)] = power;
            peak_[static_cast<std::size_t> (filled_)] = high_;
            ++filled_;
            quiet_ = 0;
            progress_.store (static_cast<float> (filled_) / kWindows, std::memory_order_relaxed);
        }
        else ++quiet_;
        sumL_ = sumR_ = high_ = 0;
        at_ = 0;
        if (filled_ == kWindows || (filled_ >= kEnough && quiet_ >= 15)) { finish(); return; }
        if (quiet_ >= 120)
        {
            on_ = false;
            auto was = State::Listening;
            state_.compare_exchange_strong (was, State::Nothing, std::memory_order_release);
            return;
        }
    }
}

void InputStep::finish() noexcept
{
    on_ = false;
    const auto n = static_cast<std::size_t> (filled_);
    double mean = 0, loud = 0;
    for (std::size_t i = 0; i < n; ++i) mean += power_[i] / static_cast<double> (n);
    std::size_t strokes = 0;
    for (std::size_t i = 0; i < n; ++i) if (power_[i] > 0.1 * mean) { loud += power_[i]; ++strokes; } // within 10 dB of the mean
    // The one window in twenty with the highest peak may be a knock on the body.
    std::sort (peak_.begin(), peak_.begin() + static_cast<std::ptrdiff_t> (n));
    const double level = 10 * std::log10 (loud / static_cast<double> (std::max<std::size_t> (1, strokes))), peak = 20 * std::log10 (peak_[n * 19 / 20]);
    gain_.store (static_cast<float> (std::clamp (std::min (kLevelDb - level, kPeakDb - peak), -kMostDb, kMostDb)), std::memory_order_relaxed);
    progress_.store (1, std::memory_order_relaxed);
    auto was = State::Listening; // unless somebody has called it off, or started again
    if (order_.load (std::memory_order_acquire) == None) state_.compare_exchange_strong (was, State::Done, std::memory_order_release);
}

} // namespace poljin
