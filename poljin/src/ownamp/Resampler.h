#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

namespace poljin::own {

/** A low-pass that waits as little as one can: minimum phase, for going from one sample rate to another. It lets through what is under 0.41 of
    the lower rate and takes 75 dB off all that could fold back below that. */
class ShortestFilter
{
public:
    explicit ShortestFilter (double lowerRate) : fine_ (kFine * lowerRate)
    {
        // A Kaiser window over a sinc is linear phase. Its cepstrum, folded over to one side, gives the filter of the same shape that is early.
        constexpr double pass = 0.41, stop = 1 - pass, centre = 0.5 * (pass + stop), beta = 7.0;
        const int length = static_cast<int> (std::ceil (72 / (2.285 * 2 * std::numbers::pi * (stop - pass)) * kFine)) | 1;
        std::vector<std::complex<double>> x (kSize);
        for (int i = 0; i < length; ++i)
        {
            const double t = i - (length - 1) / 2.0, u = 2.0 * i / (length - 1) - 1, w = 2 * std::numbers::pi * centre / kFine;
            x[static_cast<std::size_t> (i)] = (std::abs (t) < 1e-9 ? w : std::sin (w * t) / t) / std::numbers::pi * bessel (beta * std::sqrt (std::max (0.0, 1 - u * u))) / bessel (beta);
        }
        transform (x, false);
        for (auto& v : x) v = std::log (std::max (std::abs (v), 1.0e-5));
        transform (x, true);
        for (std::size_t i = 1; i < kSize / 2; ++i) { x[i] *= 2; x[kSize - i] = 0; }
        transform (x, false);
        for (auto& v : x) v = std::exp (v);
        transform (x, true);
        double sum = 0, first = 0;
        for (int i = 0; i < length; ++i) { h_.push_back (x[static_cast<std::size_t> (i)].real()); sum += h_.back(); first += i * h_.back(); }
        for (auto& v : h_) v *= fine_ / sum;
        seconds_ = first / sum / fine_;
    }
    double delay() const noexcept { return seconds_; }        ///< in seconds, for low notes
    double length() const noexcept { return static_cast<double> (h_.size()) / fine_; }
    /** The impulse response as a function of time, whose area is 1. */
    double operator() (double t) const noexcept
    {
        const double at = t * fine_, whole = std::floor (at), x = at - whole;
        const auto y = [this, whole] (int by) { const double i = whole + by; return i >= 0 && i < static_cast<double> (h_.size()) ? h_[static_cast<std::size_t> (i)] : 0.0; };
        const double a = y (-1), b = y (0), c = y (1), d = y (2);
        return b + 0.5 * x * (c - a + x * (2 * a - 5 * b + 4 * c - d + x * (3 * (b - c) + d - a)));
    }

private:
    static constexpr int kFine = 32;
    static constexpr std::size_t kSize = 1 << 14;
    static double bessel (double x) noexcept
    {
        double sum = 1, term = 1;
        for (int k = 1; k < 40; ++k) { term *= x * x / (4.0 * k * k); sum += term; }
        return sum;
    }
    static void transform (std::vector<std::complex<double>>& x, bool back)
    {
        const std::size_t n = x.size();
        for (std::size_t i = 1, j = 0; i < n; ++i)
        {
            std::size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (x[i], x[j]);
        }
        for (std::size_t length = 2; length <= n; length *= 2)
        {
            const double angle = (back ? 2 : -2) * std::numbers::pi / static_cast<double> (length);
            for (std::size_t k = 0; k < length / 2; ++k)
            {
                const auto w = std::polar (1.0, angle * static_cast<double> (k));
                for (std::size_t i = k; i < n; i += length)
                {
                    const auto a = x[i], b = x[i + length / 2] * w;
                    x[i] = a + b;
                    x[i + length / 2] = a - b;
                }
            }
        }
        if (back) for (auto& v : x) v /= static_cast<double> (n);
    }

    double fine_, seconds_ = 0;
    std::vector<double> h_;
};

/** The filter, ready for samples that come at `rate`. */
class Steps
{
public:
    void prepare (const ShortestFilter& f, double rate)
    {
        taps_ = static_cast<int> (std::ceil (f.length() * rate)) + 1;
        table_.assign (static_cast<std::size_t> ((kPhases + 1) * taps_), 0.0f);
        for (int p = 0; p <= kPhases; ++p)
            for (int j = 0; j < taps_; ++j) // backwards, so that it runs along the samples
                table_[static_cast<std::size_t> (p * taps_ + taps_ - 1 - j)] = static_cast<float> (f ((static_cast<double> (p) / kPhases + j) / rate) / rate);
    }
    int taps() const noexcept { return taps_; }
    /** At a time that is `after` samples after `*last`, 0 to 1. Looks at taps() samples, of which `*last` is the last. */
    float at (const float* last, double after) const noexcept
    {
        const double place = std::clamp (after, 0.0, 1.0) * kPhases;
        const int row = std::min (static_cast<int> (place), kPhases - 1);
        const float x = static_cast<float> (place - row);
        const float *a = table_.data() + row * taps_, *b = a + taps_, *in = last - (taps_ - 1);
        float sums[4] {};
        int j = 0;
        for (; j + 4 <= taps_; j += 4) for (int k = 0; k < 4; ++k) sums[k] += in[j + k] * (a[j + k] + x * (b[j + k] - a[j + k]));
        for (; j < taps_; ++j) sums[0] += in[j] * (a[j] + x * (b[j] - a[j]));
        return (sums[0] + sums[1]) + (sums[2] + sums[3]);
    }

private:
    static constexpr int kPhases = 256;
    int taps_ = 0;
    std::vector<float> table_;
};

/** Runs something that works at a rate of its own, `late` samples late in all, or as little more as the filters need. */
class OtherRate
{
public:
    /** `most`: samples to process() at a time. Gives back how many that are at the other rate at most. */
    int prepare (double hostRate, double rate, int late, int most)
    {
        host_ = static_cast<std::int64_t> (std::llround (hostRate));
        other_ = static_cast<std::int64_t> (std::llround (rate));
        same_ = host_ == other_;
        const auto there = static_cast<std::size_t> ((most * other_ + host_ - 1) / host_ + 1);
        if (same_)
        {
            extra_ = 0;
            keepOut_ = static_cast<std::size_t> (late);
        }
        else
        {
            const ShortestFilter f (std::min (hostRate, rate));
            in_.prepare (f, hostRate);
            out_.prepare (f, rate);
            wait_ = std::max (0.0, late / hostRate - 2 * f.delay()) * rate;
            extra_ = std::max (0.0, 2 * f.delay() * hostRate - late);
            keepIn_ = static_cast<std::size_t> (in_.taps());
            keepOut_ = static_cast<std::size_t> (out_.taps() + static_cast<int> (std::ceil (wait_)) + 2);
        }
        x_.assign (keepIn_ + static_cast<std::size_t> (most), 0.0f);
        y_.assign (keepOut_ + there, 0.0f);
        made_.assign (static_cast<std::size_t> (most), {});
        clear();
        return static_cast<int> (there);
    }
    void clear() noexcept
    {
        std::fill (x_.begin(), x_.end(), 0.0f);
        std::fill (y_.begin(), y_.end(), 0.0f);
        next_ = 0;
    }
    double extra() const noexcept { return extra_; } ///< host samples that it is later than it should be
    double ratio() const noexcept { return static_cast<double> (other_) / static_cast<double> (host_); }

    /** `run (const float* in, float* out, int n)` works at the other rate. In place. */
    template <typename Run> void operator() (float* x, int n, float* scratch, Run&& run) noexcept
    {
        float* fresh = y_.data() + keepOut_;
        const auto count = static_cast<std::size_t> (n);
        std::size_t there = 0;
        if (same_)
        {
            run (x, fresh, n);
            std::copy_n (y_.data(), count, x);
            there = count;
        }
        else
        {
            std::copy_n (x, count, x_.data() + keepIn_);
            for (std::size_t i = 0; i < count; ++i)
            {
                // next_ / other_ is how long after this sample the next one of the other rate comes, in samples.
                for (; next_ < other_; next_ += host_) scratch[there++] = in_.at (x_.data() + keepIn_ + i, static_cast<double> (next_) / static_cast<double> (other_));
                next_ -= other_;
                made_[i] = { there, next_ };
            }
            if (there > 0) run (scratch, fresh, static_cast<int> (there));
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto [until, next] = made_[i];
                // This sample minus the wait, counted from the last one of the other rate that there is.
                const double at = 1 - static_cast<double> (next) / static_cast<double> (host_) - ratio() - wait_, back = std::floor (at);
                const auto last = static_cast<std::ptrdiff_t> (keepOut_ + until) - 1 + static_cast<std::ptrdiff_t> (back);
                x[i] = out_.at (y_.data() + last, at - back);
            }
            std::copy_n (x_.data() + count, keepIn_, x_.data()); // forwards, so they may overlap
        }
        std::copy_n (y_.data() + there, keepOut_, y_.data());
    }

private:
    struct Made { std::size_t until; std::int64_t next; };
    std::int64_t host_ = 48000, other_ = 48000, next_ = 0;
    bool same_ = true;
    Steps in_, out_;
    double wait_ = 0, extra_ = 0;
    std::size_t keepIn_ = 0, keepOut_ = 0;
    std::vector<float> x_, y_;
    std::vector<Made> made_;
};

} // namespace poljin::own
