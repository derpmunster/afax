#pragma once
#include "tone/Filters.h"
#include <array>
#include <cmath>
#include <vector>

/** Work at a low sample rate that is about the same whatever the host's is, for what holds nothing high: there it costs a
    fraction, and the same at 192 kHz as at 44.1. */
namespace poljin::few {
using tkt::tone::D2;

/** How many of the host's samples make one of 11 to 12 kHz. */
inline int samplesEach (double rate) noexcept { return rate < 70000 ? 4 : rate < 140000 ? 8 : 16; }

/** Takes the highs away and keeps every so manieth sample. Sixth order Butterworth. */
class Down
{
public:
    void prepare (double rate, int every, double hz) noexcept
    {
        every_ = every;
        for (std::size_t k = 0; k < 3; ++k) f_[k].c = tkt::tone::lowPass (hz, 0.5 / std::cos (tkt::tone::kPi * (2.0 * static_cast<double> (k) + 1) / 12), rate);
        late_ = 3.8637 / (2 * std::tan (tkt::tone::kPi * hz / rate));
        clear();
    }
    void clear() noexcept { calm(); at_ = 0; }
    /** Forgets the sound but not where it is in the count. */
    void calm() noexcept { for (auto& f : f_) f.clear(); y_ = D2 (0.0); }
    /** True when there is a new one. */
    bool operator() (D2 x) noexcept { y_ = f_[2] (f_[1] (f_[0] (x))); return count(); }
    /** Without a sound, in time. */
    bool count() noexcept { if (++at_ < every_) return false; at_ = 0; return true; }
    D2 now() const noexcept { return y_; }
    /** How late the lows and the middle are, in the host's samples. */
    double late() const noexcept { return late_; }

private:
    std::array<tkt::tone::Biquad, 3> f_;
    D2 y_;
    double late_ = 0;
    int every_ = 4, at_ = 0;
};

/** Back to the host's rate, two sides. What it is given has to end under 0.41 of the low rate; the mirrors of that are 60 dB down. */
class Up
{
public:
    static constexpr int kTaps = 24;
    void prepare (int every)
    {
        every_ = every;
        h_.assign (static_cast<std::size_t> (every * kTaps), 0.0f);
        const auto bessel = [] (double x) { double sum = 1, term = 1; for (int k = 1; k < 30; ++k) { term *= x / (2 * k) * x / (2 * k); sum += term; } return sum; };
        const int n = every * kTaps;
        for (int phase = 0; phase < every; ++phase)
        {
            std::array<double, kTaps> w {};
            double sum = 0;
            for (int t = 0; t < kTaps; ++t)
            {
                const double at = t * every + phase - 0.5 * (n - 1), u = 2 * at / n, x = at / every;
                sum += w[static_cast<std::size_t> (t)] = (std::abs (x) < 1e-9 ? 1 : std::sin (tkt::tone::kPi * x) / (tkt::tone::kPi * x)) * bessel (6 * std::sqrt (std::max (0.0, 1 - u * u)));
            }
            // The newest stands last in the line
            for (int t = 0; t < kTaps; ++t) h_[static_cast<std::size_t> (phase * kTaps + kTaps - 1 - t)] = static_cast<float> (w[static_cast<std::size_t> (t)] / sum);
        }
        clear();
    }
    void clear() noexcept { l_.fill (0.0f); r_.fill (0.0f); at_ = 0; phase_ = 0; }
    void push (float l, float r) noexcept
    {
        l_[at_] = l_[at_ + kTaps] = l;
        r_[at_] = r_[at_ + kTaps] = r;
        at_ = (at_ + 1) % kTaps;
        phase_ = 0;
    }
    /** For each of the host's samples, the first right after push(). */
    D2 next() noexcept
    {
        const float *h = &h_[static_cast<std::size_t> (phase_ * kTaps)], *a = &l_[at_], *b = &r_[at_];
        if (++phase_ >= every_) phase_ = every_ - 1;
        std::array<float, 4> s {}, t {};
        for (std::size_t i = 0; i < kTaps; i += 4)
            for (std::size_t k = 0; k < 4; ++k) { s[k] += h[i + k] * a[i + k]; t[k] += h[i + k] * b[i + k]; }
        return D2 (static_cast<double> ((s[0] + s[2]) + (s[1] + s[3])), static_cast<double> ((t[0] + t[2]) + (t[1] + t[3])));
    }
    /** How late it is, in the host's samples. */
    double late() const noexcept { return 0.5 * (every_ * kTaps - 1); }

private:
    std::vector<float> h_;
    std::array<float, 2 * kTaps> l_ {}, r_ {};
    std::size_t at_ = 0;
    int phase_ = 0, every_ = 4;
};

} // namespace poljin::few
