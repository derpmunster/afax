#pragma once
#include "Few.h"
#include <algorithm>

namespace poljin::kantele {

inline double hzOf (int midi) noexcept { return 440 * std::exp2 ((midi - 69) / 12.0); }

/** A harp of steel strings, one for every semitone from D2 to B6, that nobody touches. Each has eight partials, and a partial is a wave that turns by itself and
    gets a little of whatever comes in. So it takes up what is near its own pitch and nothing else, it is in tune at every sample rate by its making,
    and as it loses a part of itself at every turn there is no way for it to grow by itself. */
class Strings
{
public:
    static constexpr int kLowest = 38, kCount = 58;
    static constexpr std::size_t kPartials = 8;
    static constexpr std::array<int, kPartials> kTimes { 1, 2, 3, 4, 5, 6, 8, 9 }; ///< the seventh belongs to no key

    void prepare (double rate) noexcept
    {
        rate_ = rate;
        for (std::size_t n = 0; n < kCount; ++n)
            for (std::size_t k = 0; k < kPartials; ++k)
            {
                const double hz = hzOf (kLowest + static_cast<int> (n)) * kTimes[k], w = 2 * tkt::tone::kPi * hz / rate;
                fits_[n][k] = hz < 4300;
                turns_[n][k] = w;
                cos_[n][k] = std::cos (w);
                sin_[n][k] = std::sin (w);
                loud_[n][k] = fits_[n][k] ? static_cast<float> (1 / (1 + (hz / 3500) * (hz / 3500))) : 0;
            }
        clear();
    }
    void clear() noexcept
    {
        for (std::size_t n = 0; n < kCount; ++n) { c_[n].fill (0); s_[n].fill (0); wc_[n].fill (0); ws_[n].fill (0); }
        in_.fill (0);
        size_.fill (0);
        on_.fill (false);
    }

    /** All of them this much higher than at A = 440. Each goes there when it is set the next time: a wave that turns a little faster from now on has no step
        in it and is as large as before. */
    void tune (double cents) noexcept { higher_ = std::exp2 (cents / 1200) - 1; }
    /** How a string is now. `seconds` for 60 dB of the ground tone, `takes`: how much of what comes in, `partials`: one bit for each that may ring. */
    void set (std::size_t n, double seconds, double takes, unsigned partials) noexcept
    {
        for (std::size_t k = 0; k < kPartials; ++k)
        {
            const bool may = (partials >> k & 1u) != 0;
            const double lasts = may ? seconds / (1 + 0.28 * (kTimes[k] - 1)) : std::min (seconds, 0.12), r = fits_[n][k] ? std::exp (-6.9078 / (lasts * rate_)) : 0;
            // The turn at A = 440 and a very small one more, whose cosine and sine need two terms
            const double a = turns_[n][k] * higher_, c = 1 - 0.5 * a * a, s = a * (1 - a * a / 6);
            wc_[n][k] = static_cast<float> (r * (cos_[n][k] * c - sin_[n][k] * s));
            ws_[n][k] = static_cast<float> (r * (sin_[n][k] * c + cos_[n][k] * s));
            take_[n][k] = may && fits_[n][k] ? 1.0f : 0.0f;
        }
        in_[n] = static_cast<float> (takes);
        on_[n] = on_[n] || takes > 0;
    }
    /** The largest it swings, about. Once a tick for each. Sends it to sleep when nobody hears it. */
    double measure (std::size_t n) noexcept
    {
        double sum = 0;
        for (std::size_t k = 0; k < kPartials; ++k) sum += static_cast<double> (c_[n][k]) * static_cast<double> (c_[n][k]) + static_cast<double> (s_[n][k]) * static_cast<double> (s_[n][k]);
        if (sum < 1e-15) { c_[n].fill (0); s_[n].fill (0); sum = 0; }
        on_[n] = sum > 0 || in_[n] > 0;
        return size_[n] = std::sqrt (sum);
    }
    double size (std::size_t n) const noexcept { return size_[n]; }
    /** A soft finger on the string: every partial grows by so much, in the direction where it stands. A resting one starts at the zero of its wave. */
    void touch (std::size_t n, double by) noexcept
    {
        for (std::size_t k = 0; k < kPartials; ++k)
        {
            if (take_[n][k] <= 0) continue;
            const float more = static_cast<float> (by / std::pow (kTimes[k], 1.15)), size = std::sqrt (c_[n][k] * c_[n][k] + s_[n][k] * s_[n][k]);
            if (size < 1e-9f) { c_[n][k] = more; s_[n][k] = 0; continue; }
            const float grown = 1 + more / size;
            c_[n][k] *= grown;
            s_[n][k] *= grown;
        }
        on_[n] = true;
    }
    /** The other half of each wave than the one that comes in is heard, so that a string doesn't just make the played note louder. */
    void next (float x, float& l, float& r) noexcept
    {
        for (std::size_t n = 0; n < kCount; ++n)
        {
            if (! on_[n]) continue;
            const float in = x * in_[n];
            auto &c = c_[n], &s = s_[n];
            std::array<float, 4> sum {};
            for (std::size_t k = 0; k < kPartials; ++k)
            {
                const float a = c[k] * wc_[n][k] - s[k] * ws_[n][k] + in * take_[n][k];
                s[k] = s[k] * wc_[n][k] + c[k] * ws_[n][k];
                c[k] = a;
                sum[k % 4] += s[k] * loud_[n][k];
            }
            const float y = (sum[0] + sum[2]) + (sum[1] + sum[3]);
            // What goes to one side is missing on the other, so mono loses nothing.
            const float side = kSide * (n % 2 == 0 ? y : -y) * std::min (1.0f, static_cast<float> (n) / 14);
            l += y + side;
            r += y - side;
        }
    }

private:
    static constexpr float kSide = 0.38f;
    using Row = std::array<float, kPartials>;
    template <typename T> using All = std::array<std::array<T, kPartials>, kCount>;
    alignas (16) std::array<Row, kCount> c_ {}, s_ {}, wc_ {}, ws_ {}, take_ {}, loud_ {};
    All<double> cos_ {}, sin_ {}, turns_ {};
    All<bool> fits_ {};
    std::array<float, kCount> in_ {};
    std::array<double, kCount> size_ {};
    std::array<bool, kCount> on_ {};
    double rate_ = 12000, higher_ = 0;
};

} // namespace poljin::kantele
