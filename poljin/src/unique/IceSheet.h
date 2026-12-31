#pragma once
#include "tone/Filters.h"
#include <algorithm>
#include <array>

namespace poljin::ice {

/** How a crack sounds through a sheet of ice. The sheet bends, and the higher a bending wave is the faster it goes: its speed grows with the root of the frequency, so over a
    given way the delay falls like 1 / sqrt (f). One chain of first-order all-pass filters does that. A filter with its corner at p waits 2 p / (p² + w²),
    and corners that lie as dense as 1 / sqrt (p) add up to 1 / sqrt (w), exactly: that is, their roots stand at equal distances. So nothing is fitted and nothing ripples.
    The corners that would lie over the end of what is heard would only add the same few milliseconds to everything, and are left out.

    This is one path, one way, with one curve that comes from a formula for ice (see P23 in docs/DECISIONS.md). */
class Sheet
{
public:
    static constexpr int kSections = 768;
    static constexpr double kLowestHz = 3;

    void prepare (double rate) noexcept
    {
        rate_ = rate;
        const double most = std::sqrt (kEnd * 2 * rate);
        perRoot_ = (kTable - 1) / most;
        for (std::size_t i = 0; i < kTable; ++i)
        {
            const double root = most * static_cast<double> (i) / (kTable - 1), t = std::tan (root * root / (2 * rate));
            table_[i] = static_cast<float> ((t - 1) / (t + 1));
        }
        clear();
    }
    void clear() noexcept { for (auto& z : z_) z.fill (0); last_.fill (0); }

    /** `seconds` that 100 Hz takes, but for that constant. The rest follows: 400 Hz half of it, 10 kHz a tenth. Goes there in `samples`, or at once. */
    void set (double seconds, int samples) noexcept
    {
        const double dense = seconds * std::sqrt (2 * tkt::tone::kPi * 100) / (tkt::tone::kPi * std::numbers::sqrt2), first = std::sqrt (2 * tkt::tone::kPi * kLowestHz);
        moving_ = samples;
        const float per = samples > 0 ? 1.0f / static_cast<float> (samples) : 0;
        for (std::size_t i = 0; i < kSteps; ++i)
            for (std::size_t j = 0; j < kLanes; ++j)
            {
                const double at = std::min (static_cast<double> (kTable) - 1.001, perRoot_ * (first + (static_cast<double> (j * kSteps + i) + 0.5) / (2 * dense)));
                const auto whole = static_cast<std::size_t> (at);
                const float a = table_[whole] + static_cast<float> (at - static_cast<double> (whole)) * (table_[whole + 1] - table_[whole]);
                to_[i][j] = a;
                if (samples > 0) step_[i][j] = (a - a_[i][j]) * per; else a_[i][j] = a;
            }
    }

    /** Sixteen stretches of the chain work side by side, each on what the one before it gave a sample ago. */
    float operator() (float in) noexcept
    {
        alignas (16) Row x;
        x[0] = in;
        for (std::size_t j = 1; j < kLanes; ++j) x[j] = last_[j - 1];
        if (moving_ > 0)
        {
            for (std::size_t i = 0; i < kSteps; ++i) for (std::size_t j = 0; j < kLanes; ++j) a_[i][j] += step_[i][j];
            if (--moving_ == 0) a_ = to_;
        }
        for (std::size_t i = 0; i < kSteps; ++i)
        {
            const auto& a = a_[i];
            auto& z = z_[i];
            for (std::size_t j = 0; j < kLanes; ++j)
            {
                const float y = a[j] * x[j] + z[j];
                z[j] = x[j] - a[j] * y;
                x[j] = y;
            }
        }
        last_ = x;
        return x[kLanes - 1];
    }

private:
    static constexpr std::size_t kLanes = 16, kSteps = kSections / kLanes, kTable = 2048;
    static constexpr double kEnd = 1.5698; ///< under a quarter turn, where the corner would be at half the sample rate and the filter does nothing
    using Row = std::array<float, kLanes>;
    alignas (16) std::array<Row, kSteps> z_ {}, a_ {}, to_ {}, step_ {};
    alignas (16) Row last_ {};
    std::array<float, kTable> table_ {};
    double rate_ = 24000, perRoot_ = 1;
    int moving_ = 0;
};

} // namespace poljin::ice
