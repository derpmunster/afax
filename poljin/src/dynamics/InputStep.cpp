#include "InputStep.h"
#include <algorithm>
#include <cmath>

namespace poljin {

void InputStep::prepare (double rate) noexcept
{
    length_ = kParts * std::max (1, static_cast<int> (0.1 / kParts * rate));
    clear(); // a run that is going on begins again, at the new rate
}

void InputStep::clear() noexcept
{
    before_.fill (99); // what is there from the first moment on is not a stroke
    progress_.store (seen_ * kRun, std::memory_order_relaxed);
    sumL_ = sumR_ = high_ = part_ = hum_ = 0;
    at_ = filled_ = quiet_ = strokes_ = idle_ = 0;
}

void InputStep::listen (const float* l, const float* r, int n) noexcept
{
    if (const auto now = now_.load (std::memory_order_acquire); now / kRun != seen_)
    {
        seen_ = now / kRun;
        on_ = stateOf (now) == State::Listening;
        clear();
    }
    if (! on_) return;
    for (int i = 0; i < n && on_; ++i)
    {
        const double a = std::isfinite (l[i]) ? std::clamp (static_cast<double> (l[i]), -16.0, 16.0) : 0.0, b = std::isfinite (r[i]) ? std::clamp (static_cast<double> (r[i]), -16.0, 16.0) : 0.0;
        sumL_ += a * a;
        sumR_ += b * b;
        part_ = std::max ({ part_, std::abs (a), std::abs (b) });
        if (++at_ % (length_ / kParts) != 0) continue;
        // A stroke makes the wave half as high again within two parts, and over -60 dBFS.
        if (part_ > 0.0014 && part_ > 1.41 * std::min (before_[0], before_[1]) && before_[0] <= before_[1] * 1.41) { ++strokes_; idle_ = 0; }
        before_ = { part_, before_[0] };
        high_ = std::max (high_, part_);
        part_ = 0;
        if (at_ == length_) take();
    }
}

void InputStep::take() noexcept
{
    const double power = std::max (sumL_, sumR_) / length_; // a guitar on one side only is as loud as on both
    if (power > std::max (1.0e-6, hum_)) // over -60 dBFS
    {
        power_[static_cast<std::size_t> (filled_)] = power;
        peak_[static_cast<std::size_t> (filled_)] = high_;
        ++filled_;
        quiet_ = 0;
        if (strokes_ > 0) progress_.store (seen_ * kRun + static_cast<std::uint32_t> (filled_), std::memory_order_relaxed);
    }
    else ++quiet_;
    ++idle_;
    sumL_ = sumR_ = high_ = 0;
    at_ = 0;
    if (filled_ == kWindows || (filled_ >= kEnough && quiet_ >= 15))
    {
        if (played()) { finish(); return; }
        // Something that stands still. From now on only what is 3 dB over it is a sound.
        const auto n = static_cast<std::size_t> (filled_);
        std::nth_element (power_.begin(), power_.begin() + static_cast<std::ptrdiff_t> (n / 2), power_.begin() + static_cast<std::ptrdiff_t> (n));
        hum_ = 2 * power_[n / 2];
        filled_ = strokes_ = 0;
        progress_.store (seen_ * kRun, std::memory_order_relaxed);
    }
    if (idle_ >= 120) answer (State::Nothing);
}

bool InputStep::played() const noexcept
{
    if (strokes_ >= 2) return true;
    if (strokes_ == 0) return false;
    auto sorted = power_;
    std::sort (sorted.begin(), sorted.begin() + filled_);
    return sorted[static_cast<std::size_t> (filled_ * 9 / 10)] > 4 * sorted[static_cast<std::size_t> (filled_ / 10)]; // one chord that dies away
}

void InputStep::answer (State s) noexcept
{
    on_ = false;
    auto was = seen_ * kRun + static_cast<std::uint32_t> (State::Listening);
    now_.compare_exchange_strong (was, seen_ * kRun + static_cast<std::uint32_t> (s), std::memory_order_acq_rel);
}

void InputStep::finish() noexcept
{
    const auto n = static_cast<std::size_t> (filled_);
    double mean = 0, loud = 0;
    for (std::size_t i = 0; i < n; ++i) mean += power_[i] / static_cast<double> (n);
    std::size_t strokes = 0;
    for (std::size_t i = 0; i < n; ++i) if (power_[i] > 0.1 * mean) { loud += power_[i]; ++strokes; } // within 10 dB of the mean
    // The one window in twenty with the highest peak may be a knock on the body.
    std::sort (peak_.begin(), peak_.begin() + static_cast<std::ptrdiff_t> (n));
    const double level = 10 * std::log10 (loud / static_cast<double> (std::max<std::size_t> (1, strokes))), peak = 20 * std::log10 (peak_[n * 19 / 20]);
    gain_.store (static_cast<float> (std::clamp (std::min (kLevelDb - level, kPeakDb - peak), -kMostDb, kMostDb)), std::memory_order_relaxed);
    progress_.store (seen_ * kRun + kWindows, std::memory_order_relaxed);
    answer (State::Done);
}

} // namespace poljin
